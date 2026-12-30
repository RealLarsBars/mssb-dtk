#include "main/mods/ultimate_team.h"
#include "main/mcard/mcard.h"
#include "main/mods/save_layout.h"
#include "main/team_management/team_management.h"
#include "string.h"

#define CLUBS_MAGIC 'CLB2'
#define FIRST_PACKS PACKS_PER_TEAM
#define MOST_PACKS 99
#define MOST_DUST 60000
#define NEW_CARD_TRIES 100
#define INNINGS_FOR_PACK 9
#define DUST_PER_INNING 20 // for shorter games. A pack costs 200

typedef struct ClubPlayer {
    u8 number; // as in Card
    u8 kind;
} ClubPlayer;

typedef struct Club {
    u16 dust;
    u8 packs;
    u8 isStarted : 1;
    u8 hasTeam : 1;
    u8 cards[CARD_SET_BYTES];
    s8 order[PLAYERS_PER_TEAM]; // places in `players`
    ClubPlayer players[TEAM_CARDS]; // in the order of CardTeam.spots
} Club;

typedef struct ClubsBlock {
    u32 magic;
    u16 crc; // of the clubs
    u16 spare;
    Club clubs[PROFILE_COUNT];
} ClubsBlock;

SAVE_CHECK_ROOM(ClubsBlock, SAVE_CLUBS_ROOM);

// How many copies there are of each card is a binary number. Its lowest digits are in Club.cards, the others here.
typedef struct ClubCopies {
    u8 twos[CARD_SET_BYTES];
    u8 fours[CARD_SET_BYTES];
} ClubCopies;

typedef struct CopiesBlock {
    u32 magic;
    u16 crc; // of the copies
    u16 spare;
    ClubCopies copies[PROFILE_COUNT];
} CopiesBlock;

#define COPIES_MAGIC 'CPYS'

SAVE_CHECK_ROOM(CopiesBlock, SAVE_COPIES_ROOM);

// The first version kept only the best kind of a card.
#define OLD_CLUBS_MAGIC 'CLUB'

typedef struct OldClub {
    u8 kinds[CARD_COUNT / 2]; // half a byte for each card: 0 without it, or its CARD_KIND plus 1
    u8 isStarted;
    u8 packs;
    u8 hasTeam;
    u16 dust;
    s8 spots[TEAM_CARDS]; // the numbers of the cards
    s8 order[PLAYERS_PER_TEAM];
} OldClub;

typedef struct OldClubsBlock {
    u32 magic;
    u16 crc; // of the clubs
    u16 spare;
    OldClub clubs[PROFILE_COUNT];
} OldClubsBlock;

static Club clubs[PROFILE_COUNT];
static ClubCopies copies[PROFILE_COUNT];
static BOOL hasReward;
static u8 earnedDust; // from the last match
static Card players[TEAMS_PER_GAME][PLAYERS_PER_TEAM]; // of the match, by their place in the roster

// ---- Cards ----

BOOL ultimateTeam_has(int profile, int number, CARD_KIND kind) {
    return ultimateTeam_getCopies(profile, number, kind) != 0;
}

int ultimateTeam_getCopies(int profile, int number, CARD_KIND kind) {
    return cardSet_has(clubs[profile].cards, number, kind) + 2 * cardSet_has(copies[profile].twos, number, kind) +
           4 * cardSet_has(copies[profile].fours, number, kind);
}

static void setCopies(int profile, int number, CARD_KIND kind, int count) {
    u8* digits[3];
    int i;

    digits[0] = clubs[profile].cards;
    digits[1] = copies[profile].twos;
    digits[2] = copies[profile].fours;
    for (i = 0; i < ARRAY_COUNT(digits); i++) {
        if (count >> i & 1) {
            cardSet_add(digits[i], number, kind);
        } else {
            cardSet_remove(digits[i], number, kind);
        }
    }
    profiles_noteChange();
}

static void addCard(int profile, int number, CARD_KIND kind) {
    setCopies(profile, number, kind, ultimateTeam_getCopies(profile, number, kind) + 1);
}

int ultimateTeam_count(int profile, CARD_KIND kind) {
    int count = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        count += ultimateTeam_has(profile, i, kind);
    }
    return count;
}

int ultimateTeam_countAll(int profile) {
    int count = 0;
    int kind;

    for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
        count += ultimateTeam_count(profile, (CARD_KIND)kind);
    }
    return count;
}

int ultimateTeam_countForTeam(int profile) {
    int count = 0;
    int kind;
    int i;

    for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
        for (i = 0; i < CARD_COUNT; i++) {
            count += ultimateTeam_getCopies(profile, i, (CARD_KIND)kind);
        }
    }
    return count;
}

// ---- Dust and packs ----

int ultimateTeam_getCardDust(int number, CARD_KIND kind) {
    static const u8 rarityDust[] = { 10, 15, 20, 40, 100 }; // from CARD_SINGLE on
    static const u8 kindTimes[CARD_KIND_COUNT] = { 1, 2, 5, 10, 25 };

    return rarityDust[cardBox_getRarity(number) - CARD_SINGLE] * kindTimes[kind];
}

int ultimateTeam_getDust(int profile) {
    return clubs[profile].dust;
}

static void addDust(int profile, int amount) {
    int total = clubs[profile].dust + amount;

    clubs[profile].dust = total > MOST_DUST ? MOST_DUST : total;
    profiles_noteChange();
}

void ultimateTeam_giveUp(int profile, int number, CARD_KIND kind) {
    setCopies(profile, number, kind, ultimateTeam_getCopies(profile, number, kind) - 1);
    addDust(profile, ultimateTeam_getCardDust(number, kind));
}

int ultimateTeam_getPacks(int profile) {
    return clubs[profile].packs;
}

static void addPacks(int profile, int count) {
    Club* club = &clubs[profile];

    club->packs = club->packs + count > MOST_PACKS ? MOST_PACKS : club->packs + count;
    profiles_noteChange();
}

static BOOL spend(int profile, int price) {
    if (clubs[profile].dust < price) {
        return FALSE;
    }
    clubs[profile].dust -= price;
    profiles_noteChange();
    return TRUE;
}

BOOL ultimateTeam_buyPack(int profile) {
    if (clubs[profile].packs >= MOST_PACKS || !spend(profile, ULTIMATE_PACK_PRICE)) {
        return FALSE;
    }
    addPacks(profile, 1);
    return TRUE;
}

void ultimateTeam_start(int profile) {
    Club* club = &clubs[profile];

    if (!club->isStarted) {
        club->isStarted = TRUE;
        addPacks(profile, FIRST_PACKS);
    } else if (club->packs == 0 && ultimateTeam_countForTeam(profile) < TEAM_CARDS) {
        addPacks(profile, 1);
    }
}

static BOOL hasAnyOf(int profile, const Card* cards) {
    int kind;
    int i;

    for (i = 0; i < PACK_SIZE; i++) {
        for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
            if (ultimateTeam_has(profile, cards[i].number, (CARD_KIND)kind)) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

void ultimateTeam_openPack(int profile, Card* cards, u16* dust) {
    Club* club = &clubs[profile];
    BOOL needsCards = ultimateTeam_countForTeam(profile) < TEAM_CARDS;
    int tries = 0;
    int i;

    // The first cards are all different, so that they make a team.
    do {
        cardBox_fill();
        cardBox_openPack(cards);
    } while (needsCards && hasAnyOf(profile, cards) && ++tries < NEW_CARD_TRIES);
    club->packs--;
    for (i = 0; i < PACK_SIZE; i++) {
        CARD_KIND kind = (CARD_KIND)cards[i].kind;

        dust[i] = 0;
        if (ultimateTeam_getCopies(profile, cards[i].number, kind) < MOST_COPIES) {
            addCard(profile, cards[i].number, kind);
        } else {
            dust[i] = ultimateTeam_getCardDust(cards[i].number, kind);
            addDust(profile, dust[i]);
        }
    }
    profiles_noteChange();
}

int ultimateTeam_getUpgradePrice(int profile, int number, CARD_KIND kind) {
    static const u16 prices[CARD_KIND_COUNT] = { 200, 500, 1200, 3000, 0 }; // for the kind after each

    if (kind == CARD_LEGEND || ultimateTeam_getCopies(profile, number, (CARD_KIND)(kind + 1)) >= MOST_COPIES) {
        return 0;
    }
    return prices[kind];
}

BOOL ultimateTeam_upgrade(int profile, int number, CARD_KIND kind) {
    if (!spend(profile, ultimateTeam_getUpgradePrice(profile, number, kind))) {
        return FALSE;
    }
    addCard(profile, number, (CARD_KIND)(kind + 1));
    return TRUE;
}

// ---- The team ----

BOOL ultimateTeam_loadTeam(int profile, CardTeam* team) {
    const Club* club = &clubs[profile];
    int i;

    if (!club->hasTeam) {
        return FALSE;
    }
    for (i = 0; i < TEAM_CARDS; i++) {
        team->cards[i].number = club->players[i].number;
        team->cards[i].kind = club->players[i].kind;
        team->spots[i] = i;
    }
    memcpy(team->order, club->order, sizeof(team->order));
    team->count = TEAM_CARDS;
    team->isOrdered = TRUE;
    return TRUE;
}

void ultimateTeam_keepTeam(int profile, const CardTeam* team) {
    Club* club = &clubs[profile];
    int i;
    int k;

    for (i = 0; i < TEAM_CARDS; i++) {
        club->players[i].number = team->cards[team->spots[i]].number;
        club->players[i].kind = team->cards[team->spots[i]].kind;
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            if (team->order[k] == team->spots[i]) {
                club->order[k] = i;
            }
        }
    }
    club->hasTeam = TRUE;
    profiles_noteChange();
}

// ---- A match ----

void ultimateTeam_startGame(void) {
    int team;
    int i;

    cardBox_startUltimateGame();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            const CardTeam* cards = &cardTeams[team];

            players[team][i] = cards->cards[cards->spots[lineUpInfoStruct[team][i].fieldingPosition]];
        }
    }
}

const Card* ultimateTeam_getPlayer(int team, int player) {
    return &players[team][player];
}

void ultimateTeam_endGame(const s8* earners, int count, int innings) {
    int i;

    earnedDust = innings >= INNINGS_FOR_PACK ? 0 : innings * DUST_PER_INNING;
    for (i = 0; i < count; i++) {
        if (earnedDust != 0) {
            addDust(earners[i], earnedDust);
        } else {
            addPacks(earners[i], 1);
        }
    }
    // The menus only know whose packs to open after Ultimate Team. All others wait in the club.
    if (count != 0 && earnedDust == 0 && cardBox_isUltimate()) {
        hasReward = TRUE;
    }
}

int ultimateTeam_getEarnedDust(void) {
    return earnedDust;
}

BOOL ultimateTeam_takeReward(void) {
    BOOL result = hasReward;

    hasReward = FALSE;
    return result;
}

// ---- The part of the save file ----

void ultimateTeam_erase(int profile) {
    memset(&clubs[profile], 0, sizeof(clubs[profile]));
    memset(&copies[profile], 0, sizeof(copies[profile]));
}

void ultimateTeam_store(u8* padding) {
    ClubsBlock* block = (ClubsBlock*)&padding[SAVE_CLUBS_OFFSET];
    CopiesBlock* more = (CopiesBlock*)&padding[SAVE_COPIES_OFFSET];

    more->magic = COPIES_MAGIC;
    more->spare = 0;
    memcpy(more->copies, copies, sizeof(more->copies));
    more->crc = mcardCrc16((u8*)more->copies, sizeof(more->copies));
    block->magic = CLUBS_MAGIC;
    block->spare = 0;
    memcpy(block->clubs, clubs, sizeof(block->clubs));
    block->crc = mcardCrc16((u8*)block->clubs, sizeof(block->clubs));
}

static void loadOld(const OldClub* old, Club* club) {
    int i;
    int k;

    club->dust = old->dust;
    club->packs = old->packs;
    club->isStarted = old->isStarted;
    club->hasTeam = old->hasTeam;
    for (i = 0; i < CARD_COUNT; i++) {
        int kind = (old->kinds[i / 2] >> i % 2 * 4 & 0xF) - 1;

        if (kind != NO_CARD) {
            cardSet_add(club->cards, i, (CARD_KIND)kind);
        }
    }
    for (i = 0; i < TEAM_CARDS; i++) {
        club->players[i].number = old->spots[i];
        club->players[i].kind = (old->kinds[old->spots[i] / 2] >> old->spots[i] % 2 * 4 & 0xF) - 1;
        for (k = 0; k < PLAYERS_PER_TEAM; k++) {
            if (old->order[k] == old->spots[i]) {
                club->order[k] = i;
            }
        }
    }
    if (!old->hasTeam) {
        memset(club->players, 0, sizeof(club->players));
    }
}

void ultimateTeam_load(u8* padding) {
    const ClubsBlock* block = (ClubsBlock*)&padding[SAVE_CLUBS_OFFSET];
    const CopiesBlock* more = (CopiesBlock*)&padding[SAVE_COPIES_OFFSET];
    const OldClubsBlock* old = (OldClubsBlock*)block;
    int i;

    // Saves from before copies counted have one of each card.
    if (more->magic == COPIES_MAGIC && more->crc == mcardCrc16((u8*)more->copies, sizeof(more->copies))) {
        memcpy(copies, more->copies, sizeof(copies));
    } else {
        memset(copies, 0, sizeof(copies));
    }

    if (block->magic == CLUBS_MAGIC && block->crc == mcardCrc16((u8*)block->clubs, sizeof(block->clubs))) {
        memcpy(clubs, block->clubs, sizeof(clubs));
    } else if (old->magic == OLD_CLUBS_MAGIC && old->crc == mcardCrc16((u8*)old->clubs, sizeof(old->clubs))) {
        memset(clubs, 0, sizeof(clubs));
        for (i = 0; i < PROFILE_COUNT; i++) {
            loadOld(&old->clubs[i], &clubs[i]);
        }
    }
}

#include "main/mods/ultimate_team.h"
#include "main/mcard/mcard.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define CLUBS_MAGIC 'CLUB'
#define FIRST_PACKS PACKS_PER_TEAM
#define MOST_PACKS 99
#define MOST_DUST 60000
#define NEW_CARD_TRIES 100

typedef struct Club {
    u8 kinds[CARD_COUNT / 2]; // half a byte for each card: 0 without it, or its CARD_KIND plus 1
    u8 isStarted;
    u8 packs;
    u8 hasTeam;
    u16 dust;
    s8 spots[TEAM_CARDS]; // the numbers of the cards, as in CardTeam
    s8 order[PLAYERS_PER_TEAM];
} Club;

typedef struct ClubsBlock {
    u32 magic;
    u16 crc; // of the clubs
    u16 spare;
    Club clubs[PROFILE_COUNT];
} ClubsBlock;

SAVE_CHECK_ROOM(ClubsBlock, SAVE_CLUBS_ROOM);

static Club clubs[PROFILE_COUNT];
static BOOL hasReward;

// ---- Cards ----

int ultimateTeam_getKind(int profile, int number) {
    return (clubs[profile].kinds[number / 2] >> number % 2 * 4 & 0xF) - 1;
}

static void setKind(int profile, int number, CARD_KIND kind) {
    u8* pair = &clubs[profile].kinds[number / 2];
    int shift = number % 2 * 4;

    *pair = (*pair & ~(0xF << shift)) | (kind + 1) << shift;
    profiles_noteChange();
}

int ultimateTeam_countCards(int profile) {
    int count = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        count += ultimateTeam_getKind(profile, i) != NO_CARD;
    }
    return count;
}

// ---- Dust and packs ----

static int getDustOf(int number, int kind) {
    static const u8 rarityDust[] = { 10, 15, 20, 40, 100 }; // from CARD_SINGLE on
    static const u8 kindTimes[CARD_KIND_COUNT] = { 1, 2, 5, 10, 25 };

    return rarityDust[cardBox_getRarity(number) - CARD_SINGLE] * kindTimes[kind];
}

int ultimateTeam_getDust(int profile) {
    return clubs[profile].dust;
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
    } else if (club->packs == 0 && ultimateTeam_countCards(profile) < TEAM_CARDS) {
        addPacks(profile, 1);
    }
}

static BOOL hasAnyOf(int profile, const Card* cards) {
    int i;

    for (i = 0; i < PACK_SIZE; i++) {
        if (ultimateTeam_getKind(profile, cards[i].number) != NO_CARD) {
            return TRUE;
        }
    }
    return FALSE;
}

void ultimateTeam_openPack(int profile, Card* cards, u16* dust) {
    Club* club = &clubs[profile];
    BOOL needsCards = ultimateTeam_countCards(profile) < TEAM_CARDS;
    int tries = 0;
    int i;

    // The first cards are all different, so that they make a team.
    do {
        cardBox_fill();
        cardBox_openPack(cards);
    } while (needsCards && hasAnyOf(profile, cards) && ++tries < NEW_CARD_TRIES);
    club->packs--;
    for (i = 0; i < PACK_SIZE; i++) {
        int old = ultimateTeam_getKind(profile, cards[i].number);
        int total;

        dust[i] = 0;
        if (old == NO_CARD) {
            setKind(profile, cards[i].number, (CARD_KIND)cards[i].kind);
            continue;
        }
        if (cards[i].kind > old) {
            setKind(profile, cards[i].number, (CARD_KIND)cards[i].kind);
            dust[i] = getDustOf(cards[i].number, old);
        } else {
            dust[i] = getDustOf(cards[i].number, cards[i].kind);
        }
        total = club->dust + dust[i];
        club->dust = total > MOST_DUST ? MOST_DUST : total;
    }
    profiles_noteChange();
}

int ultimateTeam_getUpgradePrice(int profile, int number) {
    static const u16 prices[CARD_KIND_COUNT] = { 200, 500, 1200, 3000, 0 }; // for the kind after each

    return prices[ultimateTeam_getKind(profile, number)];
}

BOOL ultimateTeam_upgrade(int profile, int number) {
    if (!spend(profile, ultimateTeam_getUpgradePrice(profile, number))) {
        return FALSE;
    }
    setKind(profile, number, (CARD_KIND)(ultimateTeam_getKind(profile, number) + 1));
    return TRUE;
}

// ---- The team ----

static int findCard(const CardTeam* team, int number) {
    int i;

    for (i = 0; i < TEAM_CARDS && team->cards[i].number != number; i++) {
    }
    return i;
}

BOOL ultimateTeam_loadTeam(int profile, CardTeam* team) {
    const Club* club = &clubs[profile];
    int i;

    if (!club->hasTeam) {
        return FALSE;
    }
    for (i = 0; i < TEAM_CARDS; i++) {
        team->cards[i].number = club->spots[i];
        team->cards[i].kind = ultimateTeam_getKind(profile, club->spots[i]);
        team->spots[i] = i;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        team->order[i] = findCard(team, club->order[i]);
    }
    team->count = TEAM_CARDS;
    team->isOrdered = TRUE;
    return TRUE;
}

void ultimateTeam_keepTeam(int profile, const CardTeam* team) {
    Club* club = &clubs[profile];
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        club->spots[i] = team->cards[team->spots[i]].number;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        club->order[i] = team->cards[team->order[i]].number;
    }
    club->hasTeam = TRUE;
    profiles_noteChange();
}

// ---- After a match ----

void ultimateTeam_endGame(void) {
    int team;

    if (!cardBox_isUltimate() || !cardTeams[0].isHuman || !cardTeams[1].isHuman) {
        return;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        if (cardTeams[team].profile != PROFILE_NONE) {
            addPacks(cardTeams[team].profile, 1);
            hasReward = TRUE;
        }
    }
}

BOOL ultimateTeam_takeReward(void) {
    BOOL result = hasReward;

    hasReward = FALSE;
    return result;
}

// ---- The part of the save file ----

void ultimateTeam_erase(int profile) {
    memset(&clubs[profile], 0, sizeof(clubs[profile]));
}

void ultimateTeam_store(u8* padding) {
    ClubsBlock* block = (ClubsBlock*)&padding[SAVE_CLUBS_OFFSET];

    block->magic = CLUBS_MAGIC;
    block->spare = 0;
    memcpy(block->clubs, clubs, sizeof(block->clubs));
    block->crc = mcardCrc16((u8*)block->clubs, sizeof(block->clubs));
}

void ultimateTeam_load(u8* padding) {
    const ClubsBlock* block = (ClubsBlock*)&padding[SAVE_CLUBS_OFFSET];

    if (block->magic == CLUBS_MAGIC && block->crc == mcardCrc16((u8*)block->clubs, sizeof(block->clubs))) {
        memcpy(clubs, block->clubs, sizeof(clubs));
    }
}

#include "main/mods/ultimate_team.h"
#include "main/mods/card_draw.h"
#include "main/team_management/team_management.h"
#include "string.h"

#define FIRST_PACKS PACKS_PER_TEAM
#define MOST_PACKS 99
#define MOST_TOP_PACKS 63
#define MOST_DUST 60000
#define NEW_CARD_TRIES 100
#define INNINGS_FOR_PACK 9
#define DUST_PER_INNING 20 // for shorter games. A pack costs 200
#define WIN_DUST_PER_INNING 5 // on top, up to the ninth
#define SHUTOUT_DUST_PER_INNING 5
#define DUST_PER_HOME_RUN 10
#define MOST_PAID_HOME_RUNS 10

// How many copies there are of each card is a binary number. Its digits are in these sets.
typedef struct ClubCopies {
    u8 ones[CARD_SET_BYTES];
    u8 twos[CARD_SET_BYTES];
    u8 fours[CARD_SET_BYTES];
} ClubCopies;

static ClubSave clubs[PROFILE_COUNT];
static ClubCopies copies[PROFILE_COUNT];
static u8 otherHands[PROFILE_COUNT][HAND_SET_BYTES];
static BOOL hasReward;
static BOOL hasNews;
static BOOL isPackEarned; // by everybody in the last match
static s16 earnedDust[PROFILE_COUNT]; // from it

// ---- Cards ----

BOOL ultimateTeam_has(int profile, int number, CARD_KIND kind) {
    return ultimateTeam_getCopies(profile, number, kind) != 0;
}

int ultimateTeam_getCopies(int profile, int number, CARD_KIND kind) {
    return cardSet_has(copies[profile].ones, number, kind) + 2 * cardSet_has(copies[profile].twos, number, kind) +
           4 * cardSet_has(copies[profile].fours, number, kind);
}

void ultimateTeam_setCopies(int profile, int number, CARD_KIND kind, int count) {
    u8* digits[3];
    int i;

    digits[0] = copies[profile].ones;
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
    ultimateTeam_setCopies(profile, number, kind, ultimateTeam_getCopies(profile, number, kind) + 1);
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
    static const u8 metalDust[] = { 10, 15, 20, 40 }; // by CARD_BASE
    static const u8 kindTimes[CARD_KIND_COUNT] = { 1, 2, 5, 10, 25 };

    return metalDust[cardDraw_getMetal(number)] * kindTimes[kind];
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
    ultimateTeam_setCopies(profile, number, kind, ultimateTeam_getCopies(profile, number, kind) - 1);
    addDust(profile, ultimateTeam_getCardDust(number, kind));
}

int ultimateTeam_countSpares(int profile, int number, CARD_KIND kind) {
    const ClubSave* club = &clubs[profile];
    int count = ultimateTeam_getCopies(profile, number, kind);
    int kept = 0;
    int i;

    for (i = 0; i < TEAM_CARDS && club->hasTeam; i++) {
        kept += club->players[i].number == number && club->players[i].kind == kind;
    }
    if (kept == 0) {
        kept = 1;
    }
    return count > kept ? count - kept : 0;
}

int ultimateTeam_getPacks(int profile) {
    return clubs[profile].packs + clubs[profile].topPacks;
}

int ultimateTeam_getTopPacks(int profile) {
    return clubs[profile].topPacks;
}

static void addPacks(int profile, int count) {
    ClubSave* club = &clubs[profile];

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
    ClubSave* club = &clubs[profile];

    if (!club->isStarted) {
        club->isStarted = TRUE;
        addPacks(profile, FIRST_PACKS);
    } else if (ultimateTeam_getPacks(profile) == 0 && ultimateTeam_countForTeam(profile) < TEAM_CARDS) {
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
    ClubSave* club = &clubs[profile];
    BOOL needsCards = ultimateTeam_countForTeam(profile) < TEAM_CARDS;
    BOOL isTop = club->topPacks != 0;
    int tries = 0;
    int i;

    // The first cards are all different, so that they make a team.
    do {
        cardBox_fill();
        if (isTop) {
            cardBox_openTopPack(cards);
        } else {
            cardBox_openPack(cards);
        }
    } while (needsCards && hasAnyOf(profile, cards) && ++tries < NEW_CARD_TRIES);
    if (isTop) {
        club->topPacks--;
    } else {
        club->packs--;
    }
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
    static const u16 prices[CARD_KIND_COUNT] = { 500, 1500, 4000, 10000, 0 }; // for the kind after each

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
    const ClubSave* club = &clubs[profile];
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
    ClubSave* club = &clubs[profile];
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

void ultimateTeam_startMatch(void) {
    memset(earnedDust, 0, sizeof(earnedDust));
    hasReward = hasNews = isPackEarned = FALSE;
}

void ultimateTeam_endGame(const s8* earners, int count, int innings, int homeRuns, BOOL hasWon, BOOL isShutout) {
    int counted = innings < INNINGS_FOR_PACK ? innings : INNINGS_FOR_PACK;
    int dust = innings < INNINGS_FOR_PACK ? innings * DUST_PER_INNING : 0;
    int i;

    if (homeRuns > MOST_PAID_HOME_RUNS) {
        homeRuns = MOST_PAID_HOME_RUNS;
    }
    dust += homeRuns * DUST_PER_HOME_RUN;
    if (hasWon) {
        dust += counted * WIN_DUST_PER_INNING;
        if (isShutout) {
            dust += counted * SHUTOUT_DUST_PER_INNING;
        }
    }
    for (i = 0; i < count; i++) {
        earnedDust[earners[i]] = dust;
        addDust(earners[i], dust);
        if (innings >= INNINGS_FOR_PACK) {
            addPacks(earners[i], 1);
        }
    }
    // The menus only know whose packs to open after Ultimate Team. All others wait in the Pack Shop.
    if (count != 0) {
        isPackEarned = innings >= INNINGS_FOR_PACK;
        hasReward = cardBox_isUltimate() && isPackEarned;
        hasNews = !cardBox_isUltimate();
    }
}

void ultimateTeam_give(int profile, int packs, int dust) {
    addPacks(profile, packs);
    addDust(profile, dust);
}

void ultimateTeam_giveTopPack(int profile) {
    if (clubs[profile].topPacks < MOST_TOP_PACKS) {
        clubs[profile].topPacks++;
        profiles_noteChange();
    }
}

int ultimateTeam_getEarnedDust(int profile) {
    return earnedDust[profile];
}

BOOL ultimateTeam_isPackEarned(void) {
    return isPackEarned;
}

BOOL ultimateTeam_takeNews(void) {
    BOOL result = hasNews;

    hasNews = FALSE;
    return result;
}

BOOL ultimateTeam_takeReward(void) {
    BOOL result = hasReward;

    hasReward = FALSE;
    return result;
}

// ---- Batting hands ----

BOOL ultimateTeam_hasOtherHand(int profile, int number) {
    return cardSet_has(otherHands[profile], number, CARD_NORMAL);
}

void ultimateTeam_switchHand(int profile, int number) {
    if (ultimateTeam_hasOtherHand(profile, number)) {
        cardSet_remove(otherHands[profile], number, CARD_NORMAL);
    } else {
        cardSet_add(otherHands[profile], number, CARD_NORMAL);
    }
    profiles_noteChange();
}

// ---- For the save file ----

void ultimateTeam_erase(int profile) {
    memset(&clubs[profile], 0, sizeof(clubs[profile]));
    memset(&copies[profile], 0, sizeof(copies[profile]));
    memset(otherHands[profile], 0, sizeof(otherHands[profile]));
}

void ultimateTeam_getClub(int profile, ClubSave* club) {
    *club = clubs[profile];
}

void ultimateTeam_setClub(int profile, const ClubSave* club) {
    clubs[profile] = *club;
}

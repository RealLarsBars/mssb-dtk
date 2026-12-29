#include "main/mods/card_box.h"
#include "main/frontend/mb_subfunc.h"

#define HOME_RUN_PERCENT 70 // of the packs end with a home run
#define UPGRADE_PERCENT 20  // have one in the place before
#define PERFECT_PERCENT 1   // only have home runs

typedef struct CardGroup {
    u8 character; // CHAR_ID
    u8 copies;
    u8 rarity; // CARD_RARITY
} CardGroup;

static const CardGroup groups[] = {
    { CHAR_ID_BOWSER, 1, CARD_GRAND_SLAM },
    { CHAR_ID_DK, 2, CARD_HOME_RUN },
    { CHAR_ID_PETEY, 2, CARD_HOME_RUN },
    { CHAR_ID_BIRDO, 3, CARD_HOME_RUN },
    { CHAR_ID_YOSHI, 3, CARD_HOME_RUN },
    { CHAR_ID_KINGBOO, 4, CARD_HOME_RUN },
    { CHAR_ID_BOO, 4, CARD_HOME_RUN },
    { CHAR_ID_BRO_HAMMER, 3, CARD_HOME_RUN },
    { CHAR_ID_BRO_FIRE, 3, CARD_HOME_RUN },
    { CHAR_ID_BRO_BOOMERANG, 3, CARD_HOME_RUN },
    { CHAR_ID_MAGIKOOPA_BLUE, 3, CARD_HOME_RUN },
    { CHAR_ID_MAGIKOOPA_RED, 3, CARD_HOME_RUN },
    { CHAR_ID_MAGIKOOPA_YELLOW, 3, CARD_HOME_RUN },
    { CHAR_ID_MAGIKOOPA_GREEN, 3, CARD_HOME_RUN },
    { CHAR_ID_MARIO, 3, CARD_TRIPLE },
    { CHAR_ID_LUIGI, 3, CARD_TRIPLE },
    { CHAR_ID_WALUIGI, 3, CARD_TRIPLE },
    { CHAR_ID_WARIO, 3, CARD_TRIPLE },
    { CHAR_ID_TOADSWORTH, 3, CARD_TRIPLE },
    { CHAR_ID_PIANTA_RED, 3, CARD_TRIPLE },
    { CHAR_ID_DRYBONES_GREEN, 4, CARD_TRIPLE },
    { CHAR_ID_NOKI_GREEN, 4, CARD_TRIPLE },
    { CHAR_ID_PARATROOPA_GREEN, 4, CARD_TRIPLE },
    { CHAR_ID_TOADETTE, 1, CARD_DOUBLE },
    { CHAR_ID_DAISY, 1, CARD_DOUBLE },
    { CHAR_ID_BOWSERJR, 1, CARD_DOUBLE },
    { CHAR_ID_DIDDY, 1, CARD_DOUBLE },
    { CHAR_ID_DIXIE, 1, CARD_DOUBLE },
    { CHAR_ID_PIANTA_BLUE, 1, CARD_DOUBLE },
    { CHAR_ID_NOKI_BLUE, 1, CARD_DOUBLE },
    { CHAR_ID_DRYBONES_BLUE, 1, CARD_DOUBLE },
    { CHAR_ID_DRYBONES_RED, 1, CARD_DOUBLE },
    { CHAR_ID_PIANTA_YELLOW, 1, CARD_DOUBLE },
    { CHAR_ID_MONTY, 1, CARD_SINGLE },
    { CHAR_ID_BABYLUIGI, 1, CARD_SINGLE },
    { CHAR_ID_BABYMARIO, 1, CARD_SINGLE },
    { CHAR_ID_GOOMBA, 1, CARD_SINGLE },
    { CHAR_ID_PARAGOOMBA, 1, CARD_SINGLE },
    { CHAR_ID_TOAD_RED, 1, CARD_SINGLE },
    { CHAR_ID_KOOPA_GREEN, 1, CARD_SINGLE },
    { CHAR_ID_PARATROOPA_RED, 1, CARD_SINGLE },
    { CHAR_ID_PEACH, 1, CARD_SINGLE },
    { CHAR_ID_SHYGUY_BLACK, 1, CARD_SINGLE },
};

// The cards of a pack come from three piles.
typedef enum _PILE { PILE_HOME_RUNS, PILE_TRIPLES, PILE_OTHERS, PILE_COUNT } PILE;

static const u8 pileStarts[PILE_COUNT + 1] = { 0, 40, 70, CARD_COUNT };

static u8 box[CARD_COUNT];
static u8 taken[PILE_COUNT];
static BOOL isPlaying;
static BOOL isUltimate;

CardTeam cardTeams[TEAMS_PER_GAME];

static const CardGroup* getGroup(int number) {
    const CardGroup* group = groups;

    while (number >= group->copies) {
        number -= group->copies;
        group++;
    }
    return group;
}

int cardBox_getCharacter(int number) {
    return getGroup(number)->character;
}

CARD_RARITY cardBox_getRarity(int number) {
    return (CARD_RARITY)getGroup(number)->rarity;
}

int cardBox_getCopies(int number) {
    return getGroup(number)->copies;
}

// The cards that are still in the box
static void shuffle(void) {
    int pile;
    int i;

    for (pile = 0; pile < PILE_COUNT; pile++) {
        int first = pileStarts[pile] + taken[pile];

        for (i = pileStarts[pile + 1] - 1; i > first; i--) {
            int other = randRangeInclusive(first, i);
            u8 card = box[i];

            box[i] = box[other];
            box[other] = card;
        }
    }
}

void cardBox_fill(void) {
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        box[i] = i;
    }
    for (i = 0; i < PILE_COUNT; i++) {
        taken[i] = 0;
    }
}

BOOL cardBox_hasTeam(void) {
    static const u8 mostPerPack[PILE_COUNT] = { PACK_SIZE, 3, 2 };
    int i;

    for (i = 0; i < PILE_COUNT; i++) {
        if (pileStarts[i + 1] - pileStarts[i] - taken[i] < mostPerPack[i] * PACKS_PER_TEAM) {
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL happens(int percent) {
    return randRangeInclusive(1, 100) <= percent;
}

static CARD_KIND pickKind(void) {
    static const u8 chances[CARD_KIND_COUNT] = { 0, 50, 15, 5, 1 }; // of 1000 cards. All others are normal
    int roll = randRangeInclusive(1, 1000);
    int kind;

    for (kind = CARD_LEGEND; kind > CARD_NORMAL; kind--) {
        if (roll <= chances[kind]) {
            return (CARD_KIND)kind;
        }
        roll -= chances[kind];
    }
    return CARD_NORMAL;
}

// Which card of a pack comes last: one of the very rare kinds, or else the best player.
static int rateCard(const Card* card) {
    return (card->kind >= CARD_IN_FORM ? 10 * card->kind : 0) + cardBox_getRarity(card->number);
}

void cardBox_openPack(Card* cards) {
    u8 piles[PACK_SIZE] = { PILE_OTHERS, PILE_OTHERS, PILE_TRIPLES, PILE_TRIPLES, PILE_TRIPLES };
    BOOL isPerfect = happens(PERFECT_PERCENT);
    Card last;
    int i;

    shuffle();
    if (happens(HOME_RUN_PERCENT)) {
        piles[PACK_SIZE - 1] = PILE_HOME_RUNS;
    }
    if (happens(UPGRADE_PERCENT)) {
        piles[PACK_SIZE - 2] = PILE_HOME_RUNS;
    }
    for (i = 0; i < PACK_SIZE; i++) {
        PILE pile = isPerfect ? PILE_HOME_RUNS : (PILE)piles[i];

        cards[i].number = box[pileStarts[pile] + taken[pile]++];
        cards[i].kind = pickKind();
    }
    for (i = 0; i < PACK_SIZE - 1; i++) {
        if (rateCard(&cards[i]) > rateCard(&cards[PACK_SIZE - 1])) {
            last = cards[PACK_SIZE - 1];
            cards[PACK_SIZE - 1] = cards[i];
            cards[i] = last;
        }
    }
}

int cardBox_getBonus(CARD_KIND kind) {
    static const u8 bonuses[CARD_KIND_COUNT] = { 0, 10, 15, 20, 30 };

    return bonuses[kind];
}

void cardBox_addBonus(StatTable* stats, CARD_KIND kind) {
    static const u8 pitchBonuses[CARD_KIND_COUNT] = { 0, 10, 12, 15, 20 }; // the speeds go up to 200
    int bonus = cardBox_getBonus(kind);

    stats->SlapContactSize += bonus;
    stats->ChargeContactSize += bonus;
    stats->SlapHitPower += bonus;
    stats->ChargeHitPower += bonus;
    stats->BuntingContactSize += bonus;
    stats->Speed += bonus;
    stats->ThrowingArm += bonus;
    stats->Curve += bonus;
    stats->curveControl += bonus;
    stats->cursedBall += bonus;
    stats->CurveBallSpeed += pitchBonuses[kind];
    stats->FastBallSpeed += pitchBonuses[kind];
}

void cardBox_startGame(void) {
    isPlaying = TRUE;
    isUltimate = FALSE;
}

void cardBox_startUltimateGame(void) {
    isPlaying = isUltimate = TRUE;
}

void cardBox_stopGame(void) {
    isPlaying = FALSE;
}

BOOL cardBox_isPlaying(void) {
    return isPlaying;
}

BOOL cardBox_isUltimate(void) {
    return isPlaying && isUltimate;
}

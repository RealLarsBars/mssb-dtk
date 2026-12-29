#include "main/mods/card_box.h"
#include "main/frontend/mb_subfunc.h"

#define HOME_RUN_PERCENT 70 // of the packs end with a home run
#define UPGRADE_PERCENT 20  // have one in the place before
#define PERFECT_PERCENT 1   // only have home runs

typedef struct CardGroup {
    u8 character; // CHAR_ID
    u8 copies;
    u8 rarity; // CARD_RARITY
    u8 strengths[2]; // CARD_STRENGTH: what the character is best at, and what comes next
} CardGroup;

static const CardGroup groups[] = {
    { CHAR_ID_BOWSER, 1, CARD_GRAND_SLAM, { STRENGTH_POWER, STRENGTH_GLOVE } },
    { CHAR_ID_DK, 2, CARD_HOME_RUN, { STRENGTH_GLOVE, STRENGTH_POWER } },
    { CHAR_ID_PETEY, 2, CARD_HOME_RUN, { STRENGTH_POWER, STRENGTH_GLOVE } },
    { CHAR_ID_BIRDO, 3, CARD_HOME_RUN, { STRENGTH_GLOVE, STRENGTH_POWER } },
    { CHAR_ID_YOSHI, 3, CARD_HOME_RUN, { STRENGTH_SPEED, STRENGTH_GLOVE } },
    { CHAR_ID_KINGBOO, 4, CARD_HOME_RUN, { STRENGTH_POWER, STRENGTH_PITCHING } },
    { CHAR_ID_BOO, 4, CARD_HOME_RUN, { STRENGTH_PITCHING, STRENGTH_CONTACT } },
    { CHAR_ID_BRO_HAMMER, 3, CARD_HOME_RUN, { STRENGTH_POWER, STRENGTH_CONTACT } },
    { CHAR_ID_BRO_FIRE, 3, CARD_HOME_RUN, { STRENGTH_POWER, STRENGTH_CONTACT } },
    { CHAR_ID_BRO_BOOMERANG, 3, CARD_HOME_RUN, { STRENGTH_CONTACT, STRENGTH_POWER } },
    { CHAR_ID_MAGIKOOPA_BLUE, 3, CARD_HOME_RUN, { STRENGTH_GLOVE, STRENGTH_CONTACT } },
    { CHAR_ID_MAGIKOOPA_RED, 3, CARD_HOME_RUN, { STRENGTH_GLOVE, STRENGTH_CONTACT } },
    { CHAR_ID_MAGIKOOPA_YELLOW, 3, CARD_HOME_RUN, { STRENGTH_GLOVE, STRENGTH_PITCHING } },
    { CHAR_ID_MAGIKOOPA_GREEN, 3, CARD_HOME_RUN, { STRENGTH_GLOVE, STRENGTH_PITCHING } },
    { CHAR_ID_MARIO, 3, CARD_TRIPLE, { STRENGTH_CONTACT, STRENGTH_SPEED } },
    { CHAR_ID_LUIGI, 3, CARD_TRIPLE, { STRENGTH_SPEED, STRENGTH_CONTACT } },
    { CHAR_ID_WALUIGI, 3, CARD_TRIPLE, { STRENGTH_GLOVE, STRENGTH_PITCHING } },
    { CHAR_ID_WARIO, 3, CARD_TRIPLE, { STRENGTH_POWER, STRENGTH_GLOVE } },
    { CHAR_ID_TOADSWORTH, 3, CARD_TRIPLE, { STRENGTH_CONTACT, STRENGTH_GLOVE } },
    { CHAR_ID_PIANTA_RED, 3, CARD_TRIPLE, { STRENGTH_GLOVE, STRENGTH_POWER } },
    { CHAR_ID_DRYBONES_GREEN, 4, CARD_TRIPLE, { STRENGTH_CONTACT, STRENGTH_PITCHING } },
    { CHAR_ID_NOKI_GREEN, 4, CARD_TRIPLE, { STRENGTH_SPEED, STRENGTH_PITCHING } },
    { CHAR_ID_PARATROOPA_GREEN, 4, CARD_TRIPLE, { STRENGTH_SPEED, STRENGTH_PITCHING } },
    { CHAR_ID_TOADETTE, 1, CARD_DOUBLE, { STRENGTH_SPEED, STRENGTH_GLOVE } },
    { CHAR_ID_DAISY, 1, CARD_DOUBLE, { STRENGTH_CONTACT, STRENGTH_PITCHING } },
    { CHAR_ID_BOWSERJR, 1, CARD_DOUBLE, { STRENGTH_POWER, STRENGTH_GLOVE } },
    { CHAR_ID_DIDDY, 1, CARD_DOUBLE, { STRENGTH_PITCHING, STRENGTH_SPEED } },
    { CHAR_ID_DIXIE, 1, CARD_DOUBLE, { STRENGTH_SPEED, STRENGTH_PITCHING } },
    { CHAR_ID_PIANTA_BLUE, 1, CARD_DOUBLE, { STRENGTH_GLOVE, STRENGTH_POWER } },
    { CHAR_ID_NOKI_BLUE, 1, CARD_DOUBLE, { STRENGTH_SPEED, STRENGTH_GLOVE } },
    { CHAR_ID_DRYBONES_BLUE, 1, CARD_DOUBLE, { STRENGTH_CONTACT, STRENGTH_PITCHING } },
    { CHAR_ID_DRYBONES_RED, 1, CARD_DOUBLE, { STRENGTH_PITCHING, STRENGTH_CONTACT } },
    { CHAR_ID_PIANTA_YELLOW, 1, CARD_DOUBLE, { STRENGTH_GLOVE, STRENGTH_POWER } },
    { CHAR_ID_MONTY, 1, CARD_SINGLE, { STRENGTH_SPEED, STRENGTH_CONTACT } },
    { CHAR_ID_BABYLUIGI, 1, CARD_SINGLE, { STRENGTH_SPEED, STRENGTH_PITCHING } },
    { CHAR_ID_BABYMARIO, 1, CARD_SINGLE, { STRENGTH_SPEED, STRENGTH_CONTACT } },
    { CHAR_ID_GOOMBA, 1, CARD_SINGLE, { STRENGTH_SPEED, STRENGTH_CONTACT } },
    { CHAR_ID_PARAGOOMBA, 1, CARD_SINGLE, { STRENGTH_SPEED, STRENGTH_GLOVE } },
    { CHAR_ID_TOAD_RED, 1, CARD_SINGLE, { STRENGTH_CONTACT, STRENGTH_SPEED } },
    { CHAR_ID_KOOPA_GREEN, 1, CARD_SINGLE, { STRENGTH_CONTACT, STRENGTH_PITCHING } },
    { CHAR_ID_PARATROOPA_RED, 1, CARD_SINGLE, { STRENGTH_SPEED, STRENGTH_GLOVE } },
    { CHAR_ID_PEACH, 1, CARD_SINGLE, { STRENGTH_PITCHING, STRENGTH_CONTACT } },
    { CHAR_ID_SHYGUY_BLACK, 1, CARD_SINGLE, { STRENGTH_CONTACT, STRENGTH_PITCHING } },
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

// ---- What the better kinds add ----

// Foil makes both strengths better by the same, so only the kinds after it have a second way.
#define SWAPPED_KINDS (CARD_KIND_COUNT - CARD_IN_FORM)

int cardBox_getBoost(const Card* card) {
    const CardGroup* group = groups;
    int copy = card->number;

    while (copy >= group->copies) {
        copy -= group->copies;
        group++;
    }
    // Every other card of a character turns its two strengths around, so that they aren't all the same.
    return copy % 2 != 0 && card->kind >= CARD_IN_FORM ? card->kind + SWAPPED_KINDS : card->kind;
}

static const CardGroup* findCharacter(int character) {
    int i;

    for (i = 0; i < ARRAY_COUNT(groups) - 1 && groups[i].character != character; i++) {
    }
    return &groups[i];
}

// Of a play that the character has already, the card gives the other one that goes with the strength.
static u32 findPlay(CARD_STRENGTH strength, u32 owned) {
    static const u32 plays[CARD_STRENGTH_COUNT][2] = {
        { FIELDING_ABILITIES_SUPER_CURVE, FIELDING_ABILITIES_LASER },
        { FIELDING_ABILITIES_SUPER_CURVE, FIELDING_ABILITIES_SUPER_CATCH },
        { FIELDING_ABILITIES_QUICK_THROW, FIELDING_ABILITIES_SUPER_CATCH },
        { FIELDING_ABILITIES_LASER, FIELDING_ABILITIES_QUICK_THROW },
        { FIELDING_ABILITIES_BALL_DASH, FIELDING_ABILITIES_QUICK_THROW },
    };
    int i;

    for (i = 0; i < ARRAY_COUNT(plays[0]); i++) {
        if (!(owned & plays[strength][i])) {
            return plays[strength][i];
        }
    }
    return 0;
}

void cardBox_readBoost(const StatTable* stats, int boost, CardBoost* read) {
    static const u8 amounts[CARD_KIND_COUNT][3] = {
        { 0, 0, 0 }, { 8, 8, 0 }, { 16, 10, 3 }, { 23, 15, 6 }, { 30, 20, 10 },
    };
    const CardGroup* group = findCharacter(stats->CharID);
    BOOL isSwapped = boost >= CARD_KIND_COUNT;
    int kind = isSwapped ? boost - SWAPPED_KINDS : boost;

    read->strengths[0] = group->strengths[isSwapped];
    read->strengths[1] = group->strengths[!isSwapped];
    read->amounts[0] = amounts[kind][0];
    read->amounts[1] = amounts[kind][1];
    read->others = amounts[kind][2];
    read->plays[0] = kind >= CARD_ALL_STAR ? findPlay((CARD_STRENGTH)read->strengths[0], stats->FieldingStats) : 0;
    read->plays[1] =
        kind == CARD_LEGEND ? findPlay((CARD_STRENGTH)read->strengths[1], stats->FieldingStats | read->plays[0]) : 0;
}

static int getAmount(const CardBoost* boost, CARD_STRENGTH strength) {
    if (boost->strengths[0] == strength) {
        return boost->amounts[0];
    }
    return boost->strengths[1] == strength ? boost->amounts[1] : boost->others;
}

void cardBox_addBoost(StatTable* stats, int boost) {
    CardBoost read;
    int power, contact, pitching, glove, speed;

    cardBox_readBoost(stats, boost, &read);
    power = getAmount(&read, STRENGTH_POWER);
    contact = getAmount(&read, STRENGTH_CONTACT);
    pitching = getAmount(&read, STRENGTH_PITCHING);
    glove = getAmount(&read, STRENGTH_GLOVE);
    speed = getAmount(&read, STRENGTH_SPEED);
    stats->ChargeHitPower += power;
    stats->SlapHitPower += power;
    stats->SlapContactSize += contact;
    stats->ChargeContactSize += contact;
    stats->BuntingContactSize += contact > speed ? contact : speed;
    stats->Curve += pitching;
    stats->curveControl += pitching;
    stats->cursedBall += pitching;
    stats->CurveBallSpeed += pitching / 2; // the pitch speeds go up to 200
    stats->FastBallSpeed += pitching / 2;
    stats->ThrowingArm += glove;
    stats->Speed += speed > glove / 2 ? speed : glove / 2;
    stats->FieldingStats |= read.plays[0] | read.plays[1];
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

// ---- Sets of cards ----

BOOL cardSet_has(const u8* set, int number, CARD_KIND kind) {
    int bit = kind * CARD_COUNT + number;

    return set[bit / 8] >> bit % 8 & 1;
}

void cardSet_add(u8* set, int number, CARD_KIND kind) {
    int bit = kind * CARD_COUNT + number;

    set[bit / 8] |= 1 << bit % 8;
}

int cardSet_count(const u8* set, CARD_KIND kind) {
    int count = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        count += cardSet_has(set, i, kind);
    }
    return count;
}

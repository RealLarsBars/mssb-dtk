#include "main/mods/card_box.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/card_ratings.h"

#define HOME_RUN_PERCENT 70 // of the packs end with a home run
#define UPGRADE_PERCENT 20  // have one in the place before
#define PERFECT_PERCENT 1   // only have home runs

#define MOST_BATTING 100 // the match goes no higher for power and contact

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

// Every card of a character gets better in its own way, which goes with its picture.
typedef struct CardBuild {
    u8 strengths[2]; // CARD_STRENGTH: what it builds on most, and what comes next
    u8 growth; // in percent: weak characters gain more, so that everybody is a star in the best kinds
} CardBuild;

static const CardBuild builds[CARD_COUNT] = {
    { STRENGTH_POWER, STRENGTH_CONTACT, 135 }, // Bowser
    { STRENGTH_POWER, STRENGTH_GLOVE, 50 }, // DK
    { STRENGTH_GLOVE, STRENGTH_POWER, 50 }, // DK: throws barrels
    { STRENGTH_POWER, STRENGTH_CONTACT, 150 }, // Petey
    { STRENGTH_CONTACT, STRENGTH_POWER, 150 }, // Petey
    { STRENGTH_GLOVE, STRENGTH_POWER, 65 }, // Birdo
    { STRENGTH_PITCHING, STRENGTH_GLOVE, 100 }, // Birdo: spits an egg
    { STRENGTH_POWER, STRENGTH_GLOVE, 50 }, // Birdo
    { STRENGTH_GLOVE, STRENGTH_SPEED, 175 }, // Yoshi: tongue
    { STRENGTH_SPEED, STRENGTH_GLOVE, 175 }, // Yoshi
    { STRENGTH_CONTACT, STRENGTH_POWER, 80 }, // Yoshi: on a throne
    { STRENGTH_PITCHING, STRENGTH_POWER, 55 }, // King Boo: haunts the mansion
    { STRENGTH_GLOVE, STRENGTH_PITCHING, 80 }, // King Boo
    { STRENGTH_SPEED, STRENGTH_POWER, 100 }, // King Boo: motorcycle
    { STRENGTH_POWER, STRENGTH_PITCHING, 70 }, // King Boo
    { STRENGTH_PITCHING, STRENGTH_CONTACT, 100 }, // Boo: wizard
    { STRENGTH_SPEED, STRENGTH_PITCHING, 125 }, // Boo: chases Yoshi
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 100 }, // Boo
    { STRENGTH_POWER, STRENGTH_PITCHING, 75 }, // Boo: the big one
    { STRENGTH_POWER, STRENGTH_CONTACT, 180 }, // Hammer Bro: hammer up
    { STRENGTH_POWER, STRENGTH_SPEED, 200 }, // Hammer Bro
    { STRENGTH_CONTACT, STRENGTH_SPEED, 200 }, // Hammer Bro: jumps
    { STRENGTH_PITCHING, STRENGTH_POWER, 80 }, // Fire Bro: throws fire
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 120 }, // Fire Bro
    { STRENGTH_POWER, STRENGTH_CONTACT, 220 }, // Fire Bro
    { STRENGTH_CONTACT, STRENGTH_POWER, 200 }, // Boomerang Bro
    { STRENGTH_PITCHING, STRENGTH_CONTACT, 80 }, // Boomerang Bro: throws
    { STRENGTH_SPEED, STRENGTH_CONTACT, 160 }, // Boomerang Bro: runs
    { STRENGTH_PITCHING, STRENGTH_GLOVE, 160 }, // Blue Magikoopa: casts
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 130 }, // Blue Magikoopa
    { STRENGTH_GLOVE, STRENGTH_CONTACT, 130 }, // Blue Magikoopa
    { STRENGTH_SPEED, STRENGTH_GLOVE, 170 }, // Red Magikoopa: flies
    { STRENGTH_GLOVE, STRENGTH_PITCHING, 155 }, // Red Magikoopa
    { STRENGTH_PITCHING, STRENGTH_CONTACT, 100 }, // Red Magikoopa: casts
    { STRENGTH_SPEED, STRENGTH_GLOVE, 190 }, // Yellow Magikoopa: on a broom
    { STRENGTH_GLOVE, STRENGTH_PITCHING, 200 }, // Yellow Magikoopa
    { STRENGTH_CONTACT, STRENGTH_POWER, 130 }, // Yellow Magikoopa
    { STRENGTH_POWER, STRENGTH_GLOVE, 100 }, // Green Magikoopa
    { STRENGTH_PITCHING, STRENGTH_CONTACT, 100 }, // Green Magikoopa: casts
    { STRENGTH_GLOVE, STRENGTH_PITCHING, 180 }, // Green Magikoopa
    { STRENGTH_SPEED, STRENGTH_CONTACT, 90 }, // Mario: flies
    { STRENGTH_PITCHING, STRENGTH_POWER, 50 }, // Mario: throws fire
    { STRENGTH_CONTACT, STRENGTH_POWER, 80 }, // Mario
    { STRENGTH_GLOVE, STRENGTH_CONTACT, 100 }, // Luigi: deals cards
    { STRENGTH_SPEED, STRENGTH_CONTACT, 90 }, // Luigi
    { STRENGTH_CONTACT, STRENGTH_POWER, 75 }, // Luigi
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 85 }, // Waluigi
    { STRENGTH_GLOVE, STRENGTH_CONTACT, 155 }, // Waluigi
    { STRENGTH_PITCHING, STRENGTH_POWER, 85 }, // Waluigi: with a baseball
    { STRENGTH_CONTACT, STRENGTH_POWER, 180 }, // Wario
    { STRENGTH_POWER, STRENGTH_SPEED, 175 }, // Wario
    { STRENGTH_GLOVE, STRENGTH_POWER, 145 }, // Wario
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 95 }, // Toadsworth
    { STRENGTH_GLOVE, STRENGTH_CONTACT, 180 }, // Toadsworth
    { STRENGTH_SPEED, STRENGTH_CONTACT, 160 }, // Toadsworth: when he was young
    { STRENGTH_POWER, STRENGTH_GLOVE, 90 }, // Red Pianta
    { STRENGTH_SPEED, STRENGTH_POWER, 165 }, // Red Pianta: dances
    { STRENGTH_GLOVE, STRENGTH_POWER, 105 }, // Red Pianta
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 95 }, // Green Dry Bones
    { STRENGTH_PITCHING, STRENGTH_CONTACT, 80 }, // Green Dry Bones
    { STRENGTH_GLOVE, STRENGTH_CONTACT, 150 }, // Green Dry Bones
    { STRENGTH_SPEED, STRENGTH_CONTACT, 130 }, // Green Dry Bones: with wings
    { STRENGTH_SPEED, STRENGTH_PITCHING, 170 }, // Green Noki
    { STRENGTH_CONTACT, STRENGTH_SPEED, 170 }, // Green Noki
    { STRENGTH_GLOVE, STRENGTH_SPEED, 210 }, // Green Noki
    { STRENGTH_PITCHING, STRENGTH_SPEED, 170 }, // Green Noki
    { STRENGTH_SPEED, STRENGTH_PITCHING, 145 }, // Green Paratroopa
    { STRENGTH_GLOVE, STRENGTH_SPEED, 195 }, // Green Paratroopa: flies
    { STRENGTH_PITCHING, STRENGTH_SPEED, 145 }, // Green Paratroopa
    { STRENGTH_CONTACT, STRENGTH_SPEED, 150 }, // Green Paratroopa: runs
    { STRENGTH_SPEED, STRENGTH_GLOVE, 220 }, // Toadette
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 75 }, // Daisy
    { STRENGTH_POWER, STRENGTH_GLOVE, 170 }, // Bowser Jr.
    { STRENGTH_PITCHING, STRENGTH_SPEED, 160 }, // Diddy
    { STRENGTH_SPEED, STRENGTH_PITCHING, 170 }, // Dixie
    { STRENGTH_GLOVE, STRENGTH_POWER, 110 }, // Blue Pianta
    { STRENGTH_SPEED, STRENGTH_GLOVE, 215 }, // Blue Noki
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 105 }, // Blue Dry Bones
    { STRENGTH_PITCHING, STRENGTH_CONTACT, 80 }, // Red Dry Bones
    { STRENGTH_GLOVE, STRENGTH_POWER, 110 }, // Yellow Pianta
    { STRENGTH_SPEED, STRENGTH_CONTACT, 200 }, // Monty Mole
    { STRENGTH_SPEED, STRENGTH_PITCHING, 185 }, // Baby Luigi
    { STRENGTH_SPEED, STRENGTH_CONTACT, 185 }, // Baby Mario
    { STRENGTH_SPEED, STRENGTH_CONTACT, 200 }, // Goomba
    { STRENGTH_SPEED, STRENGTH_GLOVE, 220 }, // Paragoomba
    { STRENGTH_CONTACT, STRENGTH_SPEED, 160 }, // Red Toad
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 115 }, // Green Koopa
    { STRENGTH_SPEED, STRENGTH_GLOVE, 200 }, // Red Paratroopa
    { STRENGTH_PITCHING, STRENGTH_CONTACT, 60 }, // Peach
    { STRENGTH_CONTACT, STRENGTH_PITCHING, 125 }, // Black Shy Guy
};

// The cards of a pack come from three piles.
typedef enum _PILE { PILE_HOME_RUNS, PILE_TRIPLES, PILE_OTHERS, PILE_COUNT } PILE;

static const u8 pileStarts[PILE_COUNT + 1] = { 0, 40, 70, CARD_COUNT };

static u8 box[CARD_COUNT];
static u8 taken[PILE_COUNT];
static BOOL isPlaying;
static BOOL isUltimate;

CardTeam cardTeams[TEAMS_PER_GAME];
static Card matchCards[TEAMS_PER_GAME][PLAYERS_PER_TEAM];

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

int cardBox_getFirst(int character) {
    int number = 0;
    int i;

    for (i = 0; i < ARRAY_COUNT(groups) - 1 && groups[i].character != character; i++) {
        number += groups[i].copies;
    }
    return number;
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

static const u8 chances[CARD_KIND_COUNT] = { 0, 50, 15, 5, 1 }; // of 1000 cards. All others are normal

static CARD_KIND pickKind(void) {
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

int cardBox_getOdds(const Card* card) {
    int homeRuns = HOME_RUN_PERCENT + UPGRADE_PERCENT; // in 100 packs
    int kindChance = chances[card->kind];
    int pile;
    int odds;
    int cards;
    int i;

    if (card->kind == CARD_NORMAL) {
        kindChance = 1000;
        for (i = CARD_FOIL; i < CARD_KIND_COUNT; i++) {
            kindChance -= chances[i];
        }
    }
    for (pile = PILE_HOME_RUNS; card->number >= pileStarts[pile + 1]; pile++) {
    }
    // How many cards of the pile are in 10000 packs
    cards = (100 - PERFECT_PERCENT) * (pile == PILE_HOME_RUNS ? homeRuns : pile == PILE_TRIPLES ? 300 - homeRuns : 200);
    if (pile == PILE_HOME_RUNS) {
        cards += 100 * PERFECT_PERCENT * PACK_SIZE;
    }
    odds = (int)(10000.0f * 1000.0f * (pileStarts[pile + 1] - pileStarts[pile]) / ((f32)cards * kindChance) + 0.5f);
    return odds < 1000 ? odds : (odds + 50) / 100 * 100;
}

// ---- What the better kinds add ----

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

// Moves points to a strength until it is as good as it gets.
static void movePoints(int* points, u8* amount, int room) {
    int moved = room - *amount;

    if (moved > *points) {
        moved = *points;
    }
    if (moved > 0) {
        *amount += moved;
        *points -= moved;
    }
}

// They have the least to do in the field, so nothing of a better card goes to their arm.
static BOOL isCatcher(int character) {
    static const u8 catchers[] = { CHAR_ID_BOWSER, CHAR_ID_PETEY, CHAR_ID_BRO_HAMMER, CHAR_ID_BRO_FIRE, CHAR_ID_BRO_BOOMERANG };
    int i;

    for (i = 0; i < ARRAY_COUNT(catchers); i++) {
        if (catchers[i] == character) {
            return TRUE;
        }
    }
    return FALSE;
}

// What would lift a strength above the highest rating goes to the other strengths instead: first to the character's two,
// then to the rest, which stay level as far as they can.
static void spreadPoints(const StatTable* stats, CardBoost* boost) {
    static const u8 ratings[CARD_STRENGTH_COUNT] = { RATING_POWER, RATING_CONTACT, RATING_PITCHING, RATING_ARM, RATING_SPEED };
    int rooms[CARD_STRENGTH_COUNT];
    int points = 0;
    int before;
    int i;

    for (i = 0; i < CARD_STRENGTH_COUNT; i++) {
        rooms[i] = i == STRENGTH_GLOVE && isCatcher(stats->CharID) ? 0 : cardRatings_getRoom(stats, (CARD_RATING)ratings[i]);
        if (boost->amounts[i] > rooms[i]) {
            points += boost->amounts[i] - rooms[i];
            boost->amounts[i] = rooms[i];
        }
    }
    for (i = 0; i < 2; i++) {
        movePoints(&points, &boost->amounts[boost->strengths[i]], rooms[boost->strengths[i]]);
    }
    do {
        before = points;
        for (i = 0; i < CARD_STRENGTH_COUNT && points > 0; i++) {
            if (boost->amounts[i] < rooms[i]) {
                boost->amounts[i]++;
                points--;
            }
        }
    } while (points != before);
}

void cardBox_readBoost(const StatTable* stats, const Card* card, CardBoost* read) {
    static const u8 amounts[CARD_KIND_COUNT][3] = {
        { 0, 0, 0 }, { 8, 8, 0 }, { 16, 10, 3 }, { 23, 15, 6 }, { 30, 20, 10 },
    };
    const CardBuild* build = &builds[card->number];
    int kind = card->kind;
    int i;

    read->strengths[0] = build->strengths[0];
    read->strengths[1] = build->strengths[1];
    for (i = 0; i < CARD_STRENGTH_COUNT; i++) {
        read->amounts[i] = amounts[kind][2] * build->growth / 100;
    }
    read->amounts[read->strengths[0]] = amounts[kind][0] * build->growth / 100;
    read->amounts[read->strengths[1]] = amounts[kind][1] * build->growth / 100;
    spreadPoints(stats, read);
    read->plays[0] = kind >= CARD_ALL_STAR ? findPlay((CARD_STRENGTH)read->strengths[0], stats->FieldingStats) : 0;
    read->plays[1] =
        kind == CARD_LEGEND ? findPlay((CARD_STRENGTH)read->strengths[1], stats->FieldingStats | read->plays[0]) : 0;
}

// Normal and charge swings each have their own number. What one of them has no room for goes to the other.
static void addToBoth(u8* first, u8* second, int amount) {
    int firstSum = *first + amount;
    int secondSum = *second + amount;

    if (firstSum > MOST_BATTING) {
        secondSum += firstSum - MOST_BATTING;
        firstSum = MOST_BATTING;
    }
    if (secondSum > MOST_BATTING) {
        firstSum += secondSum - MOST_BATTING;
        secondSum = MOST_BATTING;
    }
    *first = firstSum < MOST_BATTING ? firstSum : MOST_BATTING;
    *second = secondSum;
}

void cardBox_addBoost(StatTable* stats, const Card* card) {
    CardBoost read;
    int contact, pitching, speed, bunting;

    cardBox_readBoost(stats, card, &read);
    contact = read.amounts[STRENGTH_CONTACT];
    pitching = read.amounts[STRENGTH_PITCHING];
    speed = read.amounts[STRENGTH_SPEED];
    addToBoth(&stats->ChargeHitPower, &stats->SlapHitPower, read.amounts[STRENGTH_POWER]);
    addToBoth(&stats->SlapContactSize, &stats->ChargeContactSize, contact);
    bunting = stats->BuntingContactSize + (contact > speed ? contact : speed);
    stats->BuntingContactSize = bunting < MOST_BATTING ? bunting : MOST_BATTING;
    stats->Curve += pitching;
    stats->curveControl += pitching;
    stats->cursedBall += pitching;
    stats->CurveBallSpeed += pitching / 2; // the pitch speeds go up to 200
    stats->FastBallSpeed += pitching / 2;
    stats->ThrowingArm += read.amounts[STRENGTH_GLOVE];
    stats->Speed += speed;
    stats->FieldingStats |= read.plays[0] | read.plays[1];
}

int cardBox_rate(const Card* card, const StatTable* stats) {
    // The stars of the game, best first. Each is a point behind the one before, and nobody else reaches them.
    static const u8 stars[] = {
        CHAR_ID_BOWSER, CHAR_ID_DK, CHAR_ID_PETEY, CHAR_ID_KINGBOO, CHAR_ID_YOSHI, CHAR_ID_BIRDO, CHAR_ID_BOO, CHAR_ID_BRO_HAMMER,
    };
    static const u8 highest[CARD_KIND_COUNT] = { 88, 90, 92, 95, 99 };
    int character = cardBox_getCharacter(card->number);
    CardRatings ratings;
    int i;

    for (i = 0; i < ARRAY_COUNT(stars); i++) {
        if (stars[i] == character) {
            return highest[card->kind] - i;
        }
    }
    cardRatings_get(stats, &ratings);
    i = highest[card->kind] - ARRAY_COUNT(stars);
    return ratings.overall < i ? ratings.overall : i;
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

void cardBox_setPlayer(int team, int player, const Card* card) {
    matchCards[team][player] = *card;
}

const Card* cardBox_getPlayer(int team, int player) {
    return isPlaying ? &matchCards[team][player] : NULL;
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

void cardSet_remove(u8* set, int number, CARD_KIND kind) {
    int bit = kind * CARD_COUNT + number;

    set[bit / 8] &= ~(1 << bit % 8);
}

int cardSet_count(const u8* set, CARD_KIND kind) {
    int count = 0;
    int i;

    for (i = 0; i < CARD_COUNT; i++) {
        count += cardSet_has(set, i, kind);
    }
    return count;
}

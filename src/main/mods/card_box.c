#include "main/mods/card_box.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/card_ratings.h"

typedef struct PackOdds {
    u8 gold;                    // in how many of 100 packs the last card is a gold one
    u8 upgrade;                 // and the one before it
    u8 perfect;                 // how many of 1000 packs only have gold ones
    u16 kinds[CARD_KIND_COUNT]; // of 10000 cards. All others are normal
} PackOdds;

static const PackOdds gameOdds = { 70, 20, 10, { 0, 500, 150, 50, 10 } };
static const PackOdds keptOdds = { 40, 8, 5, { 0, 300, 80, 25, 6 } }; // good cards mean more if the players collect them

#define MOST_GOLD_BEHIND 8 // how many points the last gold card is behind Bowser

#define MOST_BATTING 100 // the match goes no higher for power and contact

typedef struct CardGroup {
    u8 character; // CHAR_ID
    u8 copies;
    u8 rating; // of the normal card
} CardGroup;

// The ratings follow the tier list of the community (the third Superstars Off list), which doesn't tell colors apart.
static const CardGroup groups[] = {
    { CHAR_ID_BOWSER, 2, 88 },
    { CHAR_ID_DK, 2, 85 },
    { CHAR_ID_PETEY, 2, 87 },
    { CHAR_ID_BIRDO, 3, 81 },
    { CHAR_ID_YOSHI, 3, 84 },
    { CHAR_ID_KINGBOO, 4, 83 },
    { CHAR_ID_BOO, 4, 80 },
    { CHAR_ID_BRO_HAMMER, 3, 86 },
    { CHAR_ID_BRO_FIRE, 3, 86 },
    { CHAR_ID_BRO_BOOMERANG, 3, 86 },
    { CHAR_ID_MAGIKOOPA_BLUE, 3, 82 },
    { CHAR_ID_MAGIKOOPA_RED, 3, 82 },
    { CHAR_ID_MAGIKOOPA_YELLOW, 3, 82 },
    { CHAR_ID_MAGIKOOPA_GREEN, 3, 82 },
    { CHAR_ID_MARIO, 3, 79 },
    { CHAR_ID_LUIGI, 3, 75 },
    { CHAR_ID_WALUIGI, 3, 78 },
    { CHAR_ID_WARIO, 3, 77 },
    { CHAR_ID_TOADSWORTH, 3, 73 },
    { CHAR_ID_PIANTA_RED, 3, 71 },
    { CHAR_ID_DRYBONES_GREEN, 4, 69 },
    { CHAR_ID_NOKI_GREEN, 4, 74 },
    { CHAR_ID_PARATROOPA_GREEN, 4, 60 },
    { CHAR_ID_TOADETTE, 1, 62 },
    { CHAR_ID_DAISY, 2, 63 },
    { CHAR_ID_BOWSERJR, 2, 64 },
    { CHAR_ID_DIDDY, 2, 65 },
    { CHAR_ID_DIXIE, 2, 70 },
    { CHAR_ID_PIANTA_BLUE, 1, 71 },
    { CHAR_ID_NOKI_BLUE, 1, 74 },
    { CHAR_ID_DRYBONES_BLUE, 1, 69 },
    { CHAR_ID_DRYBONES_RED, 1, 69 },
    { CHAR_ID_PIANTA_YELLOW, 1, 71 },
    { CHAR_ID_MONTY, 3, 56 },
    { CHAR_ID_BABYLUIGI, 1, 54 },
    { CHAR_ID_BABYMARIO, 1, 55 },
    { CHAR_ID_GOOMBA, 1, 53 },
    { CHAR_ID_PARAGOOMBA, 1, 52 },
    { CHAR_ID_TOAD_RED, 1, 67 },
    { CHAR_ID_KOOPA_GREEN, 1, 57 },
    { CHAR_ID_PARATROOPA_RED, 1, 60 },
    { CHAR_ID_PEACH, 2, 66 },
    { CHAR_ID_SHYGUY_BLACK, 1, 59 },
};

// Every card of a character gets better in its own way, for a position that goes with its picture.
typedef struct CardBuild {
    u8 position; // FIELDING_POSITION
    u8 strengths[2]; // CARD_STRENGTH: what it builds on most, and what comes next
    u8 growth; // in percent: weak characters gain more, so that everybody is a star in the best kinds
} CardBuild;

static const CardBuild builds[CARD_COUNT] = {
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_CONTACT }, 165 }, // Bowser
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_GLOVE, STRENGTH_POWER }, 135 }, // Bowser: the blue one
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_POWER, STRENGTH_CONTACT }, 65 }, // DK
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_GLOVE, STRENGTH_SPEED }, 55 }, // DK: throws barrels
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_GLOVE }, 135 }, // Petey
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 150 }, // Petey
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 85 }, // Birdo
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_GLOVE }, 100 }, // Birdo: spits an egg
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_POWER, STRENGTH_GLOVE }, 50 }, // Birdo
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 155 }, // Yoshi: tongue
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 175 }, // Yoshi
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_CONTACT, STRENGTH_POWER }, 75 }, // Yoshi: on a throne
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 70 }, // King Boo: haunts the mansion
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_PITCHING }, 80 }, // King Boo
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_SPEED, STRENGTH_POWER }, 100 }, // King Boo: motorcycle
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_GLOVE }, 65 }, // King Boo
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_POWER }, 120 }, // Boo: wizard
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_PITCHING }, 120 }, // Boo: chases Yoshi
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_GLOVE }, 100 }, // Boo
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_POWER, STRENGTH_GLOVE }, 75 }, // Boo: the big one
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_CONTACT }, 225 }, // Hammer Bro: hammer up
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_GLOVE, STRENGTH_POWER }, 230 }, // Hammer Bro
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_GLOVE, STRENGTH_SPEED }, 190 }, // Hammer Bro: jumps
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_POWER }, 75 }, // Fire Bro: throws fire
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 205 }, // Fire Bro
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_CONTACT }, 195 }, // Fire Bro
    { FIELDING_POSITION_CATCHER, { STRENGTH_CONTACT, STRENGTH_POWER }, 190 }, // Boomerang Bro
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 80 }, // Boomerang Bro: throws
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_GLOVE, STRENGTH_SPEED }, 170 }, // Boomerang Bro: runs
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_GLOVE }, 160 }, // Blue Magikoopa: casts
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_PITCHING }, 115 }, // Blue Magikoopa
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 160 }, // Blue Magikoopa
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 180 }, // Red Magikoopa: flies
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 155 }, // Red Magikoopa
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 120 }, // Red Magikoopa: casts
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 190 }, // Yellow Magikoopa: on a broom
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_PITCHING }, 200 }, // Yellow Magikoopa
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_POWER }, 115 }, // Yellow Magikoopa
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_POWER, STRENGTH_GLOVE }, 100 }, // Green Magikoopa
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 120 }, // Green Magikoopa: casts
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_GLOVE, STRENGTH_PITCHING }, 180 }, // Green Magikoopa
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_CONTACT }, 115 }, // Mario: flies
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_POWER }, 55 }, // Mario: throws fire
    { FIELDING_POSITION_RIGHT_FIELD, { STRENGTH_CONTACT, STRENGTH_POWER }, 65 }, // Mario
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 120 }, // Luigi: deals cards
    { FIELDING_POSITION_RIGHT_FIELD, { STRENGTH_SPEED, STRENGTH_CONTACT }, 110 }, // Luigi
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_POWER }, 65 }, // Luigi
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_PITCHING }, 85 }, // Waluigi
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 195 }, // Waluigi
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_POWER }, 120 }, // Waluigi: with a baseball
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 150 }, // Wario
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_GLOVE }, 150 }, // Wario
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_GLOVE, STRENGTH_POWER }, 60 }, // Wario
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_POWER }, 165 }, // Toadsworth
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 200 }, // Toadsworth
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_CONTACT }, 170 }, // Toadsworth: when he was young
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_GLOVE }, 85 }, // Red Pianta
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_GLOVE, STRENGTH_POWER }, 165 }, // Red Pianta: dances
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 120 }, // Red Pianta
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_CONTACT, STRENGTH_POWER }, 150 }, // Green Dry Bones
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 90 }, // Green Dry Bones
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_GLOVE, STRENGTH_CONTACT }, 155 }, // Green Dry Bones
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_CONTACT }, 150 }, // Green Dry Bones: with wings
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_PITCHING }, 165 }, // Green Noki
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_CONTACT, STRENGTH_SPEED }, 165 }, // Green Noki
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_GLOVE, STRENGTH_SPEED }, 205 }, // Green Noki
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 155 }, // Green Noki
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_PITCHING }, 140 }, // Green Paratroopa
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_GLOVE, STRENGTH_SPEED }, 195 }, // Green Paratroopa: flies
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 140 }, // Green Paratroopa
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_CONTACT, STRENGTH_SPEED }, 150 }, // Green Paratroopa: runs
    { FIELDING_POSITION_RIGHT_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 210 }, // Toadette
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_CONTACT, STRENGTH_GLOVE }, 100 }, // Daisy
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 60 }, // Daisy: at the beach
    { FIELDING_POSITION_RIGHT_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 190 }, // Bowser Jr.: on a horse
    { FIELDING_POSITION_CATCHER, { STRENGTH_POWER, STRENGTH_GLOVE }, 165 }, // Bowser Jr.: with the big mouth
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_SPEED }, 150 }, // Diddy
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_CONTACT }, 150 }, // Diddy: on a frog
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 130 }, // Dixie: with a guitar
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 175 }, // Dixie: jumps
    { FIELDING_POSITION_SHORTSTOP, { STRENGTH_GLOVE, STRENGTH_POWER }, 100 }, // Blue Pianta
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 205 }, // Blue Noki
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_CONTACT, STRENGTH_GLOVE }, 150 }, // Blue Dry Bones
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 90 }, // Red Dry Bones
    { FIELDING_POSITION_CATCHER, { STRENGTH_GLOVE, STRENGTH_POWER }, 105 }, // Yellow Pianta
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_CONTACT }, 220 }, // Monty Mole: jumps out of the ground
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_SPEED }, 210 }, // Monty Mole: winds up
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_POWER, STRENGTH_CONTACT }, 220 }, // Monty Mole: with sunglasses
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_SPEED, STRENGTH_PITCHING }, 160 }, // Baby Luigi
    { FIELDING_POSITION_RIGHT_FIELD, { STRENGTH_SPEED, STRENGTH_CONTACT }, 190 }, // Baby Mario
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_GLOVE }, 180 }, // Goomba
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 210 }, // Paragoomba
    { FIELDING_POSITION_CENTER_FIELD, { STRENGTH_CONTACT, STRENGTH_SPEED }, 160 }, // Red Toad
    { FIELDING_POSITION_SECOND_BASE, { STRENGTH_CONTACT, STRENGTH_GLOVE }, 160 }, // Green Koopa
    { FIELDING_POSITION_LEFT_FIELD, { STRENGTH_SPEED, STRENGTH_GLOVE }, 195 }, // Red Paratroopa
    { FIELDING_POSITION_PITCHER, { STRENGTH_PITCHING, STRENGTH_CONTACT }, 60 }, // Peach: on a deck chair
    { FIELDING_POSITION_THIRD_BASE, { STRENGTH_CONTACT, STRENGTH_GLOVE }, 80 }, // Peach: with a radio
    { FIELDING_POSITION_FIRST_BASE, { STRENGTH_CONTACT, STRENGTH_POWER }, 160 }, // Black Shy Guy
};

// The cards of a pack come from three piles.
typedef enum _PILE { PILE_GOLD, PILE_GOOD, PILE_OTHERS, PILE_COUNT } PILE;

static const u8 pileStarts[PILE_COUNT + 1] = { 0, 41, 71, CARD_COUNT };

static u8 box[CARD_COUNT];
static u8 taken[PILE_COUNT];
static const PackOdds* packOdds = &keptOdds;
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

// Version 1.0.0 had 90 cards. The new ones came in after the other cards of their characters.
int cardBox_findNewNumber(int oldNumber) {
    static const u8 added[] = { 1, 73, 75, 77, 79, 86, 87, 96 };
    int i;

    for (i = 0; i < ARRAY_COUNT(added) && oldNumber >= added[i]; i++) {
        oldNumber++;
    }
    return oldNumber;
}

FIELDING_POSITION cardBox_getPosition(int number) {
    return (FIELDING_POSITION)builds[number].position;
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

void cardBox_setKept(BOOL isKept) {
    packOdds = isKept ? &keptOdds : &gameOdds;
}

static BOOL happens(int percent) {
    return randRangeInclusive(1, 100) <= percent;
}

static CARD_KIND pickKind(void) {
    int roll = randRangeInclusive(1, 10000);
    int kind;

    for (kind = CARD_LEGEND; kind > CARD_NORMAL; kind--) {
        if (roll <= packOdds->kinds[kind]) {
            return (CARD_KIND)kind;
        }
        roll -= packOdds->kinds[kind];
    }
    return CARD_NORMAL;
}

// Which card of a pack comes last: one of the very rare kinds, or else the best player.
static int rateCard(const Card* card) {
    return (card->kind >= CARD_IN_FORM ? 100 * card->kind : 0) + getGroup(card->number)->rating;
}

void cardBox_openPack(Card* cards) {
    u8 piles[PACK_SIZE] = { PILE_OTHERS, PILE_OTHERS, PILE_GOOD, PILE_GOOD, PILE_GOOD };
    BOOL isPerfect = randRangeInclusive(1, 1000) <= packOdds->perfect;
    Card last;
    int i;

    shuffle();
    if (happens(packOdds->gold)) {
        piles[PACK_SIZE - 1] = PILE_GOLD;
    }
    if (happens(packOdds->upgrade)) {
        piles[PACK_SIZE - 2] = PILE_GOLD;
    }
    for (i = 0; i < PACK_SIZE; i++) {
        PILE pile = isPerfect ? PILE_GOLD : (PILE)piles[i];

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

// Of 100 cards. The only normal ones with this rating are Bowser's, which most packs would have then, so they don't count.
static const u8 topChances[CARD_KIND_COUNT] = { 0, 50, 30, 15, 5 };

static CARD_KIND pickTopKind(void) {
    int roll = randRangeInclusive(1, 100);
    int kind;

    for (kind = CARD_LEGEND; roll > topChances[kind]; kind--) {
        roll -= topChances[kind];
    }
    return (CARD_KIND)kind;
}

static BOOL isInPack(const Card* cards, int number) {
    int i;

    for (i = 0; i < PACK_SIZE; i++) {
        if (cards[i].number == number) {
            return TRUE;
        }
    }
    return FALSE;
}

void cardBox_openTopPack(Card* cards) {
    Card top;

    cardBox_openPack(cards);
    if (cardBox_rate(&cards[PACK_SIZE - 1]) >= TOP_CARD_RATING && cards[PACK_SIZE - 1].kind >= CARD_IN_FORM) {
        return; // it was lucky anyway
    }
    top.kind = pickTopKind();
    do {
        top.number = randRangeInclusive(0, CARD_COUNT - 1);
    } while (cardBox_rate(&top) < TOP_CARD_RATING || isInPack(cards, top.number));
    // It takes the place of the first card, so that the best one of the others stays.
    cards[0] = cards[PACK_SIZE - 1];
    cards[PACK_SIZE - 1] = top;
}

int cardBox_getOdds(const Card* card) {
    int goldCards = packOdds->gold + packOdds->upgrade; // in 100 packs
    int kindChance = packOdds->kinds[card->kind];
    int pile;
    int odds;
    int cards;
    int i;

    if (card->kind == CARD_NORMAL) {
        kindChance = 10000;
        for (i = CARD_FOIL; i < CARD_KIND_COUNT; i++) {
            kindChance -= packOdds->kinds[i];
        }
    }
    for (pile = PILE_GOLD; card->number >= pileStarts[pile + 1]; pile++) {
    }
    // How many cards of the pile are in 100000 packs
    cards = (1000 - packOdds->perfect) * (pile == PILE_GOLD ? goldCards : pile == PILE_GOOD ? 300 - goldCards : 200);
    if (pile == PILE_GOLD) {
        cards += 100 * packOdds->perfect * PACK_SIZE;
    }
    odds = (int)(100000.0f * 10000.0f * (pileStarts[pile + 1] - pileStarts[pile]) / ((f32)cards * kindChance) + 0.5f);
    return odds < 1000 ? odds : (odds + 50) / 100 * 100;
}

// ---- What the better kinds add ----

// The first play of two that the character doesn't have yet. If it has both, it may learn the play of another job.
static u32 findPlay(const u32* plays, u32 owned) {
    int i;

    for (i = 0; i < 2; i++) {
        if (!(owned & plays[i])) {
            return plays[i];
        }
    }
    return owned & FIELDING_ABILITIES_SUPER_CURVE ? 0 : FIELDING_ABILITIES_SUPER_CURVE;
}

// What helps most in the field at each position
static const u32 positionPlays[PLAYERS_PER_TEAM][2] = {
    { FIELDING_ABILITIES_SUPER_CATCH, FIELDING_ABILITIES_QUICK_THROW }, // pitcher
    { FIELDING_ABILITIES_LASER, FIELDING_ABILITIES_QUICK_THROW }, // catcher
    { FIELDING_ABILITIES_LASER, FIELDING_ABILITIES_SUPER_CATCH }, // first base
    { FIELDING_ABILITIES_QUICK_THROW, FIELDING_ABILITIES_LASER }, // second base
    { FIELDING_ABILITIES_LASER, FIELDING_ABILITIES_SUPER_CATCH }, // third base
    { FIELDING_ABILITIES_QUICK_THROW, FIELDING_ABILITIES_LASER }, // shortstop
    { FIELDING_ABILITIES_BALL_DASH, FIELDING_ABILITIES_SUPER_CATCH }, // left field
    { FIELDING_ABILITIES_BALL_DASH, FIELDING_ABILITIES_SUPER_CATCH }, // center field
    { FIELDING_ABILITIES_BALL_DASH, FIELDING_ABILITIES_SUPER_CATCH }, // right field
};

// What goes with the first strength
static const u32 strengthPlays[CARD_STRENGTH_COUNT][2] = {
    { FIELDING_ABILITIES_SUPER_CURVE, FIELDING_ABILITIES_LASER },
    { FIELDING_ABILITIES_SUPER_CURVE, FIELDING_ABILITIES_SUPER_CATCH },
    { FIELDING_ABILITIES_QUICK_THROW, FIELDING_ABILITIES_SUPER_CATCH },
    { FIELDING_ABILITIES_LASER, FIELDING_ABILITIES_QUICK_THROW },
    { FIELDING_ABILITIES_BALL_DASH, FIELDING_ABILITIES_QUICK_THROW },
};

// Grounders are easy outs. Strong hitters get a pop fly, which can leave the park, and all others a line drive. The
// captains' star swings stay.
static u8 findStarSwing(const StatTable* stats, const CardBuild* build) {
    if (stats->CaptainStarHitPitch != CAPTAIN_STAR_TYPE_NONE || stats->NonCaptainStarSwing != REGULAR_STAR_SWING_GROUNDER) {
        return REGULAR_STAR_SWING_NONE;
    }
    return build->strengths[0] == STRENGTH_POWER ? REGULAR_STAR_SWING_POPFLY : REGULAR_STAR_SWING_LINEDRIVE;
}

// Both start out the same. From Foil on, the first baseman is a better fielder, but doesn't hit as hard as the catcher.
#define FIELDER_BOWSER_ARM 10
#define FIELDER_BOWSER_SPEED 15
#define FIELDER_BOWSER_POWER 6

static BOOL isFielderBowser(const Card* card) {
    return card->kind != CARD_NORMAL && cardBox_getCharacter(card->number) == CHAR_ID_BOWSER &&
           builds[card->number].position == FIELDING_POSITION_FIRST_BASE;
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

// What would lift a strength above the highest rating goes to the other strengths instead: first to the character's two,
// then to the rest, which stay level as far as they can.
static void spreadPoints(const StatTable* stats, CardBoost* boost) {
    static const u8 ratings[CARD_STRENGTH_COUNT] = { RATING_POWER, RATING_CONTACT, RATING_PITCHING, RATING_ARM, RATING_SPEED };
    int rooms[CARD_STRENGTH_COUNT];
    int points = 0;
    int before;
    int i;

    for (i = 0; i < CARD_STRENGTH_COUNT; i++) {
        rooms[i] = cardRatings_getRoom(stats, (CARD_RATING)ratings[i]);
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
        { 0, 0, 0 }, { 12, 4, 0 }, { 16, 10, 3 }, { 23, 15, 6 }, { 30, 20, 10 },
    };
    // Whatever a card builds on, it gets what its position needs: pitchers their pitches, infielders and catchers the arm
    // and outfielders the speed.
    static const u8 needs[PLAYERS_PER_TEAM] = {
        STRENGTH_PITCHING, STRENGTH_GLOVE, STRENGTH_GLOVE, STRENGTH_GLOVE, STRENGTH_GLOVE,
        STRENGTH_GLOVE,    STRENGTH_SPEED, STRENGTH_SPEED, STRENGTH_SPEED,
    };
    const CardBuild* build = &builds[card->number];
    int need = needs[build->position];
    int kind = card->kind;
    int learned = kind - (build->strengths[0] == STRENGTH_GLOVE ? CARD_FOIL : CARD_IN_FORM); // the best fielders learn sooner
    int i;

    read->strengths[0] = build->strengths[0];
    read->strengths[1] = build->strengths[1];
    for (i = 0; i < CARD_STRENGTH_COUNT; i++) {
        read->amounts[i] = amounts[kind][2] * build->growth / 100;
    }
    read->amounts[need] = amounts[kind][1] * build->growth / 100;
    read->amounts[read->strengths[0]] = amounts[kind][0] * build->growth / 100;
    read->amounts[read->strengths[1]] = amounts[kind][1] * build->growth / 100;
    if (isFielderBowser(card)) {
        read->amounts[STRENGTH_GLOVE] += FIELDER_BOWSER_ARM;
        read->amounts[STRENGTH_SPEED] += FIELDER_BOWSER_SPEED;
    }
    spreadPoints(stats, read);
    read->plays[0] = learned >= 1 ? findPlay(positionPlays[build->position], stats->FieldingStats) : 0;
    read->plays[1] =
        learned >= 2 ? findPlay(strengthPlays[build->strengths[0]], stats->FieldingStats | read->plays[0]) : 0;
    read->starSwing = kind >= CARD_IN_FORM ? findStarSwing(stats, build) : REGULAR_STAR_SWING_NONE;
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
    if (read.starSwing != REGULAR_STAR_SWING_NONE) {
        stats->NonCaptainStarSwing = read.starSwing;
    }
    if (isFielderBowser(card)) {
        stats->ChargeHitPower -= FIELDER_BOWSER_POWER;
    }
}

int cardBox_rate(const Card* card) {
    static const u8 highest[CARD_KIND_COUNT] = { 88, 90, 92, 95, 99 };
    // How much of the distance behind the gold cards stays, in percent. As Legends, all others are the same.
    static const u8 distances[CARD_KIND_COUNT] = { 100, 90, 65, 35, 0 };
    static const u8 montyLegends[] = { 93, 94, 95 };
    const CardGroup* group = getGroup(card->number);
    int behind = highest[CARD_NORMAL] - group->rating;

    if (group->character == CHAR_ID_MONTY && card->kind == CARD_LEGEND) {
        return montyLegends[card->number - cardBox_getFirst(CHAR_ID_MONTY)];
    }
    if (behind > MOST_GOLD_BEHIND) {
        behind = MOST_GOLD_BEHIND + 1 + (behind - MOST_GOLD_BEHIND - 1) * distances[card->kind] / 100;
    }
    return highest[card->kind] - behind - isFielderBowser(card);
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

#include "main/mods/smart_random_teams.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/duplicates.h"
#include "main/mods/stat_bars.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"

#define PITCHER_WEIGHT 4 // a strong pitcher is worth more than their fielding elsewhere
#define STRONG_PITCHER 6
#define BATTING_WEIGHT 12.0f // nine good batters are worth about as much as a good defense with a strong pitcher
#define TYPICAL_TEAM_RATING 181.0f // what random teams have on average
#define FAIR_GAP 2.0f // less than one better fielder
#define FAIR_TRIES 150
#define POSITION_SETS (1 << PLAYERS_PER_TEAM) // every set of taken positions, one bit each

typedef struct PositionRating {
    /* 0x0 */ E(s8, CHAR_ID) charID; // the first colour
    /* 0x1 */ u8 rating[PLAYERS_PER_TEAM]; // by FIELDING_POSITION, 0 to 10
} PositionRating;

// How well each character plays each position, from the competitive community's guides and the character stats.
static const PositionRating positionRatings[NUM_BASE_CHARACTERS] = {
    //  P  C  1B 2B 3B SS LF CF RF
    { CHAR_ID_MARIO, { 4, 3, 4, 4, 4, 4, 6, 6, 10 } },
    { CHAR_ID_LUIGI, { 4, 3, 6, 4, 6, 4, 6, 6, 8 } },
    { CHAR_ID_DK, { 2, 6, 5, 10, 5, 10, 3, 3, 3 } },
    { CHAR_ID_DIDDY, { 9, 4, 4, 4, 4, 4, 7, 7, 7 } },
    { CHAR_ID_PEACH, { 7, 2, 4, 5, 4, 5, 4, 4, 4 } },
    { CHAR_ID_DAISY, { 6, 2, 4, 7, 4, 7, 4, 4, 4 } },
    { CHAR_ID_YOSHI, { 3, 2, 4, 9, 4, 7, 10, 8, 7 } },
    { CHAR_ID_BABYMARIO, { 3, 1, 2, 2, 2, 2, 5, 5, 7 } },
    { CHAR_ID_BABYLUIGI, { 3, 1, 2, 2, 2, 2, 5, 5, 6 } },
    { CHAR_ID_BOWSER, { 1, 9, 7, 5, 7, 5, 1, 1, 1 } },
    { CHAR_ID_WARIO, { 2, 5, 5, 8, 5, 8, 3, 3, 3 } },
    { CHAR_ID_WALUIGI, { 8, 5, 8, 5, 8, 5, 3, 3, 3 } },
    { CHAR_ID_KOOPA_GREEN, { 4, 3, 4, 5, 4, 4, 4, 4, 4 } },
    { CHAR_ID_TOAD_RED, { 3, 3, 4, 4, 4, 4, 5, 5, 5 } },
    { CHAR_ID_BOO, { 10, 2, 5, 4, 5, 4, 5, 5, 5 } },
    { CHAR_ID_TOADETTE, { 2, 2, 3, 3, 3, 3, 7, 7, 9 } },
    { CHAR_ID_SHYGUY_RED, { 5, 2, 6, 4, 4, 4, 4, 4, 4 } },
    { CHAR_ID_BIRDO, { 3, 4, 5, 10, 5, 10, 4, 4, 4 } },
    { CHAR_ID_MONTY, { 3, 3, 3, 3, 3, 3, 4, 4, 4 } },
    { CHAR_ID_BOWSERJR, { 2, 5, 5, 4, 5, 4, 4, 4, 7 } },
    { CHAR_ID_PARATROOPA_RED, { 5, 4, 6, 4, 6, 4, 8, 8, 5 } },
    { CHAR_ID_PIANTA_BLUE, { 1, 8, 5, 9, 5, 9, 1, 1, 1 } },
    { CHAR_ID_NOKI_BLUE, { 5, 3, 4, 5, 4, 5, 8, 8, 5 } },
    { CHAR_ID_BRO_HAMMER, { 1, 8, 7, 4, 7, 4, 2, 4, 2 } },
    { CHAR_ID_TOADSWORTH, { 4, 2, 3, 3, 3, 3, 6, 8, 4 } },
    { CHAR_ID_MAGIKOOPA_BLUE, { 5, 3, 10, 3, 10, 3, 1, 1, 1 } },
    { CHAR_ID_KINGBOO, { 1, 6, 9, 4, 9, 4, 1, 1, 1 } },
    { CHAR_ID_PETEY, { 1, 10, 6, 4, 6, 4, 1, 1, 1 } },
    { CHAR_ID_DIXIE, { 8, 6, 4, 4, 4, 4, 6, 6, 6 } },
    { CHAR_ID_GOOMBA, { 4, 2, 3, 3, 3, 3, 3, 3, 3 } },
    { CHAR_ID_PARAGOOMBA, { 3, 3, 6, 4, 6, 4, 7, 7, 6 } },
    { CHAR_ID_DRYBONES_GRAY, { 4, 4, 4, 6, 4, 6, 5, 7, 4 } },
};

// Random picks that bat right-handed whatever their usual side. Kept by character, as the lineup can change order.
static u8 batsRight[TEAMS_PER_GAME][NUM_CHOOSABLE_CHARACTERS];

static s32 findVariantGroup(s32 charID) {
    s32 group;
    s32 i;

    for (group = 0; group < CSS_VARIANT_GROUPS; group++) {
        for (i = 0; i < CSS_VARIANTS_PER_GROUP; i++) {
            if (variantPairs[group][i] == charID) {
                return group;
            }
        }
    }
    return -1;
}

static const u8* getRatings(s32 charID) {
    s32 group = findVariantGroup(charID);
    s32 i;

    if (group != -1) {
        charID = variantPairs[group][0];
    }
    for (i = 0; i < NUM_BASE_CHARACTERS - 1; i++) {
        if (positionRatings[i].charID == charID) {
            break;
        }
    }
    return positionRatings[i].rating;
}

// Finds the assignment with the highest total rating. Slot n is placed once the set holds n positions, so each set
// needs only its best total and the position its last slot took. Returns the total.
static s32 choosePositions(const s8* players, s8* positions) {
    static u8 best[POSITION_SETS];
    static s8 last[POSITION_SETS];
    s32 set;
    s32 slot;
    s32 position;
    s32 total;
    const u8* ratings[PLAYERS_PER_TEAM];

    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        ratings[slot] = getRatings(players[slot]);
    }
    best[0] = 0;
    for (set = 1; set < POSITION_SETS; set++) {
        slot = -1;
        for (position = 0; position < PLAYERS_PER_TEAM; position++) {
            if (set & (1 << position)) {
                slot++;
            }
        }
        best[set] = 0;
        last[set] = FIELDING_POSITION_NONE;
        for (position = 0; position < PLAYERS_PER_TEAM; position++) {
            if (set & (1 << position)) {
                total = ratings[slot][position];
                if (position == FIELDING_POSITION_PITCHER) {
                    total *= PITCHER_WEIGHT;
                }
                total += best[set & ~(1 << position)];
                if (last[set] == FIELDING_POSITION_NONE || total > best[set]) {
                    best[set] = total;
                    last[set] = position;
                }
            }
        }
    }
    set = POSITION_SETS - 1;
    for (slot = PLAYERS_PER_TEAM - 1; slot >= 0; slot--) {
        position = last[set];
        positions[slot] = position;
        set &= ~(1 << position);
    }
    return best[POSITION_SETS - 1];
}

// The colour with a line drive star swing, or else the best one with a pop fly.
static s32 chooseColour(s32 charID, s32 position) {
    s32 group = findVariantGroup(charID);

    if (group == -1) {
        return charID;
    }
    switch (variantPairs[group][0]) {
    // Line drive
    case CHAR_ID_PARATROOPA_RED:
        return CHAR_ID_PARATROOPA_GREEN;
    case CHAR_ID_NOKI_BLUE:
        return CHAR_ID_NOKI_GREEN;
    case CHAR_ID_DRYBONES_GRAY:
        return CHAR_ID_DRYBONES_GREEN;
    case CHAR_ID_BRO_HAMMER:
        return CHAR_ID_BRO_BOOMERANG;
    case CHAR_ID_MAGIKOOPA_BLUE: // every colour has it: green has the better curve, blue hits best
        return position == FIELDING_POSITION_PITCHER ? CHAR_ID_MAGIKOOPA_GREEN : CHAR_ID_MAGIKOOPA_BLUE;
    // Pop fly
    case CHAR_ID_KOOPA_GREEN:
        return CHAR_ID_KOOPA_RED;
    case CHAR_ID_TOAD_RED: // purple has it too, with less bat reach
        return CHAR_ID_TOAD_RED;
    case CHAR_ID_SHYGUY_RED: // black has it too
        return CHAR_ID_SHYGUY_RED;
    case CHAR_ID_PIANTA_BLUE:
        return CHAR_ID_PIANTA_RED;
    default:
        return charID;
    }
}

// How good a team is as a whole: its defense in the best positions, and its batters.
static f32 rateTeam(const s8* players) {
    s8 positions[PLAYERS_PER_TEAM];
    f32 rating = choosePositions(players, positions);
    s32 slot;

    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        s32 charID = chooseColour(players[slot], positions[slot]);

        rating += BATTING_WEIGHT *
                  statBars_rateBatting(
                      &Static_Stats_Tables.characterStats[charID / CHAR_STATS_PER_ROW][charID % CHAR_STATS_PER_ROW].stats);
    }
    return rating;
}

static BOOL isStrongPitcher(s32 charID) {
    return getRatings(charID)[FIELDING_POSITION_PITCHER] >= STRONG_PITCHER;
}

static BOOL hasStrongPitcher(const s8* players) {
    s32 slot;

    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        if (isStrongPitcher(players[slot])) {
            return TRUE;
        }
    }
    return FALSE;
}

// The characters a random player can become, in their first colour. With Copies on that is everyone, taken or not.
static s32 listFreeCharacters(u8 team, s8* free) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < NUM_BASE_CHARACTERS; i++) {
        s32 charID = positionRatings[i].charID;

        if (mods_areDuplicatesAllowed()) {
            if (mods_isCaptainOptional() && charID == Static_Stats_Tables.captainSelectedID[team]) {
                continue;
            }
        } else if (Static_Stats_Tables.charOnCharacterGridSelected[charID]) {
            continue;
        }
        free[count++] = charID;
    }
    return count;
}

static f32 getGap(const s8* players, f32 target) {
    f32 gap = rateTeam(players) - target;

    return gap < 0.0f ? -gap : gap;
}

void mods_chooseFairTeam(u8 team, const u8* picked, BOOL hasOpponent, s8* players) {
    s8 free[NUM_BASE_CHARACTERS];
    s8 randomSlots[PLAYERS_PER_TEAM];
    s32 freeCount = listFreeCharacters(team, free);
    s32 randomCount = 0;
    BOOL canRepeat = mods_areDuplicatesAllowed();
    BOOL hasPitcher;
    f32 target = hasOpponent ? rateTeam(cursorPositions.roster.rosterCharID[team ^ 1]) : TYPICAL_TEAM_RATING;
    f32 gap;
    s32 slot;
    s32 i;

    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        players[slot] = cursorPositions.roster.rosterCharID[team][slot];
        if (!picked[slot]) {
            randomSlots[randomCount++] = slot;
            if (canRepeat) {
                players[slot] = free[randRangeInclusive(0, freeCount - 1)];
            }
        }
    }
    if (randomCount == 0 || freeCount == 0) {
        return;
    }

    // A team without a strong pitcher gets one, in place of one of the random players.
    if (!hasStrongPitcher(players)) {
        s8 pitchers[NUM_BASE_CHARACTERS];
        s32 pitcherCount = 0;

        for (i = 0; i < freeCount; i++) {
            if (isStrongPitcher(free[i])) {
                pitchers[pitcherCount++] = i;
            }
        }
        if (pitcherCount != 0) {
            s32 pitcher = pitchers[randRangeInclusive(0, pitcherCount - 1)];
            s8 replaced;

            slot = randomSlots[randRangeInclusive(0, randomCount - 1)];
            replaced = players[slot];
            players[slot] = free[pitcher];
            if (!canRepeat) {
                free[pitcher] = replaced;
            }
        }
    }

    // Random changes that bring the team closer to the other one, until they are about as good.
    hasPitcher = hasStrongPitcher(players);
    gap = getGap(players, target);
    for (i = 0; i < FAIR_TRIES && gap > FAIR_GAP; i++) {
        s32 pick = randRangeInclusive(0, freeCount - 1);
        s8 replaced;
        f32 newGap;

        slot = randomSlots[randRangeInclusive(0, randomCount - 1)];
        replaced = players[slot];
        players[slot] = free[pick];
        newGap = getGap(players, target);
        if (newGap < gap && hasStrongPitcher(players) == hasPitcher) {
            gap = newGap;
            if (!canRepeat) {
                free[pick] = replaced;
            }
        } else {
            players[slot] = replaced;
        }
    }
}

static BOOL isPopFlyColour(s32 charID) {
    return charID == CHAR_ID_KOOPA_RED || charID == CHAR_ID_TOAD_RED || charID == CHAR_ID_SHYGUY_RED ||
           charID == CHAR_ID_PIANTA_RED;
}

void mods_resetBattingSides(u8 team) {
    s32 i;

    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        batsRight[team][i] = FALSE;
    }
}

void mods_clearBattingSide(u8 team, s32 charID) {
    batsRight[team][charID] = FALSE;
}

s32 mods_getBattingSide(u8 team, s32 charID, s32 defaultSide) {
    if (charID >= 0 && charID < NUM_CHOOSABLE_CHARACTERS && batsRight[team][charID]) {
        return BATTING_HAND_RIGHT;
    }
    return defaultSide;
}

void mods_arrangeRandomTeam(u8 team, const u8* picked) {
    s32 captain = Static_Stats_Tables.captainSelectedID[team];
    s32 slot;
    s32 charID;

    choosePositions(cursorPositions.roster.rosterCharID[team], cursorPositions.roster.signedPositionSwapMapping[team]);
    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        if (!picked[slot]) {
            charID = chooseColour(cursorPositions.roster.rosterCharID[team][slot],
                                  cursorPositions.roster.positionSwapMapping[team][slot]);
            cursorPositions.roster.rosterCharID[team][slot] = charID;
            batsRight[team][charID] = isPopFlyColour(charID);
            cursorPositions.roster.chemWCaptain[team][slot] =
                Static_Stats_Tables.characterStats[charID / CHAR_STATS_PER_ROW][charID % CHAR_STATS_PER_ROW]
                    .chemistryByCharacter[captain];
        }
    }
}

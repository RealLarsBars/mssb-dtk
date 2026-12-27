#include "main/mods/smart_batting_order.h"
#include "main/mods/smart_random_teams.h"
#include "main/frontend/mb_subfunc.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"

#define CHEM_HIGH_MIN 90 // good chemistry
#define RUNNERS_BEFORE 3 // how many of the batters before one can still be on base

typedef struct Hitter {
    f32 onBase; // rough chance to get on base
    f32 power;  // rough chance to hit a home run with a charged swing
    BOOL hasLineDriveStar;
} Hitter;

static Hitter hitters[PLAYERS_PER_TEAM];
static u8 isLinked[PLAYERS_PER_TEAM][PLAYERS_PER_TEAM]; // whether the first player boosts the second one from base

static void rateHitters(u8 team) {
    s32 i;
    s32 j;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const StatTable* stats = &inMemRoster[team][i].stats;
        f32 charge = stats->ChargeHitPower / 100.0f;

        // Slap hits decide who gets on base, and a fast runner beats out more of them.
        hitters[i].onBase = (0.6f * stats->SlapContactSize + 0.3f * stats->SlapHitPower + 0.25f * stats->Speed) / 100.0f;
        // Distance is what makes a home run, so a little more power counts for a lot.
        hitters[i].power = charge * charge * charge;
        if (stats->HitTrajectoryHighLow == TRAJ_HIGH_LOW_HIGH) {
            hitters[i].power *= 1.25f;
        } else if (stats->HitTrajectoryHighLow == TRAJ_HIGH_LOW_LOW) {
            hitters[i].power *= 0.75f;
        }
        hitters[i].hasLineDriveStar = stats->NonCaptainStarSwing == REGULAR_STAR_SWING_LINEDRIVE;
        for (j = 0; j < PLAYERS_PER_TEAM; j++) {
            isLinked[j][i] = j != i && inMemRoster[team][i].chemistryByCharacter[inMemRoster[team][j].stats.CharID] >= CHEM_HIGH_MIN;
        }
    }
}

// How good a batting order is. It adds up what every batter can do with the runners that are likely to be on base.
static f32 rateOrder(const u8* order) {
    // The chance that somebody who got on base 1, 2 or 3 batters ago is still there.
    static const f32 stillOnBase[RUNNERS_BEFORE] = { 0.8f, 0.5f, 0.3f };
    f32 total = 0.0f;
    s32 slot;
    s32 back;

    for (slot = 0; slot < PLAYERS_PER_TEAM; slot++) {
        const Hitter* batter = &hitters[order[slot]];
        f32 runners = 0.0f;
        f32 links = 0.0f;
        f32 value;

        for (back = 1; back <= RUNNERS_BEFORE; back++) {
            s32 before = slot - back;
            f32 chance = stillOnBase[back - 1];

            if (before < 0) {
                before += PLAYERS_PER_TEAM;
                chance *= 0.2f; // nobody is on base when the game starts, and those rounds are what the first batters are for
            }
            chance *= hitters[order[before]].onBase;
            runners += chance;
            if (isLinked[order[before]][order[slot]]) {
                links += chance;
            }
        }
        // One linked runner adds 10% power to a charged swing, which is a third more home runs, and 5% contact.
        value = batter->power * (1.0f + runners) * (1.0f + 0.33f * links) +
                batter->onBase * (0.3f + 0.25f * runners) * (1.0f + 0.05f * links);
        if (batter->hasLineDriveStar) {
            value += 0.1f * runners; // star swings are saved for when there is somebody to drive in
            if (hitters[order[slot == 0 ? PLAYERS_PER_TEAM - 1 : slot - 1]].hasLineDriveStar) {
                value -= 0.05f; // and they are better spread out
            }
        }
        total += value * (1.0f - 0.08f * slot); // the first batters get the most turns
    }
    return total;
}

// Moves one player at a time to the slot that helps most, until no move helps.
static f32 improveOrder(u8* order) {
    f32 best = rateOrder(order);
    BOOL improved;

    do {
        u8 tryOrder[PLAYERS_PER_TEAM];
        u8 bestOrder[PLAYERS_PER_TEAM];
        s32 from;
        s32 to;
        s32 swap;
        s32 i;
        f32 rating;

        improved = FALSE;
        for (from = 0; from < PLAYERS_PER_TEAM; from++) {
            for (to = 0; to < PLAYERS_PER_TEAM; to++) {
                for (swap = 0; swap < 2; swap++) {
                    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                        tryOrder[i] = order[i];
                    }
                    if (swap) {
                        tryOrder[from] = order[to];
                    } else {
                        for (i = from; i < to; i++) {
                            tryOrder[i] = order[i + 1];
                        }
                        for (i = from; i > to; i--) {
                            tryOrder[i] = order[i - 1];
                        }
                    }
                    tryOrder[to] = order[from];
                    rating = rateOrder(tryOrder);
                    if (rating > best + 0.0001f) {
                        best = rating;
                        improved = TRUE;
                        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                            bestOrder[i] = tryOrder[i];
                        }
                    }
                }
            }
        }
        if (improved) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                order[i] = bestOrder[i];
            }
        }
    } while (improved);
    return best;
}

static void chooseOrder(u8* order) {
    f32 best = 0.0f;
    s32 start;
    s32 i;

    // Different starting orders, as one alone can get stuck short of the best.
    for (start = 0; start < PLAYERS_PER_TEAM; start++) {
        u8 tryOrder[PLAYERS_PER_TEAM];
        f32 rating;

        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            tryOrder[i] = (i * (start % 2 == 0 ? 1 : 2) + start) % PLAYERS_PER_TEAM;
        }
        rating = improveOrder(tryOrder);
        if (start == 0 || rating > best) {
            best = rating;
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                order[i] = tryOrder[i];
            }
        }
    }
}

void mods_arrangeBattingOrder(u8 team) {
    static CharacterStats players[PLAYERS_PER_TEAM];
    u8 positions[PLAYERS_PER_TEAM];
    u8 order[PLAYERS_PER_TEAM];
    s32 i;

    rateHitters(team);
    chooseOrder(order);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        players[i] = inMemRoster[team][i];
        positions[i] = lineUpInfoStruct[team][i].fieldingPosition;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        CharacterStats* player = &inMemRoster[team][i];

        *player = players[order[i]];
        player->stats.BattingStance = mods_getBattingSide(team, player->stats.CharID, player->stats.BattingStance);
        lineUpInfoStruct[team][i].fieldingPosition = positions[order[i]];
    }
    buildHighChemTeammates(team);
}

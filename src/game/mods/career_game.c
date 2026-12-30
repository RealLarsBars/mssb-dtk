#include "game/mods/career_game.h"
#include "game/mods/achievement_game.h"
#include "game/mods/hit_log.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "game/stats/result_stats.h"
#include "main/mods/card_stats.h"
#include "main/mods/card_sharing.h"
#include "main/mods/profiles.h"
#include "main/mods/recent_games.h"
#include "main/mods/season_store.h"
#include "main/mods/ultimate_team.h"
#include "main/team_management/roster_data.h"
#include "string.h"

// A pitch covers a 240th of its speed in a frame. See hit_log.c for the rest.
#define TENTHS_OF_MPH_PER_PITCH_SPEED (10.0f * 60.0f * (90.0f / 26.9f) * (15.0f / 22.0f) / 240.0f)

static void add(u16* total, int amount) {
    int sum = *total + amount;

    *total = sum < 0xFFFF ? sum : 0xFFFF;
}

static void raise(u16* best, int value) {
    if (value > *best) {
        *best = value;
    }
}

static void addDetails(CareerDetails* career, const StatisticsBatter* batting, const StatisticsPitcher* pitching,
                       const HitLog* log) {
    career->totalHitSpeed += log->totalSpeed;
    raise(&career->topHitSpeed, log->topSpeed);
    add(&career->ballsInPlay, log->count);
    add(&career->hardHits, log->hardCount);
    add(&career->plateAppearances, batting->plateAppearances);
    add(&career->atBats, batting->AtBats);
    add(&career->hits, batting->Hits);
    add(&career->doubles, batting->Doubles);
    add(&career->triples, batting->Triples);
    add(&career->homeRuns, batting->HomeRuns);
    add(&career->walks, batting->Walks_4Balls);
    add(&career->hitByPitch, batting->Walks_Hit);
    add(&career->strikeouts, batting->Strikeouts);
    add(&career->sacFlies, batting->SacFlies);
    add(&career->doublePlays, batting->GIDP);
    add(&career->atBatsInScoringPosition, batting->AB_W_RISP);
    add(&career->hitsInScoringPosition, batting->hits_W_RISP);
    add(&career->starHits, batting->StarHitsActivated);

    add(&career->fieldingPlays, batting->fielder_playsInvolvedIn);
    add(&career->errors, batting->runnersAdvancedAgainst); // it goes up with every error

    add(&career->losses, pitching->losses);
    add(&career->saves, pitching->saves);
    add(&career->completeGames, pitching->completeGames);
    add(&career->shutouts, pitching->shutouts);
    add(&career->outsPitched, pitching->outsAsPitcher);
    add(&career->pitcherStrikeouts, pitching->strikeouts);
    add(&career->walksAllowed, pitching->walks);
    add(&career->battersHit, pitching->battersHit);
    add(&career->hitsAllowed, pitching->hitsAllowed);
    add(&career->homeRunsAllowed, pitching->homeRunsAllowed);
    add(&career->battersFaced, pitching->battersFaced);
    add(&career->pitches, pitching->pitchesThrown);
    raise(&career->topPitchSpeed, pitching->maxPitchSpeed * TENTHS_OF_MPH_PER_PITCH_SPEED);
}

static void addPlayer(Profile* profile, int team, int player) {
    int character = inMemRoster[team][player].stats.CharID;
    const StatisticsBatter* batting = &BatterStats_P1_P2[team][player];
    const StatisticsPitcher* pitching = &PitcherStats_P1_P2[team][player];
    const HitLog* log = &hitLog[team][player];
    CareerStats* career;

    if (character < 0 || character >= NUM_CHOOSABLE_CHARACTERS) {
        return;
    }
    career = &profile->stats[character];
    add(&career->games, 1);
    add(&career->atBats, batting->AtBats);
    add(&career->hits, batting->Hits);
    add(&career->homeRuns, batting->HomeRuns);
    add(&career->runsBattedIn, batting->RBI);
    add(&career->runs, batting->runs);
    add(&career->stolenBases, batting->BasesStolen);
    add(&career->bigPlays, batting->BigPlays);
    add(&career->pitchingWins, pitching->wins);
    add(&career->outsPitched, pitching->outsAsPitcher);
    add(&career->strikeouts, pitching->strikeouts);
    add(&career->earnedRuns, pitching->earnedRunsAllowed);
    if (StatsScreenScores.mvpKind != MVP_KIND_NONE && StatsScreenScores.mvpRosterLoc[team] == player) {
        add(&career->mvps, 1);
    }
    raise(&career->longestHomer, log->longestHomer);
    addDetails(&profile->details[character], batting, pitching, log);
}

static void addResult(int profile, int opponent, int team) {
    ProfileRecord* record = &profiles[profile].records[opponent];

    if (StatsScreenScores.winnerSlot == team) {
        add(&record->wins, 1);
    } else if (StatsScreenScores.winnerSlot == !team) {
        add(&record->losses, 1);
    }
    add(&record->runsFor, StatsScreenScores.scores[team].total);
    add(&record->runsAgainst, StatsScreenScores.scores[!team].total);
}

static int getProfiles(int team, s8* found) {
    return g_GameLogic.teamIsCPU[team] ? 0 : profiles_getForTeam(g_GameLogic.teamPort[team], found);
}

static void readStats(int team, BOOL hasCards, SeasonStats* stats) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const StatisticsBatter* batting = &BatterStats_P1_P2[team][i];
        const StatisticsPitcher* pitching = &PitcherStats_P1_P2[team][i];
        int player = inMemRoster[team][i].stats.CharID;
        SeasonStats game;
        int k;

        if (hasCards) {
            const Card* card = cardBox_getPlayer(team, i);

            // A game that was loaded from the memory card only knows the characters.
            player = card != NULL ? SEASON_CARD(card->number, card->kind) : cardBox_getFirst(player);
        }
        game.player = player + 1;
        game.games = 1;
        for (k = 0; k < i; k++) {
            if (stats[k].player == game.player) {
                game.games = 0; // copies share their stats, and it is one game for them
            }
        }
        game.pitchingWins = pitching->wins;
        game.steals = batting->BasesStolen;
        game.atBats = batting->AtBats;
        game.hits = batting->Hits;
        game.homeRuns = batting->HomeRuns;
        game.runsBattedIn = batting->RBI;
        game.runs = batting->runs;
        game.outsPitched = pitching->outsAsPitcher;
        game.earnedRuns = pitching->earnedRunsAllowed;
        game.strikeouts = pitching->strikeouts;
        stats[i] = game;
    }
}

// A season can take it in later.
static void addRecentGame(const s8* owners, int innings) {
    static RecentGame game ATTRIBUTE_ALIGN(32);
    int team;

    memset(&game, 0, sizeof(game));
    game.id = cardSharing_makeID();
    game.innings = innings;
    game.hasCards = cardBox_isPlaying();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        int runs = StatsScreenScores.scores[team].total;

        strcpy(game.names[team], owners[team] != PROFILE_NONE ? profiles_getName(owners[team]) : "GUEST");
        game.runs[team] = runs < SEASON_NOT_PLAYED ? runs : SEASON_NOT_PLAYED - 1;
        readStats(team, game.hasCards, game.stats[team]);
    }
    recentGames_add(&game);
    profiles_noteChange(); // so that it gets saved
}

// Whether a player before this one is a copy of the same card. All copies share their stats, but it is one game for
// them.
static BOOL playsAlready(int team, int player) {
    const Card* card = cardBox_getPlayer(team, player);
    int i;

    for (i = 0; i < player; i++) {
        const Card* other = cardBox_getPlayer(team, i);

        if (other->number == card->number && other->kind == card->kind) {
            return TRUE;
        }
    }
    return FALSE;
}

// Each card keeps its own stats for everybody who plays with it, also a card that they only had for this game.
static void addCardStats(int team, const s8* found, int count) {
    int i;
    int k;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const StatisticsBatter* batting = &BatterStats_P1_P2[team][i];
        const StatisticsPitcher* pitching = &PitcherStats_P1_P2[team][i];
        CardStats game;

        game.games = !playsAlready(team, i);
        game.atBats = batting->AtBats;
        game.hits = batting->Hits;
        game.homeRuns = batting->HomeRuns;
        game.runsBattedIn = batting->RBI;
        game.outsPitched = pitching->outsAsPitcher;
        game.strikeouts = pitching->strikeouts;
        game.earnedRuns = pitching->earnedRunsAllowed;
        for (k = 0; k < count; k++) {
            cardStats_add(found[k], cardBox_getPlayer(team, i), &game);
        }
    }
}

static int countHomeRuns(int team) {
    int count = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        count += BatterStats_P1_P2[team][i].HomeRuns;
    }
    return count;
}

// The mercy rule and Start Mid-Game can end a match before it had an inning. A win of the home team in the bottom of the
// last inning leaves outs over.
static BOOL hadWholeInning(void) {
    BOOL isHomeWin = g_Scores.Inning >= g_Scores.inningLimit && g_Scores.halfInning != 0 &&
                     g_Scores.scores[1].total > g_Scores.scores[0].total;
    int outs = 0;
    int team;
    int i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            outs += PitcherStats_P1_P2[team][i].outsAsPitcher;
        }
    }
    return outs >= (isHomeWin ? 1 : TEAMS_PER_GAME) * OUTS_PER_HALF_INNING;
}

// Only games between people count for the stats. Teammates in Doubles each get the whole team's game.
void mods_addGameToCareers(void) {
    s8 found[TEAMS_PER_GAME][PAD_MAX_CONTROLLERS];
    int counts[TEAMS_PER_GAME];
    BOOL isBetweenPeople = !g_GameLogic.teamIsCPU[0] && !g_GameLogic.teamIsCPU[1];
    BOOL isRewarded = isBetweenPeople && hadWholeInning();
    int innings = 0;
    int team;
    int i;
    int j;

    if (!mods_isMatch()) {
        return;
    }
    achievementGame_reset();
    counts[0] = getProfiles(0, found[0]);
    counts[1] = getProfiles(1, found[1]);
    for (team = 0; team < TEAMS_PER_GAME && isBetweenPeople && cardBox_isPlaying(); team++) {
        addCardStats(team, found[team], counts[team]);
    }
    if (isRewarded) {
        innings = g_Scores.Inning > g_Scores.inningLimit ? g_Scores.Inning : g_Scores.inningLimit;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        ultimateTeam_endGame(found[team], isRewarded ? counts[team] : 0, innings, countHomeRuns(team),
                             StatsScreenScores.winnerSlot == team, StatsScreenScores.scores[!team].total == 0);
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < counts[team]; i++) {
            int index = found[team][i];
            Profile* profile = &profiles[index];

            for (j = 0; isBetweenPeople && j < PLAYERS_PER_TEAM; j++) {
                addPlayer(profile, team, j);
            }
            if (isBetweenPeople) {
                add(&profile->wins, StatsScreenScores.winnerSlot == team);
                add(&profile->losses, StatsScreenScores.winnerSlot == !team);
                for (j = 0; j < counts[!team]; j++) {
                    addResult(index, found[!team][j], team);
                }
                if (counts[!team] == 0) {
                    addResult(index, index, team); // guests
                }
            }
            achievementGame_add(index, team);
            profiles_noteChange();
        }
    }
    if (tournament_isPlaying() && tournament_isSeason()) {
        for (team = 0; team < TEAMS_PER_GAME; team++) {
            readStats(team, seasonMatch.hasCards, seasonMatch.stats[team]);
        }
    } else if (isRewarded && StatsScreenScores.winnerSlot != WINNER_SLOT_TIE) {
        s8 owners[TEAMS_PER_GAME];

        for (team = 0; team < TEAMS_PER_GAME; team++) {
            owners[team] = counts[team] != 0 ? found[team][0] : PROFILE_NONE;
        }
        addRecentGame(owners, innings);
    }
}

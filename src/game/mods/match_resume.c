#include "game/mods/match_resume.h"
#include "game/baserunning/runner.h"
#include "game/match_setup/game_logic_types.h"
#include "game/mods/hot_streaks.h"
#include "game/mods/match_mods.h"
#include "game/mods/match_start.h"
#include "game/mods/wind.h"
#include "game/replay/replay_inputs.h"
#include "main/mods/doubles.h"
#include "main/mods/mod_settings.h"
#include "main/mods/new_parks.h"
#include "main/mods/practice_lab.h"
#include "main/mods/profiles.h"
#include "main/mods/rematch.h"
#include "main/mods/resume_game.h"
#include "main/mods/series.h"
#include "main/mods/season_store.h"
#include "main/mods/tournament.h"
#include "main/team_management/character_tables.h"
#include "string.h"

#define match unfinishedGame.match

// Everything that is saved as it is
typedef struct Part {
    void* live;
    void* saved;
    int size;
} Part;

#define PART(live, member) { &live, &match.member, sizeof(match.member) }

static const Part parts[] = {
    PART(g_Scores, scores),
    PART(storedInningInfo, innings),
    PART(StatsScreenScores, screenScores),
    PART(BatterStats_P1_P2, batting),
    PART(PitcherStats_P1_P2, pitching),
    PART(pitchingInfo_A_H, pitchingInfo),
    PART(playerAppearances, appearances),
    PART(plateAppearanceLog, atBats),
    PART(hitLog, hits),
    PART(atBatNotes, notes),
    PART(hotStreakHits, hotStreakHits),
    PART(doublesBattingTurns, battingTurns),
};

static BOOL isOn(void) {
    return g_d_GameSettings.exhibitionMatchInd && g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME &&
           !practiceLab_isOn();
}

// ---- Keeping ----

static void keepTeams(void) {
    int team;
    int i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        ResumeTeam* saved = &unfinishedGame.teams[team];

        saved->captain = Static_Stats_Tables.captainSelectedID[team];
        saved->logo = Static_Stats_Tables.teamName[team];
        saved->chemStars = Static_Stats_Tables.startingChemStars[team];
        saved->port = g_d_GameSettings.PlayerPorts[team];
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            const StatTable* picked = rematch_getStats(team, i);
            ResumePlayer* player = &saved->players[i];

            player->character = picked->CharID;
            player->battingStance = picked->BattingStance;
            player->fieldingArm = picked->FieldingArm;
            player->isStarred = Static_Stats_Tables.charIsStarred[team][i];
            resumeGame_readBars(picked, player->bars);
            resumeGame_readStats(picked, player->picked);
            resumeGame_readStats(&inMemRoster[team][i].stats, player->stats);
        }
        memcpy(saved->lineup, rematch_getLineup() + team * PLAYERS_PER_TEAM, sizeof(saved->lineup));
    }
}

static void keepDoubles(void) {
    int team;
    int i;

    unfinishedGame.isDoubles = doubles_isOn();
    memset(unfinishedGame.doublesTeams, DOUBLES_NOBODY, sizeof(unfinishedGame.doublesTeams));
    if (doubles_isOn()) {
        for (team = 0; team < DOUBLES_TEAMS; team++) {
            for (i = 0; i < doubles_getPlayerCount(team); i++) {
                unfinishedGame.doublesTeams[doubles_getPort(team, i)] = team;
            }
        }
    }
}

static void keepSetup(void) {
    int i;

    unfinishedGame.modCount = MODS_EVER_MADE;
    modSave_packChoices(unfinishedGame.choices, modSettings);
    unfinishedGame.stadium = newParks_getStadium();
    unfinishedGame.battingFirst = g_d_GameSettings.home_AwaySetting;
    unfinishedGame.playerCode = g_d_GameSettings.p2_CPU_match_code;
    unfinishedGame.isTournament = !tournament_isPlaying() ? 0 : tournament_isSeason() ? 2 : 1;
    unfinishedGame.seriesLength = series_getLength();
    unfinishedGame.seriesWins[0] = series_getWins(0);
    unfinishedGame.seriesWins[1] = series_getWins(1);
    if (unfinishedGame.isTournament == 2) {
        unfinishedGame.seriesWins[0] = seasonMatch.day;
        unfinishedGame.seriesWins[1] = seasonMatch.game;
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        unfinishedGame.pickedProfiles[i] = profiles_getPicked(i);
        unfinishedGame.ports[i] = Static_Stats_Tables.playerNumberByPort[i];
    }
    unfinishedGame.rules = inningSetting;
    keepDoubles();
    keepTeams();
}

static void keepPlay(void) {
    int side;
    int i;

    for (side = 0; side < TEAMS_PER_GAME; side++) {
        for (i = 0; i <= PLAYERS_PER_TEAM; i++) {
            match.lineups[side][i][0] = g_GameLogic.battingOrderAndPositionMapping[side][i][0];
            match.lineups[side][i][1] = g_GameLogic.battingOrderAndPositionMapping[side][i][1];
        }
        match.batters[side] = g_GameLogic.currentBatterPerTeam[side];
        match.stars[side] = g_GameLogic.TeamStars[side];
    }
    match.outs = g_BallsStrikesOuts.outs;
    match.balls = g_BallsStrikesOuts.balls;
    match.strikes = g_BallsStrikesOuts.strikes;
    match.placedRunner = placedRunner;
    match.windSeed = windSeed;
    for (i = 0; i < ARRAY_COUNT(match.runners); i++) {
        const InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_FROM_FIRST + i];

        match.runners[i].rosterID = runner->rosterID;
        match.runners[i].pitcher = runner->pitcherWhoLetRunnerOnBase;
        match.runners[i].isEarned = runner->runIsEarned;
    }
    for (i = 0; i < ARRAY_COUNT(parts); i++) {
        memcpy(parts[i].saved, parts[i].live, parts[i].size);
    }
}

void matchResume_keep(void) {
    if (!isOn() || g_Stats.replayInd != 0 || g_GameLogic.EventTriggers_EndOfGame != 0) {
        return;
    }
    memset(&unfinishedGame, 0, sizeof(unfinishedGame));
    unfinishedGame.size = sizeof(unfinishedGame);
    keepSetup();
    keepPlay();
    if (match.balls == 0 && match.strikes == 0) {
        resumeGame_write();
    }
}

void matchResume_end(void) {
    if (isOn()) {
        resumeGame_forget();
        resumeGame_write();
    }
}

// ---- Going on ----

void matchResume_setStats(void) {
    int team;
    int i;

    if (!resumeGame_isStarting()) {
        return;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            resumeGame_setStats(&inMemRoster[team][i].stats, unfinishedGame.teams[team].players[i].stats);
        }
    }
}

static void setParts(void) {
    int i;

    for (i = 0; i < ARRAY_COUNT(parts); i++) {
        memcpy(parts[i].live, parts[i].saved, parts[i].size);
    }
    placedRunner = match.placedRunner;
    windSeed = match.windSeed;
}

void matchResume_setInning(void) {
    int side;
    int i;

    if (!resumeGame_isStarting()) {
        return;
    }
    setParts();
    for (side = 0; side < TEAMS_PER_GAME; side++) {
        for (i = 0; i <= PLAYERS_PER_TEAM; i++) {
            g_GameLogic.battingOrderAndPositionMapping[side][i][0] = match.lineups[side][i][0];
            g_GameLogic.battingOrderAndPositionMapping[side][i][1] = match.lineups[side][i][1];
        }
        g_GameLogic.currentBatterPerTeam[side] = match.batters[side];
        g_GameLogic.TeamStars[side] = match.stars[side];
    }
    side = g_Scores.halfInning;
    g_GameLogic.battingTeamIsHome = side;
    g_GameLogic.fieldingTeamIsHome = side ^ 1;
    g_GameLogic.teamBatting = side ^ g_GameLogic.team0IsHome;
    g_GameLogic.teamFielding = g_GameLogic.teamBatting ^ 1;
}

void matchResume_setPlay(void) {
    int i;

    if (!resumeGame_isStarting()) {
        return;
    }
    resumeGame_noteStarted();
    setParts(); // setting up the inning counted a new one
    for (i = 0; i < ARRAY_COUNT(match.runners); i++) {
        const ResumeRunner* saved = &match.runners[i];
        InMemRunnerType* runner = &g_Runners[RUNNER_SLOT_FROM_FIRST + i];

        runner->rosterID = -1;
        if (saved->rosterID >= 0) {
            running_setRunnerRoster(RUNNER_SLOT_FROM_FIRST + i, saved->rosterID);
            runner->runIsEarned = saved->isEarned;
            runner->pitcherWhoLetRunnerOnBase = saved->pitcher;
        }
    }
    running_initRunner();
    g_BallsStrikesOuts.outs = g_BallsStrikesOuts.storedOuts = match.outs;
    g_BallsStrikesOuts.balls = match.balls;
    g_BallsStrikesOuts.strikes = match.strikes;
    matchStart_noteBatter();
}

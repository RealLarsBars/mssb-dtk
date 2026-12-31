#include "game/mods/stadium_organ.h"
#include "game/baserunning/runner.h"
#include "game/baserunning/runner_types.h"
#include "game/batting/batter_types.h"
#include "game/challenge/scout_state.h"
#include "game/match_setup/game_logic_types.h"
#include "main/team_management/character_tables.h"
#include "game/mods/match_mods.h"
#include "game/mods/match_start.h"
#include "game/pitching/pitcher_types.h"
#include "game/replay/replay_inputs.h"
#include "game/sound/m_sound.h"
#include "game/stats/at_bat_types.h"
#include "main/mods/mod_settings.h"
#include "main/mods/own_music.h"
#include "main/mods/practice_lab.h"
#include "main/sound/sound_setup.h"
#include "main/team_management/roster_data.h"

#define ORGAN_VOLUME 120
#define FADE_FRAMES 90 // when the ball is in play
#define START_DELAY 45    // after the batter is ready, so that the jingle for a new batter is over
#define LOADING_FRAMES 180 // the longest that a tune takes to start
#define REST_FRAMES (45 * 60) // from the end of any tune to the next one for a batter or a strikeout

typedef enum _ORGAN_PLAN {
    ORGAN_PLAN_NONE,  // the game's own music
    ORGAN_PLAN_QUIET, // no more tunes for this batter
    ORGAN_PLAN_TUNE,  // one before the next pitch
    ORGAN_PLAN_RALLY  // the same, with a runner on second or third base
} ORGAN_PLAN;

static const u8 rallyTunes[] = {
    OWN_TRACK_RALLY_CLIMB, OWN_TRACK_CAN_CAN,       OWN_TRACK_RALLY_CLAP,
    OWN_TRACK_FIRST_CALL,  OWN_TRACK_MOUNTAIN_KING, OWN_TRACK_WILLIAM_TELL,
};
static const u8 batterTunes[] = {
    OWN_TRACK_CAMPTOWN, OWN_TRACK_CUCARACHA,   OWN_TRACK_SAINTS,
    OWN_TRACK_TOREADOR, OWN_TRACK_ENTERTAINER, OWN_TRACK_YANKEE_DOODLE,
};
static const u8 homeRunTunes[] = { OWN_TRACK_WILLIAM_TELL, OWN_TRACK_CAN_CAN };
static const u8 strikeoutTunes[] = { OWN_TRACK_THREE_BLIND_MICE, OWN_TRACK_FUNERAL_MARCH, OWN_TRACK_WEASEL };

// They go around in this order, across games too.
static u8 nextRally;
static u8 nextBatterTune;
static u8 nextStrikeout;
static u8 nextHomeRun;
static u8 quietBatters;
static u8 strikeouts;

static E(u8, ORGAN_PLAN) plan;
static s8 plannedTeam = -1;
static s8 plannedBatter = -1;
static s8 plannedInning;
static s16 readyFrames;
static s16 playedFrames; // since the tune started, or -1 without one
static s16 restFrames;   // left until the organist plays for a batter or a strikeout again
static s16 fadeFrames;   // left, 0 when it isn't fading
static u8 hasStarted;    // the tune could be heard
static u8 isForPlay;     // it goes on while the ball is in play

static BOOL isUsed(void) {
    return MOD_ON(MOD_STADIUM_ORGAN) && ownMusic_isPacked() && audioFileDescriptors.enableMusic && mods_isMatch() &&
           !practiceLab_isOn() &&
           (g_d_GameSettings.exhibitionMatchInd || scoutState.scoutMissionID == SCOUT_MISSION_NONE);
}

static BOOL isPlaying(void) {
    return playedFrames >= 0;
}

static void play(int track) {
    queueStreamCommand(STREAM_COMMAND_SET_VOLUME_AND_START, OWN_STREAM(track), ORGAN_VOLUME);
    playedFrames = 0;
    fadeFrames = 0;
    hasStarted = FALSE;
    isForPlay = FALSE;
}

static int takeNext(const u8* tunes, int count, u8* next) {
    int tune = tunes[*next % count];

    *next = (*next + 1) % count;
    return tune;
}

static BOOL isRally(void) {
    return g_Runners[RUNNER_SLOT_FROM_SECOND].runnerStatus != RUNNER_STATUS_NONE || g_Runners[RUNNER_SLOT_FROM_THIRD].runnerStatus != RUNNER_STATUS_NONE;
}

static void planAtBat(void) {
    plannedTeam = g_GameLogic.teamBatting;
    plannedBatter = g_Batter.rosterID;
    plannedInning = g_Scores.Inning;
    readyFrames = 0;
    if (restFrames > 0) {
        plan = ORGAN_PLAN_NONE;
    } else if (isRally()) {
        plan = ORGAN_PLAN_RALLY;
    } else if (g_BallsStrikesOuts.storedOuts != 0 && storedInningInfo.consecutiveHits == 0 && !matchStart_isFirstBatterUp()) {
        // The game has no music for this one.
        plan = (quietBatters++ & 1) == 0 ? ORGAN_PLAN_TUNE : ORGAN_PLAN_QUIET;
    } else {
        plan = ORGAN_PLAN_NONE;
    }
}

static void updateTune(void) {
    if (!isPlaying()) {
        if (restFrames > 0) {
            restFrames--;
        }
        return;
    }
    restFrames = REST_FRAMES;
    playedFrames++;
    if (ownMusic_isPlaying()) {
        hasStarted = TRUE;
    } else if (hasStarted || playedFrames > LOADING_FRAMES) {
        playedFrames = -1; // it ended, or the game's music took its place
        return;
    }
    if (fadeFrames > 0 && ownMusic_isPlaying()) {
        int volume;

        fadeFrames--;
        volume = ORGAN_VOLUME * fadeFrames / FADE_FRAMES;
        jukeboxSetVolume(volume, volume);
        if (fadeFrames == 0) {
            queueStreamCommand(STREAM_COMMAND_STOP, 0, 0);
            playedFrames = -1;
        }
    }
}

void stadiumOrgan_update(void) {
    if (!isUsed()) {
        plan = ORGAN_PLAN_NONE;
        plannedBatter = -1;
        playedFrames = -1;
        restFrames = 0;
        return;
    }
    updateTune();
    if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT || g_Stats.replayInd != 0) {
        if (g_GameLogic.gameStatus == GAME_STATUS_LIVE_BALL && isPlaying() && !isForPlay && fadeFrames == 0) {
            fadeFrames = FADE_FRAMES;
        }
        return;
    }
    if (plannedTeam != g_GameLogic.teamBatting || plannedBatter != g_Batter.rosterID || plannedInning != g_Scores.Inning) {
        planAtBat();
    }
    if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_PRE_PITCH) {
        readyFrames++;
        if (readyFrames == START_DELAY && !isPlaying() && (plan == ORGAN_PLAN_TUNE || plan == ORGAN_PLAN_RALLY)) {
            if (plan == ORGAN_PLAN_RALLY) {
                play(takeNext(rallyTunes, ARRAY_COUNT(rallyTunes), &nextRally));
            } else {
                play(takeNext(batterTunes, ARRAY_COUNT(batterTunes), &nextBatterTune));
            }
            plan = ORGAN_PLAN_QUIET;
        }
    } else if (g_Pitcher.pitcherActionState == PITCHER_ACTION_STATE_WINDUP) {
        readyFrames = 0;
    }
}

BOOL stadiumOrgan_hasAtBat(void) {
    if (!isUsed()) {
        return FALSE;
    }
    if (g_GameLogic.gameStatus != GAME_STATUS_AT_BAT) {
        return isPlaying(); // a strikeout's tune goes on while the next batter comes up
    }
    return plan != ORGAN_PLAN_NONE || isPlaying();
}

BOOL stadiumOrgan_isPlaying(void) {
    return isUsed() && isPlaying();
}

BOOL stadiumOrgan_isNext(void) {
    return isUsed() && (isPlaying() || plan == ORGAN_PLAN_TUNE || plan == ORGAN_PLAN_RALLY);
}

BOOL stadiumOrgan_isQuietBetweenInnings(void) {
    return isUsed();
}

BOOL stadiumOrgan_takeJingle(int track) {
    if (!isUsed()) {
        return FALSE;
    }
    switch (track) {
    case MUSIC_TRACK_GAME_START:
        play(OWN_TRACK_YANKEE_DOODLE);
        return TRUE;
    case MUSIC_TRACK_GAME_END:
        play(OWN_TRACK_SAINTS);
        return TRUE;
    case MUSIC_TRACK_HOME_RUN:
        play(takeNext(homeRunTunes, ARRAY_COUNT(homeRunTunes), &nextHomeRun));
        isForPlay = TRUE;
        return TRUE;
    case MUSIC_TRACK_STAR_CHANCE_CUTSCENE:
        play(takeNext(rallyTunes, ARRAY_COUNT(rallyTunes), &nextRally));
        return TRUE;
    case MUSIC_TRACK_VS_SCREEN:
    case MUSIC_TRACK_BATTER_CELEBRATION:
        if (isPlaying() && fadeFrames == 0) {
            return TRUE; // the last one isn't over
        }
        play(takeNext(batterTunes, ARRAY_COUNT(batterTunes), &nextBatterTune));
        return TRUE;
    case MUSIC_TRACK_CUTSCENE: // in the middle of a play: whatever plays goes on
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL stadiumOrgan_mutes(int sound) {
    switch (sound) {
    case SFX_NEXT_BATTER: // it would run into the next batter's tune
        return isUsed();
    case SFX_RUN_SCORED:
    case SFX_CROWD_CHEER_EXTRA:
        return stadiumOrgan_isPlaying();
    default:
        return FALSE;
    }
}

BOOL stadiumOrgan_endAtBat(void) {
    plannedBatter = -1;
    if (!isUsed() || g_GameLogic.EventTriggers_EndOfGame != 0 || g_Pitcher.strikeOutOrWalk != AT_BAT_END_STRIKEOUT ||
        restFrames > 0 || (strikeouts++ & 1) != 0) {
        return stadiumOrgan_isPlaying(); // no jingle over the tune
    }
    play(takeNext(strikeoutTunes, ARRAY_COUNT(strikeoutTunes), &nextStrikeout));
    return TRUE;
}

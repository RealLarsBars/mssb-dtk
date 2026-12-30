#ifndef __MODS_RESUME_GAME_H_
#define __MODS_RESUME_GAME_H_

#include "game/mods/match_resume.h"
#include "main/frontend/game_settings_types.h"
#include "main/mods/mod_save.h"
#include "main/system/controller.h"

// The Exhibition game that was going on last, until it is over. It goes to the memory card at every new batter, so that the
// players can go on with it after a crash, a reset or quitting (menus/mods_menu/resume_menu.h).

#define RESUME_STATS 12     // the ones that the mods and superstars change
#define RESUME_STAT_BARS 4

typedef struct ResumePlayer {
    u8 character; // CHAR_ID
    u8 battingStance;
    u8 fieldingArm;
    u8 isStarred;
    u8 bars[RESUME_STAT_BARS];
    u8 picked[RESUME_STATS]; // when the team was picked. A rematch starts from these
    u8 stats[RESUME_STATS];  // in the match
} ResumePlayer;

typedef struct ResumeTeam {
    s8 captain; // CHAR_ID
    u8 logo;
    u8 chemStars;
    s8 port;
    ResumePlayer players[PLAYERS_PER_TEAM];
    LineUpInfo lineup[PLAYERS_PER_TEAM];
} ResumeTeam;

typedef struct UnfinishedGame {
    u32 magic;
    u16 crc;  // of what follows
    u16 size; // 0: there is none
    u8 modCount;
    u8 choices[SAVED_MODS];
    u8 stadium; // or a new park
    u8 battingFirst;
    u8 playerCode; // P2_CPU_CODE
    u8 isDoubles;
    u8 isTournament; // 2: of a season
    u8 seriesLength;
    u8 seriesWins[TEAMS_PER_GAME]; // or the day and the number of a season's game, which has no series
    s8 doublesTeams[PAD_MAX_CONTROLLERS];
    s8 pickedProfiles[PAD_MAX_CONTROLLERS];
    s8 ports[PAD_MAX_CONTROLLERS]; // playerNumberByPort
    InningSettings rules;
    ResumeTeam teams[TEAMS_PER_GAME];
    ResumeMatch match;
} UnfinishedGame;

extern UnfinishedGame unfinishedGame;

BOOL resumeGame_isThere(void);

// Writes it to the card in the background. After resumeGame_forget, that takes it off the card.
void resumeGame_write(void);
void resumeGame_forget(void);
void resumeGame_update(void); // every frame

// The stats of a player in the order of ResumePlayer.stats and bars.
void resumeGame_readStats(const StatTable* stats, u8* values);
void resumeGame_setStats(StatTable* stats, const u8* values);
void resumeGame_readBars(const StatTable* stats, u8* bars);
void resumeGame_setBars(StatTable* stats, const u8* bars);

// From resumeGame_start on, the next match goes on with it, with the settings that it had. resumeGame_stop brings the
// players' own settings back, in the main menu.
void resumeGame_start(void);
BOOL resumeGame_isStarting(void); // until the match has it
void resumeGame_noteStarted(void);
void resumeGame_stop(void);
const u8* resumeGame_getOwnSettings(void);

// Call it before changing modSettings for one match, as a season does. resumeGame_stop brings them back here too.
void resumeGame_keepOwnSettings(void);

// `padding` is the one of the SaveImage.
void resumeGame_store(u8* padding);
void resumeGame_load(u8* padding);

#endif // !__MODS_RESUME_GAME_H_

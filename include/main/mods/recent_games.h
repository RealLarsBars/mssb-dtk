#ifndef __MODS_RECENT_GAMES_H_
#define __MODS_RECENT_GAMES_H_

#include "main/mods/season_store.h"

// The last finished games between people that weren't games of a season, with their stats. They are in the save file, so that
// a season can take in a game that was played outside of it, also from another memory card (menus/mods_menu/season_import.h).
// Like the season, they stay in the audio memory.

#define RECENT_GAMES 4

typedef struct RecentGame {
    u32 id; // 0: there is none
    char names[TEAMS_PER_GAME][SAVED_TEAM_NAME_LENGTH + 1];
    u8 runs[TEAMS_PER_GAME];
    u8 innings;
    u8 hasCards; // the stats are for cards instead of characters
    u8 spare[30];
    SeasonStats stats[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
} RecentGame;

typedef struct RecentGames {
    u32 magic;
    u16 crc; // of the games
    u8 spare[26];
    RecentGame games[RECENT_GAMES]; // the last one first
} RecentGames;

// The buffers have to be on a multiple of 32.
void recentGames_add(const RecentGame* game);
void recentGames_take(RecentGame* game, int which);

// `padding` is the one of the SaveImage.
BOOL recentGames_isWhole(const u8* padding); // FALSE: there are none in it
const RecentGame* recentGames_get(const u8* padding, int which);
void recentGames_store(u8* padding);
void recentGames_load(u8* padding);

#endif // !__MODS_RECENT_GAMES_H_

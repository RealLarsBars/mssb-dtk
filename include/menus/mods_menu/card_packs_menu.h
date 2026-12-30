#ifndef __MENUS_MODS_MENU_CARD_PACKS_MENU_H_
#define __MENUS_MODS_MENU_CARD_PACKS_MENU_H_

#include "main/mods/card_box.h"
#include "main/mods/saved_teams.h"

// The screens of a game with card packs: the teams take turns opening packs, each builds a team from its cards
// (card_team_menu.h), and the match starts. Play Ball opens them when the players chose Card Packs.
void cardPacksScreen(void);

// TRUE once after the players started the match, for the main menu to go on to it.
BOOL cardPacksScreen_takeResult(void);

// After a game of a series, the players go back to their cards to change their lineup. The main menu opens the screen then,
// and after a game of Ultimate Team that earned packs.
void cardPacksScreen_return(void);
BOOL cardPacksScreen_isReturning(void);

// The page of Ultimate Team, for one profile at a time. Call this just before the screen opens.
void cardPacksScreen_openHome(void);
BOOL cardPacks_isHome(void);           // it is open
BOOL cardPacks_canChangeProfile(void); // now
void cardPacks_changeProfile(int profile);

// For a tournament, 1 or 2 players only open their packs and build their teams. Call this just before the screen opens; it
// goes on to MENU_SCREEN_TOURNAMENT, also when they leave early.
void cardPacksScreen_openForTournament(int players);
BOOL cardPacksScreen_hasTournamentTeams(void); // TRUE once if they finished

// For the chosen game of a season with cards (menus/mods_menu/season.h). Each person can open their packs and look at their cards
// before. It goes on to the match, or back to MENU_SCREEN_SEASON.
void cardPacksScreen_openForSeason(void);
void cardPacksScreen_openSeasonPacks(int seasonTeam); // only that team's packs, then back
void cardPacksScreen_openSeasonTrades(int seasonTeam); // only the page for trades
void cardPacksScreen_openSeasonKeepsakes(int seasonTeam); // only the page of season_keepsake.h

// Teams of cards, in batting order. `kinds` has three bits with the CARD_KIND for each FIELDING_POSITION.
void cardPacks_getTeam(int player, SavedTeam* team, u32* kinds);
void cardPacks_makeCpuTeam(int number, SavedTeam* team, u32* kinds); // the best nine of three packs, as "CPU 3"
void cardPacks_addBonuses(int matchTeam, const SavedTeam* team, u32 kinds); // after matchTeams_use

#endif // !__MENUS_MODS_MENU_CARD_PACKS_MENU_H_

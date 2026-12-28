#ifndef __MENUS_MODS_MENU_CARD_PACKS_MENU_H_
#define __MENUS_MODS_MENU_CARD_PACKS_MENU_H_

#include "main/mods/card_box.h"
#include "main/mods/saved_teams.h"

// The screens of a game with card packs: the teams take turns opening packs, each builds a team from its cards
// (card_team_menu.h), and the match starts. Play Ball opens them when the players chose Card Packs.
void cardPacksScreen(void);

// TRUE once after the players started the match, for the main menu to go on to it.
BOOL cardPacksScreen_takeResult(void);

// After a game of a series, the players go back to their cards to change their lineup. The main menu opens the screen then.
void cardPacksScreen_return(void);
BOOL cardPacksScreen_isReturning(void);

// For a tournament, 1 or 2 players only open their packs and build their teams. Call this just before the screen opens; it
// goes on to MENU_SCREEN_TOURNAMENT, also when they leave early.
void cardPacksScreen_openForTournament(int players);
BOOL cardPacksScreen_hasTournamentTeams(void); // TRUE once if they finished

// Teams of cards, in batting order. Bit i of foils is the player at FIELDING_POSITION i.
void cardPacks_getTeam(int player, SavedTeam* team, u16* foils);
void cardPacks_makeCpuTeam(int number, SavedTeam* team, u16* foils); // the best nine of three packs, as "CPU 3"
void cardPacks_addFoils(int matchTeam, u16 foils);                   // after matchTeams_use

#endif // !__MENUS_MODS_MENU_CARD_PACKS_MENU_H_

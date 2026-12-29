#ifndef __MENUS_MODS_MENU_TOURNAMENT_MENU_H_
#define __MENUS_MODS_MENU_TOURNAMENT_MENU_H_

#include "main/mods/tournament.h"

// The screens of a tournament (main/mods/tournament.h): picking its teams, and its bracket. Its button opens them from the
// main menu, and the match goes back to them.
void tournamentScreen(void);

// TRUE once after the players started a game, for the main menu to go on to the match.
BOOL tournamentScreen_takeResult(void);

// Makes the main menu open the bracket right away.
void tournamentScreen_return(void);

// TRUE once after that.
BOOL tournamentScreen_isReturning(void);

// Gets a match between two teams ready, with the rules of the Mods menu. A person can only be on the first one, or on both.
// `park` is a STADIUM_ID, a new park or STADIUM_RANDOM. The home team is random.
void tournamentScreen_prepareMatch(const TournamentTeam* first, const TournamentTeam* second, BOOL hasCards, int park);

#endif // !__MENUS_MODS_MENU_TOURNAMENT_MENU_H_

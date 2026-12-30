#ifndef __MENUS_MODS_MENU_SIDE_SELECT_H_
#define __MENUS_MODS_MENU_SIDE_SELECT_H_

#include "mssbTypes.h"

// The Play Ball page between the main menu and captain select or the tournament. Every controller picks or makes its
// profile, and picks its team if there is more than one. The players also pick the length of the series, and whether the
// teams come from card packs (card_packs_menu.h).
void sideSelectScreen(void);

// TRUE once after the players are done there, for the main menu to go on.
BOOL sideSelect_takeResult(void);

// The same if they go on with an unfinished game instead (resume_menu.h), which is all set up then.
BOOL sideSelect_takeResume(void);

// The teams come from card packs (card_packs_menu.h).
BOOL sideSelect_hasCardPacks(void);
BOOL sideSelect_isUltimateTeam(void); // with the cards that each profile keeps
void sideSelect_openForUltimateTeam(void); // before the page opens from Ultimate Team, where B goes back to
BOOL sideSelect_isCardDraft(void); // the players take turns picking from all cards

// Whether the page would open with an unfinished game of what the players chose on the main menu.
BOOL sideSelect_hasUnfinishedGame(void);

BOOL sideSelect_canChangeProfile(void); // now

#endif // !__MENUS_MODS_MENU_SIDE_SELECT_H_

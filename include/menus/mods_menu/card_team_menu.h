#ifndef __MENUS_MODS_MENU_CARD_TEAM_MENU_H_
#define __MENUS_MODS_MENU_CARD_TEAM_MENU_H_

#include "main/mods/card_box.h"

// Two pages: the nine cards of a team on the field with the others on the bench, then its batting order (menus/mods_menu/card_packs_menu.h).

void cardTeamMenu_open(int team, BOOL hasClub); // whether it can pick from all cards that it keeps (card_club.h)

// TRUE when the team is done.
BOOL cardTeamMenu_update(u16 pressed, u16 repeated);
void cardTeamMenu_draw(int frame, const char* note);
void cardTeamMenu_loadPictures(const CardTeam* team); // of all its cards
BOOL cardTeamMenu_takesBack(void); // B only goes back a step on this page

// Picks the strongest nine for a team, everyone at their best position, and their batting order.
void cardTeamMenu_pickBest(CardTeam* team);

// The same with the best 15 of all cards that the team keeps (card_club.h)
void cardTeamMenu_pickBestOfClub(CardTeam* team);

// The position where a card that isn't on the team would help it most
int cardTeamMenu_findPlace(const CardTeam* team, const Card* card);

// The FIELDING_POSITION of a card, or NO_CARD on the bench
int cardTeamMenu_getPosition(const CardTeam* team, int card);

// Whether a card's player bats with the other hand than usual
BOOL cardTeamMenu_hasOtherHand(const CardTeam* team, int card);

// How many cards of a team have good chemistry with a character, and the mark for such a card
int cardTeamMenu_countFriends(int team, int character);
void cardTeamMenu_drawFriendMark(f32 x, f32 y);

// A window with a team's batting order, for two next to each other
#define CARD_TEAM_WIDTH 300.0f
void cardTeamMenu_drawTeam(int team, f32 x);

#endif // !__MENUS_MODS_MENU_CARD_TEAM_MENU_H_

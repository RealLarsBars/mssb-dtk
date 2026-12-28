#ifndef __MENUS_MODS_MENU_CARD_PACKS_MENU_H_
#define __MENUS_MODS_MENU_CARD_PACKS_MENU_H_

#include "main/mods/card_box.h"
#include "main/mods/profiles.h"

// The screens of a game with card packs: the teams take turns opening packs, each builds a team from its cards
// (card_team_menu.h), and the match starts. Play Ball opens them when the players chose Card Packs.
void cardPacksScreen(void);

// TRUE once after the players started the match, for the main menu to go on to it.
BOOL cardPacksScreen_takeResult(void);

#define NO_CARD (-1)

typedef struct CardTeam {
    char name[PROFILE_NAME_LENGTH + 1];
    u8 isHuman;
    u8 count; // of its cards
    Card cards[TEAM_CARDS];
    s8 nine[PLAYERS_PER_TEAM]; // the card that plays each FIELDING_POSITION, or NO_CARD
} CardTeam;

extern CardTeam cardTeams[TEAMS_PER_GAME];

// Where card_pictures.h has a card of a team
#define CARD_PLACE(team, card) ((team) * TEAM_CARDS + (card))

#endif // !__MENUS_MODS_MENU_CARD_PACKS_MENU_H_

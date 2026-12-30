#ifndef __MENUS_MODS_MENU_CARD_CLUB_H_
#define __MENUS_MODS_MENU_CARD_CLUB_H_

#include "main/mods/card_box.h"

// The cards that a team of the match keeps after it: those of its profile in Ultimate Team, or those of its team in the
// season, which have nothing to do with each other. The pages for them (card_club_menu.h, card_binder_menu.h and
// card_team_menu.h) are the same. `team` is its number in cardTeams.

void cardClub_setSeason(BOOL isSeason); // or else Ultimate Team
BOOL cardClub_isSeason(void);

// The first team is this one of the season instead of the chosen game's, to open its packs without a game. TOURNAMENT_NOBODY: as
// in the game.
void cardClub_setSeasonTeam(int seasonTeam);
int cardClub_getSeasonTeam(int team); // the number in season.teams

BOOL cardClub_exists(int team); // FALSE for a guest in Ultimate Team
void cardClub_start(int team);  // before anything else

int cardClub_getCopies(int team, int number, CARD_KIND kind);
int cardClub_countForTeam(int team); // all cards, with copies
int cardClub_getPacks(int team);     // that wait to be opened

// `dust` is what each card turned into, or 0 for one that is kept.
void cardClub_openPack(int team, Card* cards, u16* dust);

// The team as it was left, without the pictures. FALSE: there is none yet.
BOOL cardClub_loadTeam(int team);
void cardClub_keepTeam(int team);

// All cards of a team of the season, by its number in season.teams. A swap puts each card in the place of the other, also in
// the team's lineup, and doesn't save the season.
int cardClub_countSeasonCards(int seasonTeam);
void cardClub_readSeasonCard(int seasonTeam, int index, Card* card);
void cardClub_swapSeasonCards(int team0, const Card* card0, int team1, const Card* card1);

// Opens all packs of a CPU team of the season and picks its best team.
void cardClub_prepareCpuTeam(int team);

#endif // !__MENUS_MODS_MENU_CARD_CLUB_H_

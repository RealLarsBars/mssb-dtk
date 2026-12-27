#ifndef __MENUS_MODS_MENU_CAREER_CARD_H_
#define __MENUS_MODS_MENU_CAREER_CARD_H_

#include "main/ui/ui_records.h"

// The strip under a character's stat card in character select, with their batting average and ERA in the games of the
// team's profile.

// The scene is the one of the team panels. The strips follow its stat cards.
void careerCard_open(MenuScene* scene);
void careerCard_close(void);

// The character on a team's stat card.
void careerCard_setCharacter(int team, int character);

#endif // !__MENUS_MODS_MENU_CAREER_CARD_H_

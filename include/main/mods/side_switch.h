#ifndef __MODS_SIDE_SWITCH_H_
#define __MODS_SIDE_SWITCH_H_

#include "main/mods/menu_frame.h"
#include "main/system/controller.h"

// The Switch Sides page, where the players of a game that is going on change teams. It opens from the pause menu
// (game/mods/match_sides.h) and from the Unfinished Game page (menus/mods_menu/resume_menu.h). A team that nobody is on is
// the CPU's, so a second player can also come in or leave.

typedef enum _SIDE_SWITCH_RESULT { SIDE_SWITCH_NONE, SIDE_SWITCH_DONE, SIDE_SWITCH_BACK } SIDE_SWITCH_RESULT;

typedef struct SideSwitchPage {
    s8 leftTeam;     // the one that bats first
    s8 battingTeam;
    s8 captains[2];  // CHAR_ID by team
    const char* done; // what A does
} SideSwitchPage;

// teams[port]: the team of each controller, 0, 1 or DOUBLES_NOBODY.
void sideSwitch_open(const SideSwitchPage* page, const s8* teams);
SIDE_SWITCH_RESULT sideSwitch_update(void); // every frame
void sideSwitch_draw(void);                 // after screenDraw_begin
BOOL sideSwitch_hasChanged(void);           // since it was opened
void sideSwitch_getChoice(s8* teams);

// Who plays for which team in the match settings. sideSwitch_use changes them for the match and what follows it. Each
// player's control options go along. At least one controller has to be on a team.
void sideSwitch_getCurrent(s8* teams);
void sideSwitch_use(const s8* teams);

// The screens before a match want team 0 to have a player. If only team 1 has any, they go over to team 0.
void sideSwitch_fillFirstTeam(void);

#endif // !__MODS_SIDE_SWITCH_H_

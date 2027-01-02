#ifndef __MODS_DOUBLES_H_
#define __MODS_DOUBLES_H_

#include "main/system/controller.h"

// Doubles: up to four controllers on two teams. The menus and the match still see an ordinary game for two, where port 0
// is the left team and port 1 the right one: what each of those ports does is put together from its players' controllers.

#define DOUBLES_TEAMS 2
#define DOUBLES_NOBODY -1  // for a controller that isn't on a team
#define DOUBLES_EVERYONE -1 // instead of a player: the whole team shares the controls

// teams[port]: the team of each controller, 0, 1 or DOUBLES_NOBODY. The screens before a match
// want team 0 to have a player.
void doubles_start(const s8* teams);
void doubles_stop(void);
BOOL doubles_isOn(void);

int doubles_getPlayerCount(int team);

// The controller of a team's player, with the players in the order of their controllers.
// The buttons that any controller presses in this frame, also one that plays for no team.
u16 doubles_getEverybodysPresses(void);
int doubles_getPort(int team, int player);

// Hands a team's controls to one of its players. The others can still press START.
void doubles_setActivePlayer(int team, int player);

// Fills g_PadInput from the real controllers. readControllers does this each frame. After a change of the active player,
// calling it again makes the change count in the same frame.
void doubles_updatePads(void);

// The controllers that a rumble of g_PadInput[port] should reach, as bits.
u32 doubles_getRumblePorts(int port);

#endif // !__MODS_DOUBLES_H_

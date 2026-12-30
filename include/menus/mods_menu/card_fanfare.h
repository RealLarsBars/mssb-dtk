#ifndef __MENUS_MODS_MENU_CARD_FANFARE_H_
#define __MENUS_MODS_MENU_CARD_FANFARE_H_

#include "main/mods/card_draw.h"

// What the better cards do when they come out of a pack.

void cardFanfare_drawShine(f32 x, f32 y, int frame, u32 color, f32 strength); // rays of light. `color` has no alpha
void cardFanfare_drawPop(f32 x, f32 y, int since, int sparks, u32 color); // for a usual card, behind it

// ---- The climb ----

// For the very rare kinds. The light climbs from kind to kind, each with a harder blow than the one before, so nobody knows
// where it stops. For a Legend the lights go out first, and for the greatest Legends the whole screen breaks.

int cardFanfare_getClimbFrames(const Card* card);
int cardFanfare_updateClimb(const Card* card, int timer); // plays the sounds. Returns for how many frames to rumble
void cardFanfare_drawClimb(const Card* card, int place, const CardPose* pose, int timer, int frame);

// ---- While it turns around, and after that ----

int cardFanfare_getTurnFrames(CARD_KIND kind);
void cardFanfare_poseTurn(CARD_KIND kind, int timer, CardPose* pose);

// `since` counts from when the card faces the players, and is negative while it turns.
int cardFanfare_updateShow(const Card* card, int since); // the same as cardFanfare_updateClimb
void cardFanfare_drawBehind(const Card* card, const CardPose* pose, int since, int frame, f32 strength);
void cardFanfare_drawInFront(const Card* card, const CardPose* pose, int since, int frame, f32 strength);
void cardFanfare_drawName(CARD_KIND kind, f32 y, int since);

#endif // !__MENUS_MODS_MENU_CARD_FANFARE_H_

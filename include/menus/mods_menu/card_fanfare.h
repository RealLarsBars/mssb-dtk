#ifndef __MENUS_MODS_MENU_CARD_FANFARE_H_
#define __MENUS_MODS_MENU_CARD_FANFARE_H_

#include "main/mods/card_draw.h"

// What the better cards do when they come out of a pack.

// ---- The climb ----

// For the very rare kinds. The light climbs from kind to kind, each with a harder blow than the one before, so nobody knows
// where it stops. For a Legend the lights go out first.

int cardFanfare_getClimbFrames(CARD_KIND kind);
int cardFanfare_updateClimb(const Card* card, int timer); // plays the sounds. Returns for how many frames to rumble
void cardFanfare_drawClimb(const Card* card, int place, const CardPose* pose, int timer, int frame);

// ---- The walkout ----

// The best players walk out of the tunnel of a stadium, all black against the light. They give themselves away bit by bit:
// their position, their style and their rating.
BOOL cardFanfare_hasWalkout(const Card* card);
int cardFanfare_getWalkoutFrames(void);
int cardFanfare_updateWalkout(const Card* card, int timer); // the same as cardFanfare_updateClimb
void cardFanfare_drawWalkout(const Card* card, int place, int timer, int frame);

// ---- While it turns around, and after that ----

int cardFanfare_getTurnFrames(CARD_KIND kind);
void cardFanfare_poseTurn(CARD_KIND kind, int timer, CardPose* pose);

// `since` counts from when the card faces the players, and is negative while it turns.
void cardFanfare_drawBehind(CARD_KIND kind, const CardPose* pose, int since, int frame, f32 strength);
void cardFanfare_drawInFront(CARD_KIND kind, const CardPose* pose, int since, int frame, f32 strength);
void cardFanfare_drawName(CARD_KIND kind, f32 y, int since);

#endif // !__MENUS_MODS_MENU_CARD_FANFARE_H_

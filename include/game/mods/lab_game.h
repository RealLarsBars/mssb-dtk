#ifndef __GAME_MODS_LAB_GAME_H_
#define __GAME_MODS_LAB_GAME_H_

#include "mssbTypes.h"

// What the practice lab changes in a match (main/mods/practice_lab.h). Everything here does nothing in other matches.

// Hands the batter, the pitcher and the fielders to their players. Called every frame, before the match reads the
// controls.
void lab_takeControls(void);

// Between two plays. If the scene comes back: everyone leaves the bases, then the scene's own runners and batter are
// up, and at last its count.
void lab_restartScene(void); // on the next lab_clearScene
void lab_clearScene(void);
void lab_setScene(void);
void lab_setCount(void);

// The computer's pitch
void lab_pickMoundSpot(void);
void lab_pickPitch(void);

// The computer's swing
void lab_planSwing(void);
void lab_timeSwing(void);
BOOL lab_isHitSet(void); // the computer hits every pitch
void lab_aimHit(void);

// Frames that the last swing met the ball too early, or too late if it's negative
int lab_getSwingTiming(void);

#endif // !__GAME_MODS_LAB_GAME_H_

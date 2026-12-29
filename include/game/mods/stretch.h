#ifndef __GAME_MODS_STRETCH_H_
#define __GAME_MODS_STRETCH_H_

#include "mssbTypes.h"

// The 7th inning stretch (MOD_STRETCH): between the halves of the 7th inning, the team that just had the field lines up and
// sings Take Me Out to the Ball Game, with the words on the screen. It comes before the game's own change of sides, which
// starts over afterwards.

// Call it when an inning transition starts. Starts the stretch if it's time for one.
void stretch_start(void);
BOOL stretch_isOn(void);

// These take the place of the game's own step while the stretch is on.
void stretch_update(void);        // of the inning change
BOOL stretch_animate(void);       // of the characters' animations. FALSE without a stretch
BOOL stretch_poseFielders(void);  // the same for where the fielders are
void stretch_updateCamera(void);  // after the camera script has set its view

#endif // !__GAME_MODS_STRETCH_H_

#ifndef __GAME_MODS_ACHIEVEMENT_GAME_H_
#define __GAME_MODS_ACHIEVEMENT_GAME_H_

#include "mssbTypes.h"

// Finds the achievements of the match that just ended.

void achievementGame_reset(void);

// For a team that this profile played. The match has to be in the profile's totals already.
void achievementGame_add(int profile, int team);

// Draws the new ones of this match, one after the other, over the post-game screens. They come in a while after they were
// found, so that they don't hide who won.
void achievementGame_show(void);

#endif // !__GAME_MODS_ACHIEVEMENT_GAME_H_

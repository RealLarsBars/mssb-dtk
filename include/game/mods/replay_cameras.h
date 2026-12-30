#ifndef __GAME_MODS_REPLAY_CAMERAS_H_
#define __GAME_MODS_REPLAY_CAMERAS_H_

#include "mssbTypes.h"

// The camera work of the replays. The whole play is known when a replay starts, so it is cut like a TV
// broadcast: a list of shots, each with the frame of the play it starts on. The camera scene
// CAM_SCENE_REPLAY_DIRECTED runs meanwhile and does no more than wait.

// Plans the shots and starts the scene. FALSE if this replay isn't of a match, which keeps its own scenes.
// Does nothing if the replay is already running.
BOOL replayCameras_start(void);

// The same for a play that has just been started over: other shots than the first time.
void replayCameras_startSecondAngle(void);

// Sets the view for a frame, after the camera script has set its own.
void replayCameras_update(void);

// Whether the camera makes the play stand still.
BOOL replayCameras_isFrozen(void);

#endif // !__GAME_MODS_REPLAY_CAMERAS_H_

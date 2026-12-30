#ifndef __GAME_MODS_GHOST_FURNITURE_H_
#define __GAME_MODS_GHOST_FURNITURE_H_

#include "C3/actor.h"
#include "Dolphin/vec.h"
#include "mssbTypes.h"

// Draws the furniture of Luigi's Mansion see-through, after the players and the ball, so that they show behind it.

// Finds the models. names: one for each piece.
void ghostFurniture_load(const char* const* names, int count);

// Part of a piece, such as a door.
void ghostFurniture_addPart(int piece, const char* name);

// Drawn last, as it is.
void ghostFurniture_setEyes(const char* name);

// Every frame. place: y up. opacity: from 0 to 1, and 0 doesn't draw it.
void ghostFurniture_show(int piece, const Vec* place, f32 opacity);

// Whether a model is one of these, which the stadium must not draw with the rest.
BOOL ghostFurniture_has(const ActorBone* bone);

// Every frame that the stadium is drawn.
void ghostFurniture_queue(void);

// When another park is loaded.
void ghostFurniture_clear(void);

#endif // !__GAME_MODS_GHOST_FURNITURE_H_

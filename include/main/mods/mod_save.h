#ifndef __MODS_MOD_SAVE_H_
#define __MODS_MOD_SAVE_H_

#include "main/mcard/save.h"

// The Mods menu's setup and presets are kept in a part of the game's save file that the game doesn't use.

// Reads the save file from the memory card without showing anything, then calls whenDone. The game only saves from then
// on if that can't lose a save it couldn't read. It stands in for the title screen's memory card check.
void modSave_startLoad(void (*whenDone)(void));

// Puts the setup and the presets in the save file, just before it is written.
void modSave_store(SaveImage* save);

// Whether the setup or a preset is different from what is on the card.
BOOL modSave_isNeeded(void);

// Settings in the order of modsByAge, which stays the same in later versions. SAVED_MODS is the size of `choices`, and
// `count` the MODS_EVER_MADE of the version that packed them.
#define SAVED_MODS 96 // room for more
void modSave_packChoices(u8* choices, const u8* settings);
void modSave_unpackChoices(const u8* choices, int count, u8* settings);

// Whether the game can save at all.
BOOL modSave_isPossible(void);

#endif // !__MODS_MOD_SAVE_H_

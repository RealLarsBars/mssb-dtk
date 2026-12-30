#ifndef __MODS_MOD_SAVE_H_
#define __MODS_MOD_SAVE_H_

#include "main/mcard/save.h"

// The Mods menu's setup and presets are kept in the main part of the save file, and the profiles are objects of their own
// (save_store.h).

// Reads the save file from the memory card without showing anything, then calls whenDone. The game only saves from then
// on if that can't lose a save it couldn't read. It stands in for the title screen's memory card check.
void modSave_startLoad(void (*whenDone)(void));

// Puts the setup and the presets in the save file, just before it is written.
void modSave_store(SaveImage* save);

// The objects of the save file in slot A, for the write.
int modSave_giveObject(int object, u8** bytes, int size);
void modSave_noteSaved(void); // all of it is on the card

// The next save puts this one in the file too. `bytes` has to stay until then. `size` 0 takes it out.
void modSave_addObject(int object, const u8* bytes, int size);

// Whether the save file is still the one of an old version. The next save moves it.
BOOL modSave_isMoveNeeded(void);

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

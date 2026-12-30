#ifndef __MODS_OLD_SAVE_H_
#define __MODS_OLD_SAVE_H_

#include "main/mcard/save.h"

// Up to version 1.1.0 the save file was the game's own, with 5 profiles. The first start with a later version moves it to
// the new file (save_store.h) and only then deletes it.

#define OLD_SAVE_FILE "MarioBaseball"
#define OLD_SAVE_BYTES 0x10000

// The profiles with their cards, out of the padding of the old SaveImage. The rest of it has the places it still has.
void oldSave_load(u8* padding);

// From when the old file was read until it is deleted. `serial` is the number of its memory card.
void oldSave_noteRead(u64 serial);
void oldSave_noteMoved(void);
BOOL oldSave_isWaiting(void);
BOOL oldSave_isOn(u64 serial);

// The files of the old versions, or NULL after the last one
const char* oldSave_getFile(int index);

#endif // !__MODS_OLD_SAVE_H_

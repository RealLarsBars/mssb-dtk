#ifndef __MODS_CARD_SECTOR_H_
#define __MODS_CARD_SECTOR_H_

#include "Dolphin/card.h"

// Writes one block of the save file in the background, without messages. The game itself can only write the whole file,
// which needs a lot of memory and a menu. Nothing else in the file is touched, so if the console loses
// its power during a write, only that block is lost. A write that can't be done, such as without a save file, is left out.

#define CARD_SECTOR_BYTES 0x2000

// `bytes` is a whole block, aligned to 32 bytes, and `offset` its place in the file.
void cardSector_write(const u8* bytes, s32 offset);

// Whether a write is on its way. Its block mustn't change then, and the game's own card tasks wait.
BOOL cardSector_isWriting(void);

void cardSector_update(void); // every frame

#endif // !__MODS_CARD_SECTOR_H_

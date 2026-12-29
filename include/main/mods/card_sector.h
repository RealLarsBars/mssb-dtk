#ifndef __MODS_CARD_SECTOR_H_
#define __MODS_CARD_SECTOR_H_

#include "Dolphin/card.h"

// Writes one block of the save file in the background, without messages. The game itself can only write the whole file,
// which needs a lot of memory and a menu. Nothing else in the file is touched, so if the console loses
// its power during a write, only that block is lost. A write that can't be done, such as without a save file, is left out.

#define CARD_SECTOR_BYTES 0x2000

// The save file has its icon and banner in front of g_SaveImage.
#define CARD_SECTOR_FILE_HEADER 0x3000

// `offset` is the block's place in g_SaveImage. It has to be a whole block of the file.
void cardSector_write(u32 offset);

// Whether a write is on its way. Its block mustn't change then, and the game's own card tasks wait.
BOOL cardSector_isWriting(void);

// The same, or while extra_save.h uses the card
BOOL cardSector_isBusy(void);

void cardSector_update(void); // every frame

#endif // !__MODS_CARD_SECTOR_H_

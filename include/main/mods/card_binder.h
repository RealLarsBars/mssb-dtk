#ifndef __MODS_CARD_BINDER_H_
#define __MODS_CARD_BINDER_H_

#include "main/mods/card_box.h"

// The cards that each profile has ever pulled, and its record in games with card packs. In the save file.

void cardBinder_add(int profile, const Card* card);
BOOL cardBinder_has(int profile, int number);
BOOL cardBinder_hasFoil(int profile, int number);
int cardBinder_count(int profile, BOOL isFoil);

void cardBinder_endGame(int profile, BOOL isWon);
int cardBinder_getWins(int profile);
int cardBinder_getLosses(int profile);

void cardBinder_erase(int profile);

// `padding` is the one of the SaveImage. A change is saved along with the profiles.
void cardBinder_store(u8* padding);
void cardBinder_load(u8* padding);

#endif // !__MODS_CARD_BINDER_H_

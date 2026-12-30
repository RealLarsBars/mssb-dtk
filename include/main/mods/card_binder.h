#ifndef __MODS_CARD_BINDER_H_
#define __MODS_CARD_BINDER_H_

#include "main/mods/card_box.h"

// The cards that each profile has ever pulled, and its record in games with card packs. It is saved with the profile.

void cardBinder_add(int profile, const Card* card);
BOOL cardBinder_has(int profile, int number, CARD_KIND kind);

int cardBinder_getWins(int profile);
int cardBinder_getLosses(int profile);

void cardBinder_erase(int profile);
void cardBinder_setRecord(int profile, int wins, int losses); // when it is loaded

#endif // !__MODS_CARD_BINDER_H_

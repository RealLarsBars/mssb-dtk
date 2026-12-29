#ifndef __MENUS_MODS_MENU_CARD_MERGE_MENU_H_
#define __MENUS_MODS_MENU_CARD_MERGE_MENU_H_

#include "main/team_management/roster_data.h"

// The page of the Profiles screen that merges the profiles on the memory card in Slot B with the ones here
// (profile_merge.h).

typedef enum CARD_MERGE_RESULT {
    CARD_MERGE_OPEN,
    CARD_MERGE_SAVE, // save the file in Slot A now, then call cardMerge_noteSaved
    CARD_MERGE_CLOSED,
} CARD_MERGE_RESULT;

void cardMerge_open(void);
CARD_MERGE_RESULT cardMerge_update(const controllerInputStruct* input);
void cardMerge_noteSaved(BOOL isSaved);
void cardMerge_draw(void);

#endif // !__MENUS_MODS_MENU_CARD_MERGE_MENU_H_

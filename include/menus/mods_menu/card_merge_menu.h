#ifndef __MENUS_MODS_MENU_CARD_MERGE_MENU_H_
#define __MENUS_MODS_MENU_CARD_MERGE_MENU_H_

#include "main/team_management/roster_data.h"

// The memory card in Slot B, on the Profiles screen: a row that tells what's on it, and the Share Games page, which
// gives the profiles of both cards the games of both (profile_merge.h).

typedef enum CARD_MERGE_RESULT {
    CARD_MERGE_OPEN,
    CARD_MERGE_SAVE, // save the file in Slot A now, then call cardMerge_noteSaved
    CARD_MERGE_CLOSED,
} CARD_MERGE_RESULT;

// The row. The card is read while the player does other things.
void cardMerge_start(void);
u8* cardMerge_getRoom(void); // MOD_SAVE_ROOM_BYTES that are free until cardMerge_start
void cardMerge_watch(void);      // once a frame while the page isn't open
void cardMerge_noteChange(void); // when a profile here was named or erased
BOOL cardMerge_finish(void);     // instead of cardMerge_watch before anything else uses the cards. TRUE: they are free
void cardMerge_drawStatus(f32 leftX, f32 rightX, f32 y, BOOL isSelected);
void cardMerge_drawStatusHelp(void);

// For a page that only wants to see what the card has (season_import.h)
const u8* cardMerge_getTheirPadding(void); // NULL: it isn't read
const char* cardMerge_getProblemTitle(void); // why it can't be, or NULL

// The row of the season, which can move to the other card (season_move.h), and its page. FALSE: it can't move now.
void cardMerge_drawSeason(f32 leftX, f32 rightX, f32 y, BOOL isSelected);
void cardMerge_drawSeasonHelp(void);
BOOL cardMerge_openSeason(void);

// The page. FALSE: there is nothing to share, and the help of the row says why.
BOOL cardMerge_open(void);

// Without the page: shares if there are new games and nobody has to choose who is who. FALSE: it doesn't. Keep calling
// cardMerge_update until it is over.
BOOL cardMerge_openAlone(void);
BOOL cardMerge_isReading(void);
BOOL cardMerge_isOver(void);
BOOL cardMerge_isDone(void); // and it went well
CARD_MERGE_RESULT cardMerge_update(const controllerInputStruct* input);
void cardMerge_noteSaved(BOOL isSaved);
void cardMerge_draw(void);

#endif // !__MENUS_MODS_MENU_CARD_MERGE_MENU_H_

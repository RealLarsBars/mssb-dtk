#ifndef __MODS_CARD_PROBLEM_H_
#define __MODS_CARD_PROBLEM_H_

#include "mssbTypes.h"

// Tells on the main menu why the save file couldn't be read when the game started, and lets the player do something
// about it. Without a memory card it is only a line of text, as playing without one is fine.

void cardProblem_start(void);

// Without a card or after "Play Without Saving", the player can still change it: these are TRUE when it is time to ask
// again, and cardProblem_update has to run.
BOOL cardProblem_startAgain(void); // once after each match
BOOL cardProblem_watch(void);      // every frame: a card was put in
BOOL cardProblem_update(void); // every frame. TRUE until it is over

// A line for the main menu to show, or NULL
const char* cardProblem_takeResult(void);

#endif // !__MODS_CARD_PROBLEM_H_

#ifndef __MAIN_MODS_ROLLBACK_LOG_H_
#define __MAIN_MODS_ROLLBACK_LOG_H_

#include "main/mods/rollback_state.h"

#if ROLLBACK_TEST

// Writes the results as text to a file of its own on the memory card in slot A, above those of earlier sessions. The game
// stands still meanwhile. FALSE if the card is in use now; any other problem is in rollbackLog_getState.
BOOL rollbackLog_write(void);

const char* rollbackLog_getState(void); // for the screen

#endif

#endif // !__MAIN_MODS_ROLLBACK_LOG_H_

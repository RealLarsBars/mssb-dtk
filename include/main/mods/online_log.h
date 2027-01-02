#ifndef __MAIN_MODS_ONLINE_LOG_H_
#define __MAIN_MODS_ONLINE_LOG_H_

#include "main/mods/online.h"

#if ONLINE_TEST

// How online play goes, as text in a file of its own on the memory card in slot A, above those of earlier sessions.

void onlineLog_note(const char* event); // a fixed text. Also in interrupts
void onlineLog_update(void);            // each frame. Writes now and then, and the game stands still meanwhile

#endif

#endif // !__MAIN_MODS_ONLINE_LOG_H_

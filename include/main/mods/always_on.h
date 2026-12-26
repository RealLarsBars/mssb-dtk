#ifndef __MODS_ALWAYS_ON_H_
#define __MODS_ALWAYS_ON_H_

// Mods that are always on, so they have no entry in the Mods menu.

// Stands in for the title screen's memory card check when the game boots straight to the main menu.
void mods_skipCardCheck(void);

// Unlocks every character, star character, stadium, minigame and Challenge difficulty.
// Call it again whenever save data has been loaded over the unlock flags.
void mods_unlockEverything(void);

#endif // !__MODS_ALWAYS_ON_H_

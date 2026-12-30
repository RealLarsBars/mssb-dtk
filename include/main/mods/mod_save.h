#ifndef __MODS_MOD_SAVE_H_
#define __MODS_MOD_SAVE_H_

#include "main/mcard/save.h"

// The Mods menu's setup and presets are kept in the main part of the save file, and the profiles are objects of their own
// (save_store.h).

// Reads the save file from the memory card without showing anything, then calls whenDone. The game only saves from then
// on if that can't lose a save it couldn't read. It stands in for the title screen's memory card check.
void modSave_startLoad(void (*whenDone)(void));

// Why there is nothing to save to in this session. Nobody sees a message while the game starts, so the main menu tells
// (menus/mods_menu/card_problem.h).
typedef enum SAVE_PROBLEM {
    SAVE_PROBLEM_NONE,
    SAVE_PROBLEM_NO_CARD,
    SAVE_PROBLEM_WRONG_CARD,  // no memory card, or one that the game can't use
    SAVE_PROBLEM_UNFORMATTED, // or its list of files is damaged
    SAVE_PROBLEM_UNREADABLE,
    SAVE_PROBLEM_DAMAGED, // the save file
} SAVE_PROBLEM;

SAVE_PROBLEM modSave_getProblem(void);
int modSave_countDamaged(void); // profiles, with the season, that couldn't be read. They stay on the card as they are
BOOL modSave_isNews(void);      // TRUE once after each load

// Reads the card again. `room` has MOD_SAVE_ROOM_BYTES, aligned to 32.
#define MOD_SAVE_ROOM_BYTES 0x10000
void modSave_retryLoad(u8* room, void (*whenDone)(void));

// Saves from now on, even if that replaces the save file that couldn't be read.
void modSave_startNew(void);

// Whose file a save in slot A would go to, once the card has been looked at (cardSerials and saveStore_getLastRead).
typedef enum SAVE_OWNER {
    SAVE_OWNER_OURS,
    SAVE_OWNER_OTHER,   // a good save, but not the one of this session
    SAVE_OWNER_DAMAGED, // on a card that isn't the one of this session
    SAVE_OWNER_NONE,    // there is no file on it, and there was one on the card of this session
    SAVE_OWNER_FULL,    // there is no file on it, and no room for one. modSave_findOwner doesn't tell
} SAVE_OWNER;

SAVE_OWNER modSave_findOwner(BOOL hasFile);
void modSave_allowCard(void); // the one that is in slot A
BOOL modSave_isCardAllowed(void);
void modSave_declineCard(void);
BOOL modSave_isCardDeclined(void);
void modSave_beQuiet(void); // the next save doesn't ask again about a card that was declined
BOOL modSave_takeQuiet(void);
BOOL modSave_isOwnCard(u64 serial);

// Puts the setup and the presets in the save file, just before it is written.
void modSave_store(SaveImage* save);

// The objects of the save file in slot A, for the write.
int modSave_giveObject(int object, u8** bytes, int size);
void modSave_noteSaved(void); // all of it is on the card

// The next save puts this one in the file too. `bytes` has to stay until then. `size` 0 takes it out.
void modSave_addObject(int object, const u8* bytes, int size);

// Whether the save file is still the one of an old version. The next save moves it.
BOOL modSave_isMoveNeeded(void);

// Whether the setup or a preset is different from what is on the card.
BOOL modSave_isNeeded(void);

// Settings in the order of modsByAge, which stays the same in later versions. SAVED_MODS is the size of `choices`, and
// `count` the MODS_EVER_MADE of the version that packed them.
#define SAVED_MODS 96 // room for more
void modSave_packChoices(u8* choices, const u8* settings);
void modSave_unpackChoices(const u8* choices, int count, u8* settings);

// Whether the game can save at all.
BOOL modSave_isPossible(void);

#endif // !__MODS_MOD_SAVE_H_

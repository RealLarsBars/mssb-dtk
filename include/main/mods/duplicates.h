#ifndef __MODS_DUPLICATES_H_
#define __MODS_DUPLICATES_H_

#include "mssbTypes.h"

// Whether a character can be picked more than once. Challenge mode keeps its own rules.
BOOL mods_areDuplicatesAllowed(void);

// With duplicates, makes every character free to pick. Called before the captain and character select screens read the
// controllers, as each pick takes its character.
void mods_freeCharacters(void);

// With duplicates, takes a team's characters again, so that a random team only repeats what the player picked twice.
void mods_takeTeam(u8 team);

// Whether the roster slot holds the team's captain, who can't be removed. A copy of the captain can be.
BOOL mods_isCaptainSlot(u8 team, s32 slot);

#endif // !__MODS_DUPLICATES_H_

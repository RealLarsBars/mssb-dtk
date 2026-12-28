#ifndef __MODS_DUPLICATES_H_
#define __MODS_DUPLICATES_H_

#include "mssbTypes.h"

// Whether a character can be picked more than once. In a game with card packs it always can. Challenge mode keeps its own
// rules.
BOOL mods_areDuplicatesAllowed(void);

// With duplicates, makes every character free to pick. Called before the captain and character select screens read the
// controllers, as each pick takes its character.
void mods_freeCharacters(void);

// With duplicates, takes a team's characters again, so that a random team only repeats what the player picked twice.
void mods_takeTeam(u8 team);

// Whether the roster slot holds the team's captain. A copy of the captain is a player like any other.
BOOL mods_isCaptainSlot(u8 team, s32 slot);

// Whether a team can play without its captain, who then only gives it a name, a logo and the starting stars.
BOOL mods_isCaptainOptional(void);

// Whether the roster slot holds a captain who has to stay.
BOOL mods_isLockedSlot(u8 team, s32 slot);

// Who does the captain's part in the match (leading the team off the field, for one) when the captain isn't on the
// team. Not another captain where possible: the team's captain pays less for a captain star skill.
s32 mods_findStandIn(s32 team);

#endif // !__MODS_DUPLICATES_H_

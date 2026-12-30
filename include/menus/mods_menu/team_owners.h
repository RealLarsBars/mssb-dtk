#ifndef __MENUS_MODS_MENU_TEAM_OWNERS_H_
#define __MENUS_MODS_MENU_TEAM_OWNERS_H_

#include "main/mods/tournament.h"

// Who plays the teams of a tournament or a season: a profile, a guest or the CPU.

typedef struct TeamOwner {
    u8 player;  // TOURNAMENT_PLAYER
    u8 profile; // plus 1, or 0 for a guest and for the CPU
} TeamOwner;

// The players who are here first, then everybody with a profile, then the CPU
void teamOwners_init(TeamOwner* owners, int count);

// Goes on to the next (1) or the last (-1) choice that no other team has.
void teamOwners_change(TeamOwner* owners, int count, int team, int direction);

int teamOwners_countPeople(const TeamOwner* owners, int count);
const char* teamOwners_getName(const TeamOwner* owners, int team);

// Gives the controllers the profiles of a match's teams, the first one of which is a person's.
void teamOwners_pickProfiles(const TeamOwner* first, const TeamOwner* second);

#endif // !__MENUS_MODS_MENU_TEAM_OWNERS_H_

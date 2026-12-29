#ifndef __MENUS_MODS_MENU_REMATCH_TEAMS_H_
#define __MENUS_MODS_MENU_REMATCH_TEAMS_H_

#include "main/mods/saved_teams.h"
#include "mssbTypes.h"

// If the last match ended with a rematch, gets its teams ready and returns TRUE.
BOOL rematch_prepareTeams(void);

// Gives both of captainSelectedID a team, with the same steps as RANDOM on the character select screen.
void matchTeams_draft(void);

void matchTeams_draftAnyone(void); // with random captains

// Makes two teams the teams of the next match.
void matchTeams_use(const SavedTeam* first, const SavedTeam* second);

#endif // !__MENUS_MODS_MENU_REMATCH_TEAMS_H_

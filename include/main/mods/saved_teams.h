#ifndef __MODS_SAVED_TEAMS_H_
#define __MODS_SAVED_TEAMS_H_

#include "main/mods/mod_settings.h"

// Teams that the players keep: who is on them, where they play, how they bat and in what order. They are saved on Select
// Batting Order and picked on Select Team Captain (menus/mods_menu/saved_teams_menu.h), and live in the save file.

#define SAVED_TEAM_COUNT 8
#define SAVED_TEAM_NONE (-1)
#define SAVED_TEAM_NAME_LENGTH MODS_PRESET_NAME_LENGTH

#define SAVED_PLAYER_CARD 4

typedef struct SavedPlayer {
    u8 character; // CHAR_ID
    u8 position;  // FIELDING_POSITION
    u8 hands;     // BattingStance + FieldingArm * 2 + SAVED_PLAYER_CARD * which of the character's cards it is, for card packs
    u8 isSuperstar;
} SavedPlayer;

typedef struct SavedTeam {
    char name[SAVED_TEAM_NAME_LENGTH + 1]; // empty: nothing is saved here
    u8 captain;                            // their place in players, or SAVED_TEAM_WITHOUT plus the CHAR_ID
    u8 spare[2];
    SavedPlayer players[PLAYERS_PER_TEAM]; // in batting order
} SavedTeam;

#define SAVED_TEAM_WITHOUT PLAYERS_PER_TEAM // from here on the captain doesn't play
#define SAVED_TEAM_CAPTAIN(team) \
    ((team)->captain < SAVED_TEAM_WITHOUT ? (team)->players[(team)->captain].character : (team)->captain - SAVED_TEAM_WITHOUT)

extern SavedTeam savedTeams[SAVED_TEAM_COUNT];
extern BOOL savedTeams_isMenuOpen; // Select Batting Order waits for it

BOOL savedTeams_isSaved(int index);
int savedTeams_getCaptain(int index);

// Keeps a team as it is on Select Batting Order.
void savedTeams_keep(int index, int team, const char* name);
void savedTeams_rename(int index, const char* name);
void savedTeams_erase(int index);
void savedTeams_copyFromLineup(SavedTeam* saved, int team, const char* name);

// The saved team that a team started from, or SAVED_TEAM_NONE. Picking a captain by hand is SAVED_TEAM_NONE too.
void savedTeams_pick(int team, int index);
int savedTeams_getPicked(int team);
void savedTeams_pickOther(int team, const SavedTeam* saved); // one that isn't in savedTeams

// Character select fills the roster of a team that was picked, as soon as the player would get control. A character that the
// other team has is left out.
void savedTeams_startRoster(int team);
BOOL savedTeams_isRosterWaiting(int team);
void savedTeams_fillRoster(int team);

// What the rules of now change about a team: its captain has to play and replaces the ninth batter, or it has the same
// character twice, which needs duplicates.
BOOL savedTeams_isCaptainAdded(const SavedTeam* saved);
BOOL savedTeams_hasRepeats(const SavedTeam* saved);

// Puts a picked team in its batting order, with its batting and throwing hands and its superstars. Players who joined it
// since get the places that are left. FALSE if most of the team changed, or it wasn't picked.
BOOL savedTeams_arrange(int team);

// `padding` is the one of the SaveImage.
BOOL savedTeams_isSaveNeeded(void);
void savedTeams_store(u8* padding);
void savedTeams_load(u8* padding);
const SavedTeam* savedTeams_findIn(u8* padding); // the teams in another save file, or NULL
BOOL savedTeams_isIn(const SavedTeam* team);      // whether savedTeams has the same one
int savedTeams_getFree(void);                     // or SAVED_TEAM_NONE
void savedTeams_add(const SavedTeam* team);       // if there is a free place

#endif // !__MODS_SAVED_TEAMS_H_

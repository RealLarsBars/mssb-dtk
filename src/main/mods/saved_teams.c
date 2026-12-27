#include "main/mods/saved_teams.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mcard/mcard.h"
#include "main/mods/duplicates.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "main/team_management/team_state.h"
#include "string.h"

// The part of SaveImage.padding after the career stats
#define TEAMS_MAGIC 'TEAM'
#define TEAMS_OFFSET 0x2000

#define FEWEST_PLAYERS_LEFT 5 // of a saved team, to still use its batting order

typedef struct TeamsBlock {
    u32 magic;
    u16 crc; // of the teams
    u16 count;
    SavedTeam teams[SAVED_TEAM_COUNT];
} TeamsBlock;

SavedTeam savedTeams[SAVED_TEAM_COUNT];
BOOL savedTeams_isMenuOpen;
static BOOL hasNewTeam;
static s8 pickedTeams[TEAMS_PER_GAME] = { SAVED_TEAM_NONE, SAVED_TEAM_NONE };
static u8 isWaiting[TEAMS_PER_GAME];

BOOL savedTeams_isSaved(int index) {
    return savedTeams[index].name[0] != '\0';
}

int savedTeams_getCaptain(int index) {
    return savedTeams[index].players[savedTeams[index].captain].character;
}

void savedTeams_keep(int index, int team, const char* name) {
    SavedTeam* saved = &savedTeams[index];
    int i;

    memset(saved, 0, sizeof(*saved));
    strcpy(saved->name, name);
    for (i = PLAYERS_PER_TEAM - 1; i >= 0; i--) {
        const StatTable* stats = &inMemRoster[team][i].stats;

        saved->players[i].character = stats->CharID;
        saved->players[i].position = lineUpInfoStruct[team][i].fieldingPosition;
        saved->players[i].hands = stats->BattingStance + stats->FieldingArm * 2;
        saved->players[i].isSuperstar = Static_Stats_Tables.charIsStarred[team][i] != 0;
        if (stats->CharID == Static_Stats_Tables.captainSelectedID[team]) {
            saved->captain = i;
        }
    }
    pickedTeams[team] = index;
    hasNewTeam = TRUE;
}

// ---- Picking a team ----

void savedTeams_pick(int team, int index) {
    pickedTeams[team] = index;
}

int savedTeams_getPicked(int team) {
    return pickedTeams[team];
}

void savedTeams_startRoster(int team) {
    isWaiting[team] = pickedTeams[team] != SAVED_TEAM_NONE;
}

BOOL savedTeams_isRosterWaiting(int team) {
    return isWaiting[team];
}

void savedTeams_fillRoster(int team) {
    const SavedTeam* saved = &savedTeams[pickedTeams[team]];
    int captain = Static_Stats_Tables.captainSelectedID[team];
    int slot = 1;
    int i;

    isWaiting[team] = FALSE;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const SavedPlayer* player = &saved->players[i];
        int id = player->character;

        // The captain is in the first slot already.
        if (i == saved->captain) {
            cursorPositions.roster.positionSwapMapping[team][0] = player->position;
            continue;
        }
        cursorPositions.roster.positionSwapMapping[team][slot] = player->position;
        if (mods_areDuplicatesAllowed() || !Static_Stats_Tables.charOnCharacterGridSelected[id]) {
            cursorPositions.roster.rosterCharID[team][slot] = id;
            cursorPositions.roster.chemWCaptain[team][slot] =
                Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW]
                    .chemistryByCharacter[captain];
            Static_Stats_Tables.charOnCharacterGridSelected[id] = TRUE;
        }
        slot++;
    }
}

static void makeSuperstar(int team, int slot) {
    int cursor = g_TeamManagement.teamManagement_cursorPos[team];

    if (Static_Stats_Tables.charIsStarred[team][slot]) {
        return;
    }
    g_TeamManagement.teamManagement_cursorPos[team] = slot + 1;
    transferStatsToInMemRoster(team);
    g_TeamManagement.teamManagement_cursorPos[team] = cursor;
}

BOOL savedTeams_arrange(int team) {
    static CharacterStats players[PLAYERS_PER_TEAM];
    u8 positions[PLAYERS_PER_TEAM];
    s8 order[PLAYERS_PER_TEAM]; // who bats at each place
    u8 isPlaced[PLAYERS_PER_TEAM];
    BOOL isFromSaved[PLAYERS_PER_TEAM];
    const SavedTeam* saved;
    int found = 0;
    int next = 0;
    int place;
    int i;

    if (pickedTeams[team] == SAVED_TEAM_NONE) {
        return FALSE;
    }
    saved = &savedTeams[pickedTeams[team]];
    memset(isPlaced, FALSE, sizeof(isPlaced));
    for (place = 0; place < PLAYERS_PER_TEAM; place++) {
        isFromSaved[place] = FALSE;
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            if (!isPlaced[i] && inMemRoster[team][i].stats.CharID == saved->players[place].character) {
                order[place] = i;
                isPlaced[i] = isFromSaved[place] = TRUE;
                found++;
                break;
            }
        }
    }
    if (found < FEWEST_PLAYERS_LEFT) {
        return FALSE;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        players[i] = inMemRoster[team][i];
        positions[i] = lineUpInfoStruct[team][i].fieldingPosition;
    }
    for (place = 0; place < PLAYERS_PER_TEAM; place++) {
        StatTable* stats = &inMemRoster[team][place].stats;

        if (!isFromSaved[place]) {
            while (isPlaced[next]) {
                next++;
            }
            order[place] = next++;
        }
        inMemRoster[team][place] = players[order[place]];
        lineUpInfoStruct[team][place].fieldingPosition = positions[order[place]];
        if (isFromSaved[place]) {
            stats->BattingStance = saved->players[place].hands % 2;
            stats->FieldingArm = saved->players[place].hands / 2;
        }
    }
    buildHighChemTeammates(team);
    for (place = 0; place < PLAYERS_PER_TEAM; place++) {
        if (isFromSaved[place] && saved->players[place].isSuperstar) {
            makeSuperstar(team, place);
        }
    }
    return TRUE;
}

// ---- The part of the save file ----

static u16 getCrc(TeamsBlock* block) {
    return mcardCrc16((u8*)block->teams, sizeof(block->teams));
}

BOOL savedTeams_isSaveNeeded(void) {
    return hasNewTeam;
}

void savedTeams_store(SaveImage* save) {
    TeamsBlock* block = (TeamsBlock*)&save->padding[TEAMS_OFFSET];

    block->magic = TEAMS_MAGIC;
    block->count = SAVED_TEAM_COUNT;
    memcpy(block->teams, savedTeams, sizeof(savedTeams));
    block->crc = getCrc(block);
    hasNewTeam = FALSE;
}

void savedTeams_load(const SaveImage* save) {
    TeamsBlock* block = (TeamsBlock*)&save->padding[TEAMS_OFFSET];

    if (block->magic == TEAMS_MAGIC && block->crc == getCrc(block)) {
        memcpy(savedTeams, block->teams, sizeof(savedTeams));
    }
}

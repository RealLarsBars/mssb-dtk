#include "main/mods/saved_teams.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mcard/mcard.h"
#include "main/mods/duplicates.h"
#include "main/mods/save_layout.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "main/team_management/team_state.h"
#include "string.h"

#define TEAMS_MAGIC 'TEAM'

#define FEWEST_PLAYERS_LEFT 5 // of a saved team, to still use its batting order

typedef struct TeamsBlock {
    u32 magic;
    u16 crc; // of the teams
    u16 count;
    SavedTeam teams[SAVED_TEAM_COUNT];
} TeamsBlock;

SAVE_CHECK_ROOM(TeamsBlock, SAVE_TEAMS_ROOM);

SavedTeam savedTeams[SAVED_TEAM_COUNT];
BOOL savedTeams_isMenuOpen;
static BOOL hasNewTeam;
static const SavedTeam* pickedTeams[TEAMS_PER_GAME];
static u8 isWaiting[TEAMS_PER_GAME];

BOOL savedTeams_isSaved(int index) {
    return savedTeams[index].name[0] != '\0';
}

int savedTeams_getCaptain(int index) {
    return SAVED_TEAM_CAPTAIN(&savedTeams[index]);
}

void savedTeams_copyFromLineup(SavedTeam* saved, int team, const char* name) {
    int i;

    memset(saved, 0, sizeof(*saved));
    saved->captain = SAVED_TEAM_WITHOUT + Static_Stats_Tables.captainSelectedID[team];
    for (i = 0; i < SAVED_TEAM_NAME_LENGTH && name[i] != '\0'; i++) {
        saved->name[i] = name[i];
    }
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
}

void savedTeams_keep(int index, int team, const char* name) {
    savedTeams_copyFromLineup(&savedTeams[index], team, name);
    pickedTeams[team] = &savedTeams[index];
    hasNewTeam = TRUE;
}

void savedTeams_rename(int index, const char* name) {
    int i;

    for (i = 0; i <= SAVED_TEAM_NAME_LENGTH; i++) {
        savedTeams[index].name[i] = *name != '\0' ? *name++ : '\0';
    }
    hasNewTeam = TRUE;
}

void savedTeams_erase(int index) {
    int team;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        if (pickedTeams[team] == &savedTeams[index]) {
            pickedTeams[team] = NULL;
        }
    }
    memset(&savedTeams[index], 0, sizeof(savedTeams[index]));
    hasNewTeam = TRUE;
}

// ---- Picking a team ----

void savedTeams_pick(int team, int index) {
    pickedTeams[team] = index == SAVED_TEAM_NONE ? NULL : &savedTeams[index];
}

void savedTeams_pickOther(int team, const SavedTeam* saved) {
    pickedTeams[team] = saved;
}

int savedTeams_getPicked(int team) {
    int i;

    for (i = 0; i < SAVED_TEAM_COUNT; i++) {
        if (pickedTeams[team] == &savedTeams[i]) {
            return i;
        }
    }
    return SAVED_TEAM_NONE;
}

void savedTeams_startRoster(int team) {
    isWaiting[team] = pickedTeams[team] != NULL;
}

BOOL savedTeams_isRosterWaiting(int team) {
    return isWaiting[team];
}

BOOL savedTeams_isCaptainAdded(const SavedTeam* saved) {
    return saved->captain >= SAVED_TEAM_WITHOUT && !mods_isCaptainOptional();
}

BOOL savedTeams_hasRepeats(const SavedTeam* saved) {
    int i;
    int j;

    for (i = 1; i < PLAYERS_PER_TEAM; i++) {
        for (j = 0; j < i; j++) {
            if (saved->players[i].character == saved->players[j].character) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

void savedTeams_fillRoster(int team) {
    const SavedTeam* saved = pickedTeams[team];
    int captain = Static_Stats_Tables.captainSelectedID[team];
    BOOL isOwn = savedTeams_getPicked(team) != SAVED_TEAM_NONE; // the others can always go without their captain
    int replaced = isOwn && savedTeams_isCaptainAdded(saved) ? PLAYERS_PER_TEAM - 1 : saved->captain;
    int slot = 1;
    int i;

    isWaiting[team] = FALSE;
    if (replaced >= SAVED_TEAM_WITHOUT) {
        slot = 0;
        if (cursorPositions.roster.rosterCharID[team][0] == captain) {
            Static_Stats_Tables.charOnCharacterGridSelected[captain] = FALSE;
            cursorPositions.roster.rosterCharID[team][0] = CHAR_ID_NONE;
        }
    } else if (mods_areDuplicatesAllowed() || !Static_Stats_Tables.charOnCharacterGridSelected[captain]) {
        cursorPositions.roster.rosterCharID[team][0] = captain; // isn't there yet if captains are optional
        Static_Stats_Tables.charOnCharacterGridSelected[captain] = TRUE;
    }
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const SavedPlayer* player = &saved->players[i];
        int id = player->character;

        // The captain is in the first slot already.
        if (i == replaced) {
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

    if (pickedTeams[team] == NULL) {
        return FALSE;
    }
    saved = pickedTeams[team];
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
            stats->FieldingArm = saved->players[place].hands / 2 % 2;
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

void savedTeams_store(u8* padding) {
    TeamsBlock* block = (TeamsBlock*)&padding[SAVE_TEAMS_OFFSET];

    block->magic = TEAMS_MAGIC;
    block->count = SAVED_TEAM_COUNT;
    memcpy(block->teams, savedTeams, sizeof(savedTeams));
    block->crc = getCrc(block);
    hasNewTeam = FALSE;
}

void savedTeams_load(u8* padding) {
    TeamsBlock* block = (TeamsBlock*)&padding[SAVE_TEAMS_OFFSET];

    if (block->magic == TEAMS_MAGIC && block->crc == getCrc(block)) {
        memcpy(savedTeams, block->teams, sizeof(savedTeams));
    }
}

const SavedTeam* savedTeams_findIn(u8* padding) {
    TeamsBlock* block = (TeamsBlock*)&padding[SAVE_TEAMS_OFFSET];

    return block->magic == TEAMS_MAGIC && block->crc == getCrc(block) ? block->teams : NULL;
}

BOOL savedTeams_isIn(const SavedTeam* team) {
    int i;

    for (i = 0; i < SAVED_TEAM_COUNT; i++) {
        if (memcmp(&savedTeams[i], team, sizeof(SavedTeam)) == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

int savedTeams_getFree(void) {
    int i;

    for (i = 0; i < SAVED_TEAM_COUNT; i++) {
        if (!savedTeams_isSaved(i)) {
            return i;
        }
    }
    return SAVED_TEAM_NONE;
}

void savedTeams_add(const SavedTeam* team) {
    int free = savedTeams_getFree();

    if (free != SAVED_TEAM_NONE) {
        savedTeams[free] = *team;
        hasNewTeam = TRUE;
    }
}

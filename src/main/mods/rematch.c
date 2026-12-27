#include "main/mods/rematch.h"
#include "main/frontend/mb_subfunc.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "string.h"

static REMATCH requested;
static int nextStadium;
static CharacterStats pickedRosters[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
static u8 pickedLineups[sizeof(lineUpInfoStruct)];

void rematch_request(REMATCH kind) {
    requested = kind;
}

void rematch_setStadium(int stadium) {
    nextStadium = stadium;
}

int rematch_getStadium(void) {
    return nextStadium;
}

BOOL rematch_isRequested(void) {
    return requested != REMATCH_NONE && requested != REMATCH_BRACKET;
}

REMATCH rematch_take(void) {
    REMATCH kind = requested;

    requested = REMATCH_NONE;
    return kind;
}

void rematch_rememberTeams(void) {
    memcpy(pickedRosters, inMemRoster, sizeof(pickedRosters));
    memcpy(pickedLineups, lineUpInfoStruct, sizeof(pickedLineups));
}

const StatTable* rematch_getStats(int team, int slot) {
    return &pickedRosters[team][slot].stats;
}

const LineUpInfo* rematch_getLineup(void) {
    return (const LineUpInfo*)pickedLineups;
}

void rematch_restoreTeams(void) {
    memcpy(inMemRoster, pickedRosters, sizeof(pickedRosters));
    memcpy(lineUpInfoStruct, pickedLineups, sizeof(pickedLineups));
    buildHighChemTeammates(0);
    buildHighChemTeammates(1);
    setCaptainLocInRoster();
}

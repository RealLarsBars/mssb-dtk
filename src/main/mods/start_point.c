#include "main/mods/start_point.h"
#include "main/frontend/mb_subfunc.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/team_management.h"
#include "string.h"

static const StartPoint normalStart = { 1, FALSE, { 0, 0 }, { 1, 1 }, { 0, 0, 0 }, 0, 0, 0 };

StartPoint startPoint = { 1, FALSE, { 0, 0 }, { 1, 1 }, { 0, 0, 0 }, 0, 0, 0 };
u8 startPoint_fieldingTeam;

void startPoint_reset(void) {
    startPoint = normalStart;
}

BOOL startPoint_isSet(void) {
    return memcmp(&startPoint, &normalStart, sizeof(startPoint)) != 0;
}

// `except` is a base, or -1.
static BOOL isOnBase(int place, int except) {
    int i;

    for (i = 0; i < START_POINT_BASES; i++) {
        if (i != except && startPoint.runners[i] == place) {
            return TRUE;
        }
    }
    return FALSE;
}

// Nobody comes first, then who batted last, and so on back to who bats next.
void startPoint_changeRunner(int base, int direction, int battingTeam) {
    int batter = startPoint.batters[battingTeam];
    int place = startPoint.runners[base];
    int turnsAgo = place == START_POINT_NOBODY ? 0 : (batter - place + PLAYERS_PER_TEAM) % PLAYERS_PER_TEAM;

    do {
        turnsAgo = (turnsAgo + PLAYERS_PER_TEAM + direction) % PLAYERS_PER_TEAM;
        place = turnsAgo == 0 ? START_POINT_NOBODY : (batter - turnsAgo - 1 + PLAYERS_PER_TEAM) % PLAYERS_PER_TEAM + 1;
    } while (place != START_POINT_NOBODY && isOnBase(place, base));
    startPoint.runners[base] = place;
}

void startPoint_checkRunners(int battingTeam) {
    int i;

    for (i = 0; i < START_POINT_BASES; i++) {
        if (startPoint.runners[i] == startPoint.batters[battingTeam]) {
            startPoint.runners[i] = START_POINT_NOBODY;
        }
    }
}

void startPoint_changeBatter(int team, int direction, int battingTeam) {
    startPoint.batters[team] = (startPoint.batters[team] - 1 + PLAYERS_PER_TEAM + direction) % PLAYERS_PER_TEAM + 1;
    startPoint_checkRunners(battingTeam);
}

int startPoint_getCharacter(int team, int place) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (lineUpInfoStruct[team][i].battingOrder == place - 1) {
            return inMemRoster[team][lineUpInfoStruct[team][i].rosterSlot].stats.CharID;
        }
    }
    return inMemRoster[team][place - 1].stats.CharID;
}

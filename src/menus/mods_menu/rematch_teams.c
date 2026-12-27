#include "menus/mods_menu/rematch_teams.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/rematch.h"
#include "main/mods/series.h"
#include "main/mods/smart_batting_order.h"
#include "main/mods/smart_random_teams.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "menus/character_select/character_select.h"
#include "string.h"

static void pickRandomCaptains(void) {
    int* captains = Static_Stats_Tables.captainSelectedID;

    captains[0] = captainIDOrderedOnCapSS[randRangeInclusive(0, NUM_CAPTAINS - 1)];
    do {
        captains[1] = captainIDOrderedOnCapSS[randRangeInclusive(0, NUM_CAPTAINS - 1)];
    } while (captains[1] == captains[0]);
}

// The same steps as RANDOM on the character select screen, for both teams and their captains.
static void pickRandomTeams(void) {
    u8 picked[PLAYERS_PER_TEAM];
    int team;

    memset(Static_Stats_Tables.charOnCharacterGridSelected, FALSE,
           sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
    memset(Static_Stats_Tables.charIsStarred, 0, sizeof(Static_Stats_Tables.charIsStarred));
    memset(picked, FALSE, sizeof(picked));
    picked[0] = TRUE; // the captain keeps its color
    pickRandomCaptains();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[team]] = TRUE;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        mods_resetBattingSides(team);
        draftRandomDemoTeam(team);
        teamLogoDetermination(team);
        mods_arrangeRandomTeam(team, picked);
        calcStartingChemStars(team);
    }
    copyInfoToInMemRoster();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        mods_arrangeBattingOrder(team);
    }
    setCaptainLocInRoster();
}

BOOL rematch_prepareTeams(void) {
    switch (rematch_take()) {
    case REMATCH_SAME_TEAMS:
        rematch_restoreTeams();
        return TRUE;
    case REMATCH_NEXT_GAME:
        rematch_restoreTeams();
        series_goOn();
        return TRUE;
    case REMATCH_RANDOM_TEAMS:
        pickRandomTeams();
        return TRUE;
    default:
        return FALSE;
    }
}

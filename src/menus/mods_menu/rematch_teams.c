#include "menus/mods_menu/rematch_teams.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/card_box.h"
#include "main/mods/duplicates.h"
#include "main/mods/new_parks.h"
#include "main/mods/rematch.h"
#include "main/mods/saved_teams.h"
#include "main/mods/series.h"
#include "main/mods/smart_batting_order.h"
#include "main/mods/smart_random_teams.h"
#include "main/mods/stadium_names.h"
#include "main/mods/tournament.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "main/team_management/team_management.h"
#include "menus/character_select/character_select.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/tournament_menu.h"
#include "string.h"

static void pickRandomCaptains(void) {
    int* captains = Static_Stats_Tables.captainSelectedID;

    captains[0] = captainIDOrderedOnCapSS[randRangeInclusive(0, NUM_CAPTAINS - 1)];
    do {
        captains[1] = captainIDOrderedOnCapSS[randRangeInclusive(0, NUM_CAPTAINS - 1)];
    } while (captains[1] == captains[0]);
}

static void clearTeams(void) {
    memset(Static_Stats_Tables.charOnCharacterGridSelected, FALSE,
           sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
    memset(Static_Stats_Tables.charIsStarred, 0, sizeof(Static_Stats_Tables.charIsStarred));
}

// The game's draft always takes the captain.
static void replaceCaptain(int team) {
    int captain = Static_Stats_Tables.captainSelectedID[team];
    int id;

    do {
        id = randRangeInclusive(CHAR_ID_MIN, CHAR_ID_MAX);
    } while (Static_Stats_Tables.charOnCharacterGridSelected[id]);
    Static_Stats_Tables.charOnCharacterGridSelected[id] = TRUE;
    if (setVariantsSelected(team, id, TRUE)) {
        id = getCharacterVariant(id, 0);
    }
    cursorPositions.roster.rosterCharID[team][0] = id;
    cursorPositions.roster.chemWCaptain[team][0] =
        Static_Stats_Tables.characterStats[id / CHAR_STATS_PER_ROW][id % CHAR_STATS_PER_ROW].chemistryByCharacter[captain];
}

static void setTeamTaken(int team, BOOL isTaken) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        int id = cursorPositions.roster.rosterCharID[team][i];

        Static_Stats_Tables.charOnCharacterGridSelected[id] = isTaken;
        setVariantsSelected(team, id, isTaken);
    }
}

// The first team becomes about as good as a usual random team, and the second one as good as the first.
static void makeTeamFair(int team, const u8* picked) {
    s8 players[PLAYERS_PER_TEAM];

    mods_chooseFairTeam(team, picked, team != 0, players);
    setTeamTaken(team, FALSE);
    memcpy(cursorPositions.roster.rosterCharID[team], players, sizeof(players));
    setTeamTaken(team, TRUE);
}

// Character select does this, but not every way to a match goes through it.
static void startLineup(int team) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        lineUpInfoStruct[team][i].rosterSlot = lineUpInfoStruct[team][i].battingOrder = i;
        lineUpInfoStruct[team][i].inLineup = TRUE;
    }
}

void matchTeams_draft(void) {
    u8 picked[PLAYERS_PER_TEAM];
    int team;

    clearTeams();
    memset(picked, FALSE, sizeof(picked));
    picked[0] = !mods_isCaptainOptional();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        Static_Stats_Tables.charOnCharacterGridSelected[Static_Stats_Tables.captainSelectedID[team]] = TRUE;
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        mods_resetBattingSides(team);
        draftRandomDemoTeam(team);
        if (mods_isCaptainOptional()) {
            replaceCaptain(team);
        }
    }
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        startLineup(team);
        makeTeamFair(team, picked);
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

void matchTeams_draftAnyone(void) {
    pickRandomCaptains();
    matchTeams_draft();
}

void matchTeams_use(const SavedTeam* first, const SavedTeam* second) {
    const SavedTeam* teams[TEAMS_PER_GAME];
    int team;

    teams[0] = first;
    teams[1] = second;
    clearTeams();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        int captain = SAVED_TEAM_CAPTAIN(teams[team]);

        // Both teams can have the same character.
        memset(Static_Stats_Tables.charOnCharacterGridSelected, FALSE,
               sizeof(Static_Stats_Tables.charOnCharacterGridSelected));
        Static_Stats_Tables.captainSelectedID[team] = captain;
        cursorPositions.roster.rosterCharID[team][0] = captain;
        mods_resetBattingSides(team);
        savedTeams_pickOther(team, teams[team]);
        savedTeams_startRoster(team);
        savedTeams_fillRoster(team);
        teamLogoDetermination(team);
        calcStartingChemStars(team);
        startLineup(team);
    }
    copyInfoToInMemRoster();
    for (team = 0; team < TEAMS_PER_GAME; team++) {
        savedTeams_arrange(team);
        savedTeams_pick(team, SAVED_TEAM_NONE);
    }
    setCaptainLocInRoster();
}

BOOL rematch_prepareTeams(void) {
    switch (rematch_take()) {
    case REMATCH_SAME_TEAMS:
        rematch_restoreTeams();
        return TRUE;
    case REMATCH_NEXT_GAME:
        if (cardBox_isPlaying() && !tournament_isPlaying()) {
            cardPacksScreen_return();
            return FALSE;
        }
        rematch_restoreTeams();
        series_goOn();
        if (rematch_getStadium() == STADIUM_RANDOM) {
            selectRandomStadium();
        } else {
            newParks_choose(rematch_getStadium());
        }
        return TRUE;
    case REMATCH_RANDOM_TEAMS:
        cardBox_stopGame();
        matchTeams_draftAnyone();
        return TRUE;
    case REMATCH_BRACKET:
        tournamentScreen_return();
        return FALSE;
    default:
        return FALSE;
    }
}

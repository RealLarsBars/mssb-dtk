#include "menus/mods_menu/card_turns.h"
#include "main/mods/card_box.h"
#include "main/mods/doubles.h"
#include "main/mods/profiles.h"
#include "main/team_management/orderchange.h"
#include "string.h"

static s8 firstPlayers[DOUBLES_TEAMS];
static s8 activePlayers[DOUBLES_TEAMS] = { DOUBLES_EVERYONE, DOUBLES_EVERYONE };

BOOL cardTurns_hasMates(int team) {
    return doubles_isOn() && team < DOUBLES_TEAMS && doubles_getPlayerCount(team) > 1;
}

void cardTurns_start(int team, int player) {
    if (team < DOUBLES_TEAMS) {
        firstPlayers[team] = player;
    }
}

void cardTurns_startRandom(int team) {
    if (cardTurns_hasMates(team)) {
        cardTurns_start(team, randRangeInclusive(0, doubles_getPlayerCount(team) - 1));
    }
}

static int getPlayer(int team, int turn) {
    return (firstPlayers[team] + turn) % doubles_getPlayerCount(team);
}

static void setActive(int team, int player) {
    activePlayers[team] = player;
    doubles_setActivePlayer(team, player); // for the rumble
}

void cardTurns_set(int team, int turn) {
    if (cardTurns_hasMates(team)) {
        setActive(team, turn == CARD_TURNS_SHARED ? DOUBLES_EVERYONE : getPlayer(team, turn));
    }
}

void cardTurns_stop(void) {
    int team;

    for (team = 0; team < DOUBLES_TEAMS; team++) {
        setActive(team, DOUBLES_EVERYONE);
    }
}

int cardTurns_getPort(int team) {
    int port;

    if (!cardTurns_hasMates(team) || activePlayers[team] == DOUBLES_EVERYONE) {
        return -1;
    }
    port = doubles_getPort(team, activePlayers[team]);
    return g_RealPads[port].err == PAD_ERR_NO_CONTROLLER ? -1 : port;
}

const char* cardTurns_getName(int team, int turn) {
    static char guest[] = "PLAYER 1";
    int port;

    if (!cardTurns_hasMates(team)) {
        return cardTeams[team].name;
    }
    port = doubles_getPort(team, getPlayer(team, turn));
    if (profiles_getPicked(port) != PROFILE_NONE) {
        return profiles_getName(profiles_getPicked(port));
    }
    guest[7] = '1' + port;
    return guest;
}

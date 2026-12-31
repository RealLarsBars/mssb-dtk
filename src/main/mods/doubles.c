#include "main/mods/doubles.h"
#include "main/system/input_types.h"
#include "string.h"

typedef struct DoublesTeam {
    s8 ports[PAD_MAX_CONTROLLERS];
    s8 playerCount;
    s8 activePlayer; // or DOUBLES_EVERYONE
} DoublesTeam;

static DoublesTeam doublesTeams[DOUBLES_TEAMS];
static BOOL isDoublesOn;

void doubles_start(const s8* teams) {
    int port;

    memset(doublesTeams, 0, sizeof(doublesTeams));
    doublesTeams[0].activePlayer = doublesTeams[1].activePlayer = DOUBLES_EVERYONE;
    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        if (teams[port] != DOUBLES_NOBODY) {
            DoublesTeam* team = &doublesTeams[teams[port]];

            team->ports[team->playerCount++] = port;
        }
    }
    isDoublesOn = TRUE;
    doubles_updatePads();
}

void doubles_stop(void) {
    isDoublesOn = FALSE;
    doubles_updatePads();
}

BOOL doubles_isOn(void) {
    return isDoublesOn;
}

int doubles_getPlayerCount(int team) {
    return doublesTeams[team].playerCount;
}

int doubles_getPort(int team, int player) {
    return doublesTeams[team].ports[player];
}

void doubles_setActivePlayer(int team, int player) {
    doublesTeams[team].activePlayer = player;
}

// A player whose controller is unplugged can't hold up the game: the whole team takes over.
static BOOL isActive(const DoublesTeam* team, int player) {
    return team->activePlayer == DOUBLES_EVERYONE || team->activePlayer == player ||
           g_RealPads[team->ports[team->activePlayer]].err == PAD_ERR_NO_CONTROLLER;
}

static int getStrength(s8 x, s8 y) {
    return x * x + y * y;
}

static void addPad(PadInput* out, const PadInput* in, u16 mask) {
    out->hold |= in->hold & mask;
    out->trg |= in->trg & mask;
    out->rep |= in->rep & mask;
}

static void addSticks(PadInput* out, const PadInput* in) {
    out->stickButtons |= in->stickButtons;
    if (getStrength(in->stickX, in->stickY) > getStrength(out->stickX, out->stickY)) {
        out->stickX = in->stickX;
        out->stickY = in->stickY;
    }
    if (getStrength(in->substickX, in->substickY) > getStrength(out->substickX, out->substickY)) {
        out->substickX = in->substickX;
        out->substickY = in->substickY;
    }
    if (in->triggerL > out->triggerL) {
        out->triggerL = in->triggerL;
    }
    if (in->triggerR > out->triggerR) {
        out->triggerR = in->triggerR;
    }
}

static void updateTeamPad(PadInput* pad, const DoublesTeam* team) {
    int i;

    for (i = 0; i < team->playerCount; i++) {
        const PadInput* real = &g_RealPads[team->ports[i]];

        if (real->err != PAD_ERR_NO_CONTROLLER) {
            pad->err = PAD_ERR_NONE;
        }
        if (isActive(team, i)) {
            addPad(pad, real, 0xFFFF);
            addSticks(pad, real);
        } else {
            addPad(pad, real, INPUT_BUTTON_START);
        }
    }
    pad->prev = pad->hold;
}

void doubles_updatePads(void) {
    int i;

    if (!isDoublesOn) {
        memcpy(g_PadInput, g_RealPads, sizeof(g_PadInput));
        return;
    }
    memset(g_PadInput, 0, sizeof(g_PadInput));
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        g_PadInput[i].err = PAD_ERR_NO_CONTROLLER;
    }
    for (i = 0; i < DOUBLES_TEAMS; i++) {
        updateTeamPad(&g_PadInput[i], &doublesTeams[i]);
    }
}

u16 doubles_getEverybodysPresses(void) {
    u16 pressed = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        pressed |= g_RealPads[port].trg;
    }
    return pressed;
}

u32 doubles_getRumblePorts(int port) {
    u32 ports = 0;
    int i;

    if (!isDoublesOn) {
        return 1 << port;
    }
    if (port < DOUBLES_TEAMS) {
        for (i = 0; i < doublesTeams[port].playerCount; i++) {
            if (isActive(&doublesTeams[port], i)) {
                ports |= 1 << doublesTeams[port].ports[i];
            }
        }
    }
    return ports;
}

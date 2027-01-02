#include "game/mods/match_cards.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/replay/replay_inputs.h"
#include "game/match_setup/pause_menu.h"
#include "game/mods/match_mods.h"
#include "game/mods/match_sides.h"
#include "game/mods/starting_lineups.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_look.h"
#include "main/mods/card_pictures.h"
#include "main/mods/menu_frame.h"
#include "main/mods/profiles.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "main/system/input_types.h"
#include "main/system/memory_stack.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "musyx/musyx.h"
#include "string.h"

#define PAGE_LAYER 2     // that of the pause menu, which gets drawn before
#define ICON_FIELDING 31 // of UI_TAG_GLYPH_SHEETS
#define PANEL_Y 44.0f
#define HINT_X 210.0f // the other half is for match_sides.c
#define HINT_Y 424.0f
#define SPARE_MEMORY 0x10000 // what has to stay free next to the pictures

#define playSound(id) sndFXStartEx(id, menuFxVolumes[(id) - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0)

typedef enum _CARDS_STATE {
    CARDS_CLOSED,
    CARDS_LINEUPS, // choosing a player
    CARDS_LOOK,    // at one card
    CARDS_CLOSING, // the last picture is still coming in
} CARDS_STATE;

static int state;
static int side;
static int slot; // in the batting order, from 1
static int frame;
static u8* memory; // for the pictures of one card. NULL if there isn't enough left
static PageFade pageFade;
static BOOL isDrawingPause;

BOOL matchCards_isUsed(void) {
    return mods_isMatch() && cardBox_isPlaying();
}

BOOL matchCards_isOpen(void) {
    return state != CARDS_CLOSED;
}

static int getTeam(void) {
    return side ^ g_GameLogic.team0IsHome;
}

static const Card* getCard(void) {
    return cardBox_getPlayer(getTeam(), g_GameLogic.battingOrderAndPositionMapping[side][slot][0]);
}

static void open(void) {
    state = CARDS_LINEUPS;
    side = 0;
    slot = 1;
    memset(&pageFade, 0, sizeof(pageFade));
    memory = NULL;
    if (g_MemoryStack.freeSize >= ONE_CARD_BYTES + SPARE_MEMORY) {
        memory = _OSAllocFromHeap(32, ONE_CARD_BYTES);
        cardPictures_openForOne(memory);
    }
    playSound(MENU_SFX_OPEN);
}

// FALSE while the last picture is still coming in.
static BOOL freeMemory(void) {
    if (memory != NULL) {
        if (!cardPictures_close()) {
            return FALSE;
        }
        freeMemoryBlock(memory);
        memory = NULL;
    }
    return TRUE;
}

static void updateLineups(u16 pressed, u16 repeated) {
    if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_Y)) {
        state = CARDS_CLOSING;
        playSound(MENU_SFX_CANCEL);
    } else if (pressed & INPUT_BUTTON_A) {
        const Card* card = getCard();

        state = CARDS_LOOK;
        cardLook_open();
        if (memory != NULL) {
            cardPictures_loadOne(card->number, cardDraw_getBase(card));
        }
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        slot += repeated & INPUT_BUTTON_UP ? -1 : 1;
        slot = slot < 1 ? PLAYERS_PER_TEAM : slot > PLAYERS_PER_TEAM ? 1 : slot;
        playSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        side ^= 1;
        playSound(MENU_SFX_CURSOR);
    }
}

BOOL matchCards_update(u16 pressed, u16 repeated, BOOL canOpen) {
    frame++;
    if (memory != NULL) {
        cardPictures_update();
    }
    switch (state) {
        case CARDS_CLOSED:
            if (canOpen && (pressed & INPUT_BUTTON_Y) && matchCards_isUsed()) {
                open();
                return TRUE;
            }
            return FALSE;
        case CARDS_LINEUPS:
            updateLineups(pressed, repeated);
            break;
        case CARDS_LOOK:
            if (cardLook_update(pressed, repeated)) {
                state = CARDS_LINEUPS;
            }
            break;
        case CARDS_CLOSING:
            if (pageFade.background == 0 && freeMemory()) {
                state = CARDS_CLOSED;
            }
            break;
    }
    return TRUE;
}

BOOL matchCards_isCovering(void) {
    return pageFade.isCovering;
}

void matchCards_draw(void) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Choose" }, { FOOTER_A, "Look" }, { FOOTER_B, "Back" } };

    if (state == CARDS_CLOSED) {
        return;
    }
    screenDraw_begin(PAGE_LAYER);
    if (!menuFrame_drawPage(&pageFade, state != CARDS_CLOSING, PAGE_LAYER)) {
        return;
    }
    if (state == CARDS_LOOK) {
        int team = getTeam();
        const Card* card = getCard();
        StatTable stats;

        cardDraw_getStats(card, &stats);
        cardLook_draw(card, 0, g_GameLogic.teamIsCPU[team] ? PROFILE_NONE : profiles_getShownForTeam(g_GameLogic.teamPort[team]),
                      stats.BattingStance != inMemRoster[team][g_GameLogic.battingOrderAndPositionMapping[side][slot][0]].stats.BattingStance,
                      frame);
        return;
    }
    menuFrame_drawHeader("Cards", ICON_FIELDING);
    startingLineups_drawSide(0, LINEUP_LEFT_X, PANEL_Y, side == 0 ? slot : 0);
    startingLineups_drawSide(1, LINEUP_RIGHT_X, PANEL_Y, side == 1 ? slot : 0);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

// ---- The pause menu ----

static BOOL isChoosing(void) {
    return (pauseControl.screen == PAUSE_SCREEN_FIELDING_MENU || pauseControl.screen == PAUSE_SCREEN_BATTING_MENU) &&
           pauseControl.state == PAUSE_MENU_STATE_CHOOSE && !pauseControl.cpuInControl && !matchSides_isOpen();
}

static void drawPause(void) {
    if (!pauseControl.isPaused || g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0) {
        isDrawingPause = FALSE;
        removeCurrentDrawingItem();
        return;
    }
    if (isChoosing() && state == CARDS_CLOSED) {
        screenDraw_begin(PAGE_LAYER);
        menuDraw_text("Y  Look at Cards", HINT_X, HINT_Y, 11.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
    matchCards_draw();
}

void matchCards_startPause(void) {
    if (!isDrawingPause && matchCards_isUsed()) {
        isDrawingPause = TRUE;
        menuDraw_init();
        insertSceneTask(drawPause, SCREEN_DRAW_PRIORITY);
    }
}

BOOL matchCards_updatePause(void) {
    return matchCards_update(pauseControl.input[PAUSE_INPUT_NEW], pauseControl.input[PAUSE_INPUT_REPEAT], isChoosing());
}

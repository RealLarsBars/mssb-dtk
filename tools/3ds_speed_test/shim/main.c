// Runs a match without the menus before it: one that the computer plays against itself, as the game does when nobody touches the
// title screen, or one against the computer. The app times each step.
#include "main/system/main.h"
#include "main/system/system_state.h"
#include "main/system/scene_task_list.h"
#include "main/system/scene_task_run.h"
#include "main/system/rel_loader.h"
#include "main/system/controller.h"
#include "main/system/controller_init.h"
#include "main/system/memory_stack.h"
#include "main/graphics/graphic.h"
#include "main/graphics/graphic_state.h"
#include "main/graphics/shadow_map.h"
#include "main/graphics/screen_capture.h"
#include "main/graphics/sprt.h"
#include "main/graphics/debug_font.h"
#include "main/effects/particle_effects.h"
#include "main/effects/ball_water.h"
#include "main/file/dvdsys.h"
#include "main/file/disk_read.h"
#include "main/file/dvd_cancel.h"
#include "main/mods/mod_settings.h"
#include "main/mods/new_parks.h"
#include "main/mods/resume_game.h"
#include "main/model/model.h"
#include "main/sound/sound_setup.h"
#include "main/team_management/character_tables.h"
#include "main/ui/spani_default.h"
#include "main/ui/ui_records.h"
#include "static/menu_control.h"
#include "game/match_setup/game_rel_entry.h"
#include "game/match_setup/match_loading.h"
#include "menus/system/menu_screen.h"
#include "game/replay/replay_inputs.h"
#include "game/baserunning/runner_types.h"
#include "game/fielding/fielder_types.h"
#include "host.h"

extern AssetLoadInstructions rosterFileDescriptorMenus;
extern MatchFileDescriptor ownFiles[]; // new_parks.c; packing a disc fills in where they are
void gameProlog(void);
void gameEpilog(void);
void title_setupDemoMatch(void);
void speedTest_nextFrame(void);
void initMemoryCards(void);
void statEdits_onTableLoaded(void);
void mods_onChemistryLoaded(void);

static u8 drawLists[2][0x40] __attribute__((aligned(4)));
static int drawList;
static BOOL isMatchRunning;
static BOOL isMatchOver; // somebody played to the end, or left from the pause menu
extern BOOL skipSkin;
void buildAllLateMatrices(void);
extern int stepNumber, speedTest_isPlayed;
extern unsigned speedTest_pad;
int speedTest_stadium = -1; // -1: what the game picks

static int matches;

static void setUpMatch(void) {
    if (matches != 0) { // the menus would be next
        isMatchOver = TRUE;
        return;
    }
    matches++;
    ARAMTransfer(&rosterFileDescriptorMenus, (s32)&Static_Stats_Tables, DISK_LOAD_RAW, 0);
    statEdits_onTableLoaded();
    mods_onChemistryLoaded();
    title_setupDemoMatch();
    g_d_GameSettings.GameModeSelected = GAME_TYPE_EXHIBITION_GAME; // a demo ends after half an inning
    g_d_GameSettings.exhibitionMatchInd = 1;
    if (speedTest_isPlayed) {
        g_d_GameSettings.p2_CPU_match_code = P2_CPU_CODE_1_PLAYER_GAME;
        mods_set(MOD_INTROS, 1); // straight to the match
    }
    if (speedTest_stadium >= 0) {
        g_d_GameSettings.StadiumID = speedTest_stadium;
    }
    OSReport("The match is at stadium %d\n", g_d_GameSettings.StadiumID);
    currentDrawingItem->currentDrawingItem->state = 1;
    removeCurrentDrawingItem();
}

// In place of the code files. The menus' one only sets the match up, and the match's one is the game's.
void speedTest_startCode(BOOL isMatch) {
    g_System.heapLoAfterRel = (u32)g_MemoryStack.lo;
    if (isMatch) {
        gameProlog();
        isMatchRunning = TRUE;
    } else {
        menuControlVariables = &g_MenuControl;
        g_MenuControl.currentScreen = MENU_SCREEN_NONE;
        insertSceneTask(setUpMatch, 0x8000);
    }
}
void speedTest_endCode(void) {
    if (isMatchRunning) {
        gameEpilog();
    }
    isMatchRunning = FALSE;
}
int game_isMatchRunning(void) { return isMatchRunning; }

void game_boot(void) {
    if (!host_read(HOST_FILE_OWN_LIST, 0, 8 * sizeof(MatchFileDescriptor), ownFiles)) {
        OSPanic("main.c", 0, "no list of files");
    }
    initRenderMode(NULL, 0x40000, 0x10);
    initShadowMaps(1);
    initDiscErrorTexture();
    initDebugFontTexture();
    initializeDVDSystem();
    f_initSound();
    initInputDevices();
    resetAllDrawingStructs_tonop();
    initDrawCallbackList((DrawCallbackNode*)drawLists[0], 0x10);
    initMemoryCards();
    DrawShadows(0);
    initUISystem();
    resetUIRecords();
    initParticleSystem();
    initScreenBlur();
    resetEffectState();
    g_System.animationsFrozen = 0;
    resetCharGridTransitions();
    loadDefaultMinigameRecords();
}

void game_update(void) {
    stepNumber++;
    speedTest_nextFrame();
    initDrawCallbackList((DrawCallbackNode*)drawLists[drawList], 0x10);
    readControllers();
    resumeGame_update();
    runSceneTasks();
    flushSpriteLayers();
}

typedef void (*DrawCallback)(DrawCallbackNode* node);

static void runDrawCallbacks(u32 phase) { // drawThreadMain
    DrawCallbackNode* node = (DrawCallbackNode*)g_Graphic.callbacks;
    u32 link;

    while ((link = node->link) != 0) {
        if (!(link & 1) && (link & 2) == phase && node->func != NULL) {
            ((DrawCallback)node->func)(node);
        }
        node = (DrawCallbackNode*)(link & ~3);
    }
}

void game_draw(int isForShadows) {
#ifdef GRAPHICS // the players' shadows are a picture of their own, which the app puts first
    if (isForShadows) {
        buildAllLateMatrices();
        applyCharacterActorControls();
        // The last thing of the picture before may have been one that shines: shadows drawn like that add up to black
        GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        drawShadowMap();
        return;
    }
#else
    buildAllLateMatrices();
    applyCharacterActorControls();
    drawShadowMap();
#endif
    runDrawCallbacks(2);
    drawScene3D();
    runDrawCallbacks(0);
#ifndef GRAPHICS // makes a texture from what was drawn, which the graphics test doesn't do yet
    captureBlurFrame();
#endif
    drawList ^= 1;
}

// A number for the state of the ball and everyone on the field, to see if a change to the code changes the play. Addresses
// differ from build to build, so they are left out.
static u32 sum(u32 hash, const void* state, u32 size) {
    const u32* word = state;
    u32 i;

    for (i = 0; i < size / 4; i++) {
        if (word[i] < 0x00100000 || word[i] >= 0x04000000) {
            hash = (hash ^ word[i]) * 16777619;
        }
    }
    return hash;
}

static u32 playHash = 2166136261u;
void speedTest_addToHash(void) {
    f32* shadow = &g_Ball.physicsSubstruct.twoFrameLookback[1]; // the height of the ball's shadow: left unset without ground under it
    u32 before = (u32)shadow - (u32)&g_Ball;

    playHash = sum(playHash, &g_Ball, before);
    playHash = sum(playHash, shadow + 1, sizeof(g_Ball) - before - 4);
    playHash = sum(playHash, &g_Pitcher, sizeof(g_Pitcher));
    playHash = sum(playHash, &g_Batter, sizeof(g_Batter));
    playHash = sum(playHash, g_Runners, sizeof(g_Runners));
    playHash = sum(playHash, g_Fielders, sizeof(g_Fielders));
}

void speedTest_report(int frame) {
    OSReport("play %x ", playHash);
    OSReport("frame %d: status %d, scene %d, batting %d, strikes %d, balls %d, outs %d, inning %d, score %d:%d, files %d\n", frame, g_GameLogic.gameStatus,
             g_GameLogic.sceneID, g_GameLogic.battingTeamIsHome, g_BallsStrikesOuts.strikes, g_BallsStrikesOuts.balls,
             g_BallsStrikesOuts.outs, g_Scores.Inning, *(s16*)&g_Scores.scores[0], *(s16*)&g_Scores.scores[1], filesRead);
}

// What the app on the 3DS asks for, by the numbers in app/main.c
int game_getState(int which) {
    switch (which) {
    case 0: return isMatchRunning;
    case 1: return filesRead;
    case 2: return g_Scores.Inning;
    case 3: return g_BallsStrikesOuts.outs;
    case 4: return *(s16*)&g_Scores.scores[0];
    case 5: return *(s16*)&g_Scores.scores[1];
    case 7: return isMatchOver;
    default: return g_GameLogic.gameStatus;
    }
}
void game_setOption(int which, int value) {
    if (which == 0) {
        speedTest_stadium = value;
    } else if (which == 1) {
        skipSkin = value;
    } else if (which == 2) {
        noPicture = value;
    } else if (which == 3) {
        speedTest_isPlayed = value;
    } else {
        speedTest_pad = value;
    }
}

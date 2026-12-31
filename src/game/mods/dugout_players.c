#include "game/mods/dugout_players.h"
#include "Dolphin/gx.h"
#include "Dolphin/os.h"
#include "game/match_setup/character_constants.h"
#include "game/match_setup/game_logic_types.h"
#include "game/mods/match_mods.h"
#include "game/mods/stadium_looks.h"
#include "game/replay/replay_inputs.h"
#include "game/stadium/stadium_draw.h"
#include "main/file/dvd_cancel.h"
#include "main/file/dvdsys.h"
#include "main/mods/new_parks.h"
#include "main/system/memory_stack.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/roster_data.h"
#include "stl/math.h"
#include "string.h"

#define PICTURE_SIZE 64
#define COLOR_COUNT 16
#define SPARE_MEMORY 0x40000 // what has to stay free next to all pictures while a stadium loads
#define DEGREES (3.1415927f / 180.0f)
#define MOST_TURN (18.0f * DEGREES) // toward the camera
#define ROW_COUNT 2
#define MOVE_TIME 44 // frames, for a sway or two hops
#define SWAY 0.02f   // of the height
#define HOP 0.17f    // of the height

// A record of the file, one for each CHAR_ID. The figure stands on the lower edge.
typedef struct DugoutPicture {
    u16 colors[COLOR_COUNT];
    u8 pixels[PICTURE_SIZE * PICTURE_SIZE / 2];
} DugoutPicture;

// A row of players from one end to the other, in the dugout on the side of third base. The other one is its mirror image.
typedef struct DugoutRow {
    f32 from[2]; // x and z in meters
    f32 to[2];
    f32 floor; // up, higher where they stand on the bench
    f32 room;  // the most height a player has
    int count;
} DugoutRow;

typedef enum _LOAD_STEP {
    LOAD_STEP_START,
    LOAD_STEP_READ,
    LOAD_STEP_DONE,
} LOAD_STEP;

// The row in the back comes first, because it has to be drawn first.
static const DugoutRow dugouts[][ROW_COUNT] = {
    // Mario Stadium
    { { { -30.9f, -4.6f }, { -20.4f, -14.6f }, 0.75f, 3.1f, 5 }, { { -28.6f, -4.6f }, { -20.4f, -12.6f }, 0.0f, 2.5f, 4 } },
    // Bowser's Castle
    { { { -26.4f, -10.6f }, { -18.4f, -16.0f }, 0.0f, 3.0f, 5 }, { { -25.2f, -9.4f }, { -17.8f, -14.4f }, 0.0f, 2.3f, 4 } },
    // Wario Palace
    { { { -34.4f, 3.4f }, { -27.0f, -5.2f }, 0.35f, 3.2f, 5 }, { { -32.6f, 3.4f }, { -26.4f, -3.6f }, 0.0f, 2.4f, 4 } },
    // Yoshi Park
    { { { -34.4f, -0.9f }, { -26.7f, -8.1f }, 1.0f, 3.2f, 5 }, { { -32.8f, -0.4f }, { -26.2f, -6.6f }, 0.0f, 2.4f, 4 } },
    // Peach Garden
    { { { -34.6f, -4.9f }, { -26.8f, -11.0f }, 0.8f, 2.9f, 5 }, { { -32.9f, -4.2f }, { -26.1f, -9.6f }, 0.0f, 2.3f, 4 } },
    // DK Jungle
    { { { -30.4f, 9.6f }, { -21.8f, 0.6f }, 0.9f, 3.0f, 5 }, { { -29.0f, 9.6f }, { -21.2f, 1.8f }, 0.0f, 2.4f, 4 } },
    // Toy Field has no dugouts
    { { { 0.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f, 0.0f, 0 } },
    // The new parks have the same ones
    { { { -35.6f, 13.1f }, { -30.0f, -0.6f }, 0.0f, 2.2f, 9 } },
    { { { -35.6f, 13.1f }, { -30.0f, -0.6f }, 0.0f, 2.2f, 9 } },
    { { { -35.6f, 13.1f }, { -30.0f, -0.6f }, 0.0f, 2.2f, 9 } },
    { { { -35.6f, 13.1f }, { -30.0f, -0.6f }, 0.0f, 2.2f, 9 } },
    { { { -35.6f, 13.1f }, { -30.0f, -0.6f }, 0.0f, 2.2f, 9 } },
};

// How light it is in there, for the same order of stadiums
static const f32 dugoutLights[] = { 0.94f, 0.66f, 0.8f, 0.94f, 0.92f, 0.78f, 1.0f, 0.94f, 0.88f, 0.6f, 0.94f, 0.94f };

static int loadStep;
static DugoutPicture* pictures; // NULL if there isn't enough memory
static const DugoutPicture* playerPictures[TEAMS_PER_GAME][PLAYERS_PER_TEAM];
static f32 playerHeights[TEAMS_PER_GAME][PLAYERS_PER_TEAM]; // in meters
static f32 pictureHeights[TEAMS_PER_GAME][PLAYERS_PER_TEAM]; // the part of the picture that the player fills
static f32 cheers[TEAMS_PER_GAME]; // by side, from 0 to 1

void dugoutPlayers_startLoading(void) {
    loadStep = LOAD_STEP_START;
    pictures = NULL;
    memset(cheers, 0, sizeof(cheers));
}

static f32 getFilledPart(const DugoutPicture* picture) {
    int y, x;

    // Stored in blocks of 8 by 8
    for (y = 0; y < PICTURE_SIZE; y++) {
        const u8* row = &picture->pixels[(y >> 3) * (PICTURE_SIZE * 4) + (y & 7) * 4];

        for (x = 0; x < PICTURE_SIZE / 8; x++) {
            if (*(const u32*)(row + x * 32) != 0) {
                return (f32)(PICTURE_SIZE - y) / PICTURE_SIZE;
            }
        }
    }
    return 1.0f;
}

// Keeps only the pictures of the characters in the match, and gives back the rest of the memory.
static void keepPlayers(void) {
    int kept = 0;
    int charID, team, i;

    for (charID = 0; charID < NUM_CHOOSABLE_CHARACTERS; charID++) {
        const DugoutPicture* picture = NULL;

        for (team = 0; team < TEAMS_PER_GAME; team++) {
            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (inMemRoster[team][i].stats.CharID != charID) {
                    continue;
                }
                if (picture == NULL) {
                    picture = memcpy(&pictures[kept], &pictures[charID], sizeof(DugoutPicture));
                    kept++;
                }
                playerPictures[team][i] = picture;
                playerHeights[team][i] = 0.01f * characterHeightsCm[charID] * charSizeMultipliers[charID][0];
                pictureHeights[team][i] = getFilledPart(picture);
            }
        }
    }
    DCStoreRange(pictures, kept * sizeof(DugoutPicture));
    if (g_MemoryStack.lo == (u8*)(pictures + NUM_CHOOSABLE_CHARACTERS)) {
        resizeMemoryBlock(pictures, kept * sizeof(DugoutPicture));
    }
}

BOOL dugoutPlayers_load(void) {
    int size = NUM_CHOOSABLE_CHARACTERS * sizeof(DugoutPicture);

    if (loadStep == LOAD_STEP_DONE) {
        return TRUE;
    }
    if (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
        return FALSE;
    }
    if (loadStep == LOAD_STEP_READ) {
        keepPlayers();
        loadStep = LOAD_STEP_DONE;
        return TRUE;
    }
    if (!mods_isMatch() || dugouts[newParks_getStadium()][0].count == 0 || g_MemoryStack.freeSize < size + SPARE_MEMORY) {
        loadStep = LOAD_STEP_DONE;
        return TRUE;
    }
    pictures = _OSAllocFromHeap(32, size);
    ARAMTransfer(newParks_getDugoutPlayers(), (s32)pictures, DISK_LOAD_RAW, 0);
    loadStep = LOAD_STEP_READ;
    return FALSE;
}

BOOL dugoutPlayers_isUsed(void) {
    return pictures != NULL && loadStep == LOAD_STEP_DONE && mods_isMatch();
}

static BOOL isCheering(int side) {
    switch (g_GameLogic.gameStatus) {
        case GAME_STATUS_HOMERUN_END:
        case GAME_STATUS_HOMERUN_LAP:
        case GAME_STATUS_BATTER_CELEBRATION:
            return side == g_GameLogic.battingTeamIsHome;
        case GAME_STATUS_END_OF_GAME:
        case GAME_STATUS_CHAMPIONSHIP:
            return g_Scores.scores[side].total > g_Scores.scores[side ^ 1].total;
    }
    return FALSE;
}

void dugoutPlayers_update(void) {
    int side;

    for (side = 0; side < TEAMS_PER_GAME; side++) {
        cheers[side] += isCheering(side) ? 0.05f : -0.05f;
        cheers[side] = cheers[side] < 0.0f ? 0.0f : cheers[side] > 1.0f ? 1.0f : cheers[side];
    }
}

static u32 getLight(void) {
    const StadiumLook* look = stadiumLooks_get();
    f32 light = 255.0f * dugoutLights[newParks_getStadium()];
    u32 color = 0;
    int k;

    if (look == NULL && g_d_GameSettings.miniGameStadiumIndicator != 0) {
        light *= 0.7f; // Mario Stadium at night
    }
    for (k = 0; k < 3; k++) {
        f32 channel = light;

        if (look != NULL) {
            channel *= 0.5f * (look->aroundLight[k] + look->fieldLight[k]);
        }
        color = color << 8 | (u32)(channel > 255.0f ? 255.0f : channel);
    }
    return color << 8 | 0xFF;
}

static void beginDrawing(MtxPtr view) {
    GXLoadPosMtxImm(view, 0);
    GXSetCurrentMtx(0);
    GXSetCullMode(GX_CULL_NONE);
    GXClearVtxDesc();
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GXSetNumChans(1);
    GXSetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
    GXSetNumTexGens(1);
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2X4, GX_TG_TEX0, GX_IDENTITY, GX_FALSE, GX_PTIDENTITY);
    GXSetNumIndStages(0);
    GXSetNumTevStages(1);
    GXSetTevDirect(GX_TEVSTAGE0);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
    GXSetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO);
    GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    GXSetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
    GXSetZMode(TRUE, GX_LEQUAL, TRUE);
    GXSetZCompLoc(GX_FALSE);
    GXSetAlphaCompare(GX_GREATER, 0, GX_AOP_AND, GX_ALWAYS, 0);
}

static void drawPicture(const DugoutPicture* picture) {
    GXTexObj texture;
    GXTlutObj colors;

    GXInitTlutObj(&colors, (void*)picture->colors, GX_TL_RGB5A3, COLOR_COUNT);
    GXLoadTlut(&colors, GX_TLUT0);
    GXInitTexObjCI(&texture, (void*)picture->pixels, PICTURE_SIZE, PICTURE_SIZE, GX_TF_C4, GX_CLAMP, GX_CLAMP, GX_FALSE,
                   GX_TLUT0);
    GXInitTexObjLOD(&texture, GX_LINEAR, GX_LINEAR, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE, GX_ANISO_1);
    GXLoadTexObj(&texture, GX_TEXMAP0);
}

// Where the players in a row look: away from the wall, and a little toward the camera.
static f32 getFacing(f32 alongX, f32 alongZ, f32 x, f32 z, const Vec* eye) {
    f32 side = -alongZ * x + alongX * z > 0.0f ? -1.0f : 1.0f; // home plate is on the side they look to
    f32 facing = atan2(-alongZ * side, alongX * side);
    f32 turn = atan2(eye->x - x, eye->z - z) - facing;

    if (turn > 180.0f * DEGREES) {
        turn -= 360.0f * DEGREES;
    } else if (turn < -180.0f * DEGREES) {
        turn += 360.0f * DEGREES;
    }
    return facing + (turn > MOST_TURN ? MOST_TURN : turn < -MOST_TURN ? -MOST_TURN : turn);
}

static void drawPlayer(int side, int slot, const DugoutRow* row, f32 place, const Vec* eye, u32 light) {
    int team = side ^ g_GameLogic.team0IsHome;
    f32 mirror = side != 0 ? -1.0f : 1.0f; // third base is at -x
    f32 x = mirror * (row->from[0] + (row->to[0] - row->from[0]) * place);
    f32 z = row->from[1] + (row->to[1] - row->from[1]) * place;
    f32 height = playerHeights[team][slot] < row->room ? playerHeights[team][slot] : row->room;
    f32 size = height / pictureHeights[team][slot];
    int time = (FrameCountOfEntireGame.frameCount + 17 * slot + 29 * side) % MOVE_TIME;
    f32 wave = sin(time * (360.0f * DEGREES / MOVE_TIME));
    f32 lean = SWAY * height * wave * (1.0f - cheers[side]);
    f32 bottom = -row->floor - HOP * height * (wave < 0.0f ? -wave : wave) * cheers[side]; // down is y in the game
    f32 facing = getFacing(mirror * (row->to[0] - row->from[0]), row->to[1] - row->from[1], x, z, eye);
    f32 acrossX = -0.5f * size * cos(facing); // from the middle of the picture to its right edge
    f32 acrossZ = 0.5f * size * sin(facing);

    drawPicture(playerPictures[team][slot]);
    GXBegin(GX_QUADS, GX_VTXFMT0, 4);
    GXPosition3f32(x - acrossX + lean, bottom - size, z - acrossZ);
    GXColor1u32(light);
    GXTexCoord2f32(0.0f, 0.0f);
    GXPosition3f32(x + acrossX + lean, bottom - size, z + acrossZ);
    GXColor1u32(light);
    GXTexCoord2f32(1.0f, 0.0f);
    GXPosition3f32(x + acrossX, bottom, z + acrossZ);
    GXColor1u32(light);
    GXTexCoord2f32(1.0f, 1.0f);
    GXPosition3f32(x - acrossX, bottom, z - acrossZ);
    GXColor1u32(light);
    GXTexCoord2f32(0.0f, 1.0f);
    GXEnd();
}

void dugoutPlayers_draw(MtxPtr view, const Vec* eye) {
    const DugoutRow* rows = dugouts[newParks_getStadium()];
    u32 light = getLight();
    int side, r, i;

    beginDrawing(view);
    for (side = 0; side < TEAMS_PER_GAME; side++) {
        int slot = 0;

        for (r = 0; r < ROW_COUNT; r++) {
            for (i = 0; i < rows[r].count; i++) {
                drawPlayer(side, slot, &rows[r], (i + 0.5f) / rows[r].count, eye, light);
                slot++;
            }
        }
    }
    GXSetCullMode(GX_CULL_BACK);
}

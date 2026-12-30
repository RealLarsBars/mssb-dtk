#include "main/mods/card_pictures.h"
#include "Dolphin/gx.h"
#include "main/file/dvdsys.h"
#include "main/file/dvd_cancel.h"
#include "main/mods/new_parks.h"
#include "string.h"

#define PALETTE_COLORS 256
#define PALETTE_SIZE (PALETTE_COLORS * 2)

#define CARD_WIDTH 184
#define CARD_HEIGHT 256
#define FIGURE_HEIGHT 192 // as wide as a card
#define WRAPPER_WIDTH 176
#define WRAPPER_HEIGHT 256
#define POSTER_WIDTH 640
#define POSTER_HEIGHT 448
#define POSTER_COUNT 41 // the gold cards
#define SMALL_SIZE 64 // of the ball and the glow

// How many bytes each picture has in the file, and then in memory
#define CARD_BYTES (CARD_WIDTH * CARD_HEIGHT + PALETTE_SIZE)
#define FIGURE_BYTES (CARD_WIDTH * FIGURE_HEIGHT + PALETTE_SIZE)
#define WRAPPER_BYTES (WRAPPER_WIDTH * WRAPPER_HEIGHT + PALETTE_SIZE)
#define BALL_BYTES (SMALL_SIZE * SMALL_SIZE + PALETTE_SIZE)
#define GLOW_BYTES (SMALL_SIZE * SMALL_SIZE * 2)
#define POSTER_BYTES (POSTER_WIDTH * POSTER_HEIGHT / 2)

// The file: the back of the cards with the ball, the glow and the bases, the wrappers, the characters, the posters, and then
// the back and the wrappers of the season
#define BASES_START (CARD_BYTES + BALL_BYTES + GLOW_BYTES)
#define COMMON_BYTES (BASES_START + CARD_BASE_COUNT * CARD_BYTES)
#define WRAPPERS_START COMMON_BYTES
#define CARDS_START (WRAPPERS_START + WRAPPER_KINDS * WRAPPER_BYTES)
#define POSTERS_START (CARDS_START + CARD_COUNT * FIGURE_BYTES)
#define SEASON_START (POSTERS_START + POSTER_COUNT * POSTER_BYTES)

// The memory. The wrappers and the poster have the same place.
#define SWAP_ROOM COMMON_BYTES
#define CARDS_ROOM (SWAP_ROOM + POSTER_BYTES)

// The pictures come in in this order.
typedef enum _PICTURE {
    PICTURE_COMMON,
    PICTURE_SEASON_BACK, // takes the place of the one before
    PICTURE_WRAPPERS,
    PICTURE_POSTER = PICTURE_WRAPPERS + WRAPPERS_SHOWN,
    PICTURE_CARDS,
    PICTURE_ONE_BASE = PICTURE_CARDS + CARD_PLACES, // these only for one card at a time
    PICTURE_ONE_GLOW,
    PICTURE_COUNT,
} PICTURE;

typedef enum _PICTURE_STATE { PICTURE_NONE, PICTURE_WANTED, PICTURE_LOADING, PICTURE_READY } PICTURE_STATE;

static u8 states[PICTURE_COUNT];
static u32 places[PICTURE_COUNT]; // in the file
static SpriteTexObj textures[PICTURE_COUNT];
static SpriteTexObj ball;
static SpriteTexObj glow;
static SpriteTexObj bases[CARD_BASE_COUNT];

typedef char PicturesFit[CARDS_ROOM + CARD_PLACES * FIGURE_BYTES <= CARD_PICTURES_BYTES ? 1 : -1];
typedef char OnePictureFits[CARD_BYTES + FIGURE_BYTES + GLOW_BYTES <= ONE_CARD_BYTES ? 1 : -1];

static u8* memory;
static BOOL isForOne;
static BOOL isOfSeason;

static BOOL isDiscFree(void) {
    return (s32)g_DiskLoader.loadStatus.flags[1] == DISK_LOAD_NONE_RUNNING;
}

static void initTexture(SpriteTexObj* texture, u8* image, int width, int height, int format) {
    memset(texture, 0, sizeof(*texture));
    texture->image = (u32)image;
    texture->width = width;
    texture->height = height;
    texture->format = format;
    texture->minFilter = texture->magFilter = GX_LINEAR;
    if (format == GX_TF_C8) {
        texture->tlut = (u32)image + width * height;
        texture->tlutCount = PALETTE_COLORS;
        texture->tlutFormat = GX_TL_RGB5A3;
    }
}

static int getRoom(int picture) {
    if (isForOne) {
        return picture == PICTURE_ONE_GLOW ? 0 : picture == PICTURE_ONE_BASE ? GLOW_BYTES : GLOW_BYTES + CARD_BYTES;
    }
    if (picture <= PICTURE_SEASON_BACK) {
        return 0;
    }
    if (picture < PICTURE_POSTER) {
        return SWAP_ROOM + (picture - PICTURE_WRAPPERS) * WRAPPER_BYTES;
    }
    return picture == PICTURE_POSTER ? SWAP_ROOM : CARDS_ROOM + (picture - PICTURE_CARDS) * FIGURE_BYTES;
}

static u32 getSize(int picture) {
    if (picture == PICTURE_COMMON) {
        return COMMON_BYTES;
    }
    if (picture == PICTURE_SEASON_BACK) {
        return CARD_BYTES;
    }
    if (picture < PICTURE_POSTER) {
        return WRAPPER_BYTES;
    }
    if (picture >= PICTURE_ONE_BASE) {
        return picture == PICTURE_ONE_BASE ? CARD_BYTES : GLOW_BYTES;
    }
    return picture == PICTURE_POSTER ? POSTER_BYTES : FIGURE_BYTES;
}

static void load(int picture, u32 place) {
    places[picture] = place;
    states[picture] = PICTURE_WANTED;
}

void cardPictures_open(void* room) {
    int i;

    memory = room;
    isForOne = FALSE;
    memset(states, PICTURE_NONE, sizeof(states));
    initTexture(&textures[PICTURE_COMMON], memory, CARD_WIDTH, CARD_HEIGHT, GX_TF_C8);
    initTexture(&ball, memory + CARD_BYTES, SMALL_SIZE, SMALL_SIZE, GX_TF_C8);
    initTexture(&glow, memory + CARD_BYTES + BALL_BYTES, SMALL_SIZE, SMALL_SIZE, GX_TF_IA8);
    for (i = 0; i < CARD_BASE_COUNT; i++) {
        initTexture(&bases[i], memory + BASES_START + i * CARD_BYTES, CARD_WIDTH, CARD_HEIGHT, GX_TF_C8);
    }
    for (i = PICTURE_WRAPPERS; i < PICTURE_POSTER; i++) {
        initTexture(&textures[i], memory + getRoom(i), WRAPPER_WIDTH, WRAPPER_HEIGHT, GX_TF_C8);
    }
    initTexture(&textures[PICTURE_POSTER], memory + SWAP_ROOM, POSTER_WIDTH, POSTER_HEIGHT, GX_TF_CMPR);
    for (i = PICTURE_CARDS; i < PICTURE_ONE_BASE; i++) {
        initTexture(&textures[i], memory + getRoom(i), CARD_WIDTH, FIGURE_HEIGHT, GX_TF_C8);
    }
    load(PICTURE_COMMON, 0);
    isOfSeason = FALSE;
}

void cardPictures_useSeason(void) {
    isOfSeason = TRUE;
    load(PICTURE_SEASON_BACK, SEASON_START);
}

void cardPictures_openForOne(void* room) {
    int i;

    memory = room;
    isForOne = TRUE;
    memset(states, PICTURE_NONE, sizeof(states));
    initTexture(&glow, memory + getRoom(PICTURE_ONE_GLOW), SMALL_SIZE, SMALL_SIZE, GX_TF_IA8);
    for (i = 0; i < CARD_BASE_COUNT; i++) {
        initTexture(&bases[i], memory + getRoom(PICTURE_ONE_BASE), CARD_WIDTH, CARD_HEIGHT, GX_TF_C8);
    }
    initTexture(&textures[PICTURE_CARDS], memory + getRoom(PICTURE_CARDS), CARD_WIDTH, FIGURE_HEIGHT, GX_TF_C8);
    load(PICTURE_ONE_GLOW, CARD_BYTES + BALL_BYTES);
}

void cardPictures_loadOne(int number, CARD_BASE base) {
    cardPictures_loadCard(0, number);
    load(PICTURE_ONE_BASE, BASES_START + base * CARD_BYTES);
}

static BOOL isOneReady(void) {
    return states[PICTURE_CARDS] == PICTURE_READY && states[PICTURE_ONE_BASE] == PICTURE_READY && states[PICTURE_ONE_GLOW] == PICTURE_READY;
}

void cardPictures_update(void) {
    int i;

    if (!isDiscFree()) {
        return;
    }
    for (i = 0; i < PICTURE_COUNT; i++) {
        if (states[i] == PICTURE_LOADING) {
            states[i] = PICTURE_READY;
            GXInvalidateTexAll();
        }
    }
    for (i = 0; i < PICTURE_COUNT; i++) {
        if (states[i] == PICTURE_WANTED) {
            states[i] = PICTURE_LOADING;
            ARAMTransfer(newParks_getCards(places[i], getSize(i)), (s32)(memory + getRoom(i)), DISK_LOAD_RAW, 0);
            return;
        }
    }
}

BOOL cardPictures_close(void) {
    if (!isDiscFree()) {
        return FALSE;
    }
    memset(states, PICTURE_NONE, sizeof(states));
    return TRUE;
}

void cardPictures_loadWrappers(const u8* kinds) {
    int i;

    states[PICTURE_POSTER] = PICTURE_NONE;
    for (i = 0; i < WRAPPERS_SHOWN; i++) {
        load(PICTURE_WRAPPERS + i, (isOfSeason ? SEASON_START + CARD_BYTES : WRAPPERS_START) + kinds[i] * WRAPPER_BYTES);
    }
}

void cardPictures_loadCard(int place, int number) {
    load(PICTURE_CARDS + place, CARDS_START + number * FIGURE_BYTES);
}

// The gold cards are the first ones.
void cardPictures_loadPoster(int number) {
    int i;

    for (i = PICTURE_WRAPPERS; i < PICTURE_POSTER; i++) {
        states[i] = PICTURE_NONE;
    }
    load(PICTURE_POSTER, POSTERS_START + number * POSTER_BYTES);
}

static const SpriteTexObj* getPicture(int picture) {
    return states[picture] == PICTURE_READY ? &textures[picture] : NULL;
}

const SpriteTexObj* cardPictures_getWrapper(int index) {
    return getPicture(PICTURE_WRAPPERS + index);
}

const SpriteTexObj* cardPictures_getCard(int place) {
    if (isForOne && !isOneReady()) {
        return NULL;
    }
    return getPicture(PICTURE_CARDS + place);
}

const SpriteTexObj* cardPictures_getPoster(void) {
    return getPicture(PICTURE_POSTER);
}

BOOL cardPictures_isReady(void) {
    return states[PICTURE_COMMON] == PICTURE_READY && (!isOfSeason || states[PICTURE_SEASON_BACK] == PICTURE_READY);
}

const SpriteTexObj* cardPictures_getBack(void) {
    return &textures[PICTURE_COMMON];
}

const SpriteTexObj* cardPictures_getBase(CARD_BASE base) {
    return &bases[base];
}

const SpriteTexObj* cardPictures_getBall(void) {
    return &ball;
}

const SpriteTexObj* cardPictures_getGlow(void) {
    return &glow;
}

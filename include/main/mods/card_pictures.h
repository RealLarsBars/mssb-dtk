#ifndef __MODS_CARD_PICTURES_H_
#define __MODS_CARD_PICTURES_H_

#include "main/graphics/sprt.h"
#include "main/mods/card_box.h"

// The pictures of the card packs, which the disc has in one file (tools/mods/cards/card_pictures.py). They come in one at a
// time while the screens go on, into memory that the screen gives them.

#define WRAPPER_KINDS 6
#define SEASON_WRAPPER_KINDS 3
#define WRAPPERS_SHOWN 3

// The cards under the characters. The first four are for the rarities, and every better kind has its own.
typedef enum _CARD_BASE {
    CARD_BASE_WOOD,
    CARD_BASE_BRONZE,
    CARD_BASE_SILVER,
    CARD_BASE_GOLD, // also for Bowser
    CARD_BASE_FOIL,
    CARD_BASE_IN_FORM,
    CARD_BASE_ALL_STAR,
    CARD_BASE_LEGEND,
    CARD_BASE_COUNT
} CARD_BASE;

#define CARD_PLACES (2 * TEAM_CARDS) // the cards of both teams

#define CARD_PICTURES_BYTES 1659904
#define ONE_CARD_BYTES 92160

// `room` is where the pictures go, from a multiple of 32 on: CARD_PICTURES_BYTES for all, or ONE_CARD_BYTES for one card at
// a time, which is place 0.
void cardPictures_open(void* room);
void cardPictures_useSeason(void); // after cardPictures_open: the season has its own wrappers and its own back of the cards
void cardPictures_openForOne(void* room);
void cardPictures_update(void); // every frame
BOOL cardPictures_close(void); // FALSE while the last picture is still coming in: call it again

// Each asks for a picture. The poster is a card's art for the whole screen, which only home runs have. It takes the memory
// of the wrappers.
void cardPictures_loadWrappers(const u8* kinds); // of WRAPPER_KINDS, or of SEASON_WRAPPER_KINDS
void cardPictures_loadCard(int place, int number);
void cardPictures_loadPoster(int number);

// After cardPictures_openForOne: takes the place of the card before.
void cardPictures_loadOne(int number, CARD_BASE base);

// NULL while it isn't there yet. After cardPictures_openForOne, the card also needs the other two.
const SpriteTexObj* cardPictures_getWrapper(int index);
const SpriteTexObj* cardPictures_getCard(int place); // the character, for FIGURE_BOX of card_draw.c
const SpriteTexObj* cardPictures_getPoster(void);

// These are there once cardPictures_isReady.
BOOL cardPictures_isReady(void);
const SpriteTexObj* cardPictures_getBack(void);
const SpriteTexObj* cardPictures_getBase(CARD_BASE base);
const SpriteTexObj* cardPictures_getBall(void);
const SpriteTexObj* cardPictures_getGlow(void); // white, and clear at the edges

#endif // !__MODS_CARD_PICTURES_H_

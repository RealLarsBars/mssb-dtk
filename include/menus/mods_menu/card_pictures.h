#ifndef __MENUS_MODS_MENU_CARD_PICTURES_H_
#define __MENUS_MODS_MENU_CARD_PICTURES_H_

#include "main/graphics/sprt.h"
#include "main/mods/card_box.h"

// The pictures of the card packs, which the disc has in one file (tools/mods/cards/card_pictures.py). They come in one at a
// time while the screens go on, into the memory that Challenge, Records and the Dictionary use.

#define WRAPPER_KINDS 6
#define WRAPPERS_SHOWN 3
#define CARD_PLACES (2 * TEAM_CARDS) // the cards of both teams

void cardPictures_open(void);
void cardPictures_update(void); // every frame
BOOL cardPictures_close(void); // FALSE while the last picture is still coming in: call it again

// Each asks for a picture. The poster is a card's art for the whole screen, which only home runs have. It takes the memory
// of the wrappers.
void cardPictures_loadWrappers(const u8* kinds);
void cardPictures_loadCard(int place, int number);
void cardPictures_loadPoster(int number);

// NULL while it isn't there yet.
const SpriteTexObj* cardPictures_getWrapper(int index);
const SpriteTexObj* cardPictures_getCard(int place);
const SpriteTexObj* cardPictures_getPoster(void);

// These are there once cardPictures_isReady.
BOOL cardPictures_isReady(void);
const SpriteTexObj* cardPictures_getBack(void);
const SpriteTexObj* cardPictures_getBall(void);
const SpriteTexObj* cardPictures_getGlow(void); // white, and clear at the edges

// The memory that is left: CARD_WORK_SIZE bytes, all 0 at first.
#define CARD_WORK_SIZE 0x8000
void* cardPictures_getWorkRoom(void);

#endif // !__MENUS_MODS_MENU_CARD_PICTURES_H_

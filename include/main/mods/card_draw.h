#ifndef __MODS_CARD_DRAW_H_
#define __MODS_CARD_DRAW_H_

#include "main/mods/card_box.h"
#include "main/mods/card_pictures.h"
#include "main/mods/menu_draw.h"

// Draws the cards and wrappers of the card packs, along with menu_draw.h.

#define PI 3.1415927f

// Where a card or a wrapper is
typedef struct CardPose {
    f32 x; // its middle
    f32 y;
    f32 height;
    f32 turn; // around its upright axis, in radians. 0 is the front
    f32 tilt; // to the right
} CardPose;

void cardDraw_setPose(CardPose* pose, f32 x, f32 y, f32 height);

// The card at a place of card_pictures.h, or its back if it is turned away. `details` is how much of the name and the stats
// shows, 0 to 255; only a card that faces the players should have them. `frame` moves the shine of a foil.
void cardDraw_card(const Card* card, int place, const CardPose* pose, int frame, int details);

// All black: the character alone, or the whole card if its art is a scene. The pose is for what shows.
void cardDraw_silhouette(const Card* card, int place, const CardPose* pose);

// `torn` is how far the top is torn off, from 0 to 1. Up to 2 it flies away.
void cardDraw_wrapper(int index, const CardPose* pose, f32 torn, u32 light);

CARD_BASE cardDraw_getBase(const Card* card); // the picture under the character

// A light that runs over a card once while progress goes from 0 to 1.
void cardDraw_sheen(const CardPose* pose, f32 progress, int alpha);

void cardDraw_glow(f32 x, f32 y, f32 radius, u32 rgba);
void cardDraw_rays(f32 x, f32 y, f32 length, f32 angle, u32 rgba);

// The four bases, of which some are lit
void cardDraw_mark(f32 x, f32 y, f32 size, int bases);

const char* cardDraw_getRarityName(CARD_RARITY rarity);
u32 cardDraw_getRarityColor(CARD_RARITY rarity);

const char* cardDraw_getKindName(CARD_KIND kind);
u32 cardDraw_getKindColor(CARD_KIND kind);

// What the kind of a card adds, in up to CARD_BOOST_LINES lines like "Power up 18". Returns how many.
#define CARD_BOOST_LINES 7
#define CARD_BOOST_LENGTH 40
int cardDraw_writeBoost(const Card* card, char lines[][CARD_BOOST_LENGTH]);
#define CARD_BONUS_LENGTH (CARD_BOOST_LINES * CARD_BOOST_LENGTH)
void cardDraw_writeBonus(const Card* card, char* text); // the same in one line

void cardDraw_writeStrengths(const Card* card, char* text); // what its better kinds build on, like "Power and Arm"
void cardDraw_writeOdds(const Card* card, char* text); // like "1 in 46 packs"

extern const MenuTextStyle cardBetterText; // green, for what the kind of a card made better

const char* cardDraw_getStyleName(const Card* card); // of the strength that the card builds on most, like "Slugger"

// How well a card plays each FIELDING_POSITION: 10 is the best of the usual characters, and better cards can pass it.
void cardDraw_ratePositions(const Card* card, u8* ratings);

// The positions that a card plays best, up to three
#define CARD_POSITIONS_LENGTH 10
void cardDraw_writePositions(const Card* card, char* text);
BOOL cardDraw_hasNewPositions(const Card* card); // its kind made it better somewhere else

// The stats that a card gives its player in the match, with those of its kind.
void cardDraw_getStats(const Card* card, StatTable* stats);

#endif // !__MODS_CARD_DRAW_H_

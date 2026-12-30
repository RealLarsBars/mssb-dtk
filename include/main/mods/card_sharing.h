#ifndef __MODS_CARD_SHARING_H_
#define __MODS_CARD_SHARING_H_

#include "main/mods/profiles.h"

// Which memory cards share their profiles (menus/mods_menu/profile_merge.h). One of them is the main card, and the others
// give it their games. A card is only ever one or the other, so that no game can get counted twice.

#define SHARING_MOST_CARDS 16

typedef struct GivenCard {
    u32 cardID;
    u16 round;                // how many times it gave its games
    u8 links[PROFILE_COUNT];  // for each of its profiles: the one here that it is the same person as, plus 1
    u8 spare[2];
} GivenCard;

typedef struct CardSharing {
    u32 magic;
    u16 crc; // of what follows
    u16 round;
    u32 cardID;     // 0 until it shares with another card
    u32 mainCardID; // that this one gives its games to, or 0
    GivenCard given[SHARING_MOST_CARDS]; // to this one
} CardSharing;

extern CardSharing cardSharing;

u32 cardSharing_makeID(void);
BOOL cardSharing_isUsed(void); // it has shared with another card

void cardSharing_forget(int profile); // when it is erased here

// `padding` is the one of the SaveImage.
void cardSharing_store(u8* padding);
void cardSharing_load(u8* padding);
void cardSharing_read(u8* padding, CardSharing* sharing); // of another save file. All 0 if it doesn't share
void cardSharing_write(u8* padding, CardSharing* sharing);

#endif // !__MODS_CARD_SHARING_H_

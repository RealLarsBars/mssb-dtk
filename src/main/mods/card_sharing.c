#include "main/mods/card_sharing.h"
#include "Dolphin/os.h"
#include "main/mcard/mcard.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define SHARING_MAGIC 'SHAR'

SAVE_CHECK_ROOM(CardSharing, SAVE_SHARING_ROOM);

CardSharing cardSharing;

static u16 getCrc(CardSharing* sharing) {
    return mcardCrc16((u8*)&sharing->round, sizeof(*sharing) - OFFSET_OF(CardSharing, round));
}

u32 cardSharing_makeID(void) {
    u32 id = (u32)OSGetTime() * 1103515245 + 12345;

    return id != 0 ? id : 1;
}

BOOL cardSharing_isUsed(void) {
    int i;

    for (i = 0; i < SHARING_MOST_CARDS; i++) {
        if (cardSharing.given[i].cardID != 0) {
            return TRUE;
        }
    }
    return cardSharing.mainCardID != 0;
}

void cardSharing_forget(int profile) {
    int i;
    int bit;

    for (i = 0; i < SHARING_MOST_CARDS; i++) {
        u16* links = &cardSharing.given[i].links;

        for (bit = 0; bit + SHARING_LINK_BITS <= 16; bit += SHARING_LINK_BITS) {
            if (((*links >> bit) & 7) == profile + 1) {
                *links &= ~(7 << bit);
            }
        }
    }
}

void cardSharing_write(u8* padding, CardSharing* sharing) {
    sharing->magic = SHARING_MAGIC;
    sharing->crc = getCrc(sharing);
    memcpy(&padding[SAVE_SHARING_OFFSET], sharing, sizeof(*sharing));
}

void cardSharing_read(u8* padding, CardSharing* sharing) {
    memcpy(sharing, &padding[SAVE_SHARING_OFFSET], sizeof(*sharing));
    if (sharing->magic != SHARING_MAGIC || sharing->crc != getCrc(sharing)) {
        memset(sharing, 0, sizeof(*sharing));
    }
}

void cardSharing_store(u8* padding) {
    cardSharing_write(padding, &cardSharing);
}

void cardSharing_load(u8* padding) {
    cardSharing_read(padding, &cardSharing);
}

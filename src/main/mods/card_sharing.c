#include "main/mods/card_sharing.h"
#include "main/mods/online.h"
#include "Dolphin/os.h"
#include "main/mcard/mcard.h"
#include "main/mods/save_layout.h"
#include "string.h"

#define SHARING_MAGIC 'SHR2'

SAVE_CHECK_ROOM(CardSharing, SAVE_SHARING_ROOM);

#if ONLINE_TEST
#define CARD_TICK() online_getTick()
#else
#define CARD_TICK() (u32)OSGetTime()
#endif

CardSharing cardSharing;

static u16 getCrc(CardSharing* sharing) {
    return mcardCrc16((u8*)&sharing->round, sizeof(*sharing) - OFFSET_OF(CardSharing, round));
}

u32 cardSharing_makeID(void) {
    u32 id = CARD_TICK() * 1103515245 + 12345;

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
    int k;

    for (i = 0; i < SHARING_MOST_CARDS; i++) {
        for (k = 0; k < PROFILE_COUNT; k++) {
            if (cardSharing.given[i].links[k] == profile + 1) {
                cardSharing.given[i].links[k] = 0;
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

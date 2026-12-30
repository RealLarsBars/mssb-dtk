#include "main/mods/old_save.h"
#include "main/mcard/mcard.h"
#include "main/mods/card_binder.h"
#include "main/mods/card_stats.h"
#include "main/mods/ultimate_team.h"
#include "string.h"

#define OLD_PROFILES 5
#define OLD_CARDS 90
#define OLD_ALL_CARDS (OLD_CARDS * CARD_KIND_COUNT)
#define OLD_SET_BYTES ((OLD_ALL_CARDS + 7) / 8)
#define OLD_RECENT_CARDS 40

// The crc of each part is of everything after its `crc` in the profiles, and of what follows `spare` in the others.
typedef struct OldHead {
    u32 magic;
    u16 crc;
    u16 spare;
} OldHead;

typedef struct OldProfile {
    char name[PROFILE_NAME_LENGTH + 1];
    u8 spare[3];
    u32 achievements;
    u16 wins;
    u16 losses;
    ProfileRecord records[OLD_PROFILES];
    CareerStats stats[NUM_CHOOSABLE_CHARACTERS];
    CareerDetails details[NUM_CHOOSABLE_CHARACTERS];
} OldProfile;

typedef struct OldProfiles {
    OldHead head;
    s8 picked[PAD_MAX_CONTROLLERS];
    OldProfile saved[OLD_PROFILES];
} OldProfiles;

// Of version 1.0.0, which only knew whether a card was ever a foil
typedef struct FirstBinder {
    u8 cards[(OLD_CARDS + 7) / 8];
    u8 foils[(OLD_CARDS + 7) / 8];
    u16 wins;
    u16 losses;
} FirstBinder;

typedef struct FirstBinders {
    OldHead head;
    FirstBinder binders[OLD_PROFILES];
} FirstBinders;

// Of the test versions after it. A set has a bit for each kind of a card.
typedef struct OldBinder {
    u8 cards[OLD_SET_BYTES];
    u16 wins;
    u16 losses;
} OldBinder;

typedef struct OldBinders {
    OldHead head;
    OldBinder binders[OLD_PROFILES];
} OldBinders;

typedef struct OldClub {
    u16 dust;
    u8 packs;
    u8 isStarted : 1;
    u8 hasTeam : 1;
    u8 cards[OLD_SET_BYTES]; // the lowest binary digit of the copies
    s8 order[PLAYERS_PER_TEAM];
    ClubPlayer players[TEAM_CARDS];
} OldClub;

typedef struct OldClubs {
    OldHead head;
    OldClub clubs[OLD_PROFILES];
} OldClubs;

typedef struct OldCopies {
    OldHead head;
    u8 digits[OLD_PROFILES][2][OLD_SET_BYTES]; // the higher ones
} OldCopies;

typedef struct OldCardStats {
    OldHead head;
    CardStats stats[OLD_PROFILES][OLD_RECENT_CARDS];
} OldCardStats;

static BOOL isWaiting;
static u64 oldSerial;

void oldSave_noteRead(u64 serial) {
    isWaiting = TRUE;
    oldSerial = serial;
}

void oldSave_noteMoved(void) {
    isWaiting = FALSE;
}

BOOL oldSave_isWaiting(void) {
    return isWaiting;
}

BOOL oldSave_isOn(u64 serial) {
    return isWaiting && serial == oldSerial;
}

const char* oldSave_getFile(int index) {
    static const char* const files[] = { OLD_SAVE_FILE, "MarioBaseballMods", "MarioBaseballShared", NULL };

    return files[index];
}

static const void* find(const u8* padding, u32 offset, u32 magic, int size) {
    const OldHead* head = (OldHead*)&padding[offset];

    return head->magic == magic && head->crc == mcardCrc16((u8*)(head + 1), size - sizeof(*head)) ? head : NULL;
}

static BOOL isSet(const u8* set, int number, int kind) {
    int bit = kind * OLD_CARDS + number;

    return set[bit / 8] >> bit % 8 & 1;
}

static void addToBinder(int profile, int number, int kind) {
    Card card;

    card.number = cardBox_findNewNumber(number);
    card.kind = kind;
    cardBinder_add(profile, &card);
}

static BOOL loadProfiles(u8* padding) {
    const OldProfiles* old = (OldProfiles*)&padding[0x3400];
    int i;

    if (old->head.magic != 'PROF' ||
        old->head.crc != mcardCrc16((u8*)&old->head.spare, sizeof(*old) - OFFSET_OF(OldHead, spare))) {
        return FALSE;
    }
    for (i = 0; i < OLD_PROFILES; i++) {
        const OldProfile* from = &old->saved[i];
        Profile* to = &profiles[i];

        memcpy(to->name, from->name, sizeof(to->name));
        to->achievements = from->achievements;
        to->wins = from->wins;
        to->losses = from->losses;
        memcpy(to->records, from->records, sizeof(from->records));
        memcpy(to->stats, from->stats, sizeof(to->stats));
        memcpy(to->details, from->details, sizeof(to->details));
    }
    for (i = 0; i < PAD_MAX_CONTROLLERS; i++) {
        profiles_pick(i, old->picked[i]);
    }
    return TRUE;
}

static void loadBinders(const FirstBinders* first, const OldBinders* later) {
    int i;
    int k;
    int kind;

    for (i = 0; i < OLD_PROFILES; i++) {
        if (later != NULL) {
            const OldBinder* old = &later->binders[i];

            for (k = 0; k < OLD_ALL_CARDS; k++) {
                if (isSet(old->cards, k, 0)) {
                    addToBinder(i, k % OLD_CARDS, k / OLD_CARDS);
                }
            }
            cardBinder_setRecord(i, old->wins, old->losses);
        } else if (first != NULL) {
            const FirstBinder* old = &first->binders[i];

            for (k = 0; k < OLD_CARDS; k++) {
                for (kind = CARD_NORMAL; kind <= CARD_FOIL; kind++) {
                    if (isSet(kind == CARD_FOIL ? old->foils : old->cards, k, 0)) {
                        addToBinder(i, k, kind);
                    }
                }
            }
            cardBinder_setRecord(i, old->wins, old->losses);
        }
    }
}

static void loadClubs(const OldClubs* old, const OldCopies* more) {
    ClubSave club;
    int i;
    int k;

    for (i = 0; old != NULL && i < OLD_PROFILES; i++) {
        const OldClub* from = &old->clubs[i];

        club.dust = from->dust;
        club.packs = from->packs;
        club.isStarted = from->isStarted;
        club.hasTeam = from->hasTeam;
        memcpy(club.order, from->order, sizeof(club.order));
        for (k = 0; k < TEAM_CARDS; k++) {
            club.players[k].number = cardBox_findNewNumber(from->players[k].number);
            club.players[k].kind = from->players[k].kind;
        }
        ultimateTeam_setClub(i, &club);
        for (k = 0; k < OLD_ALL_CARDS; k++) {
            int copies = isSet(from->cards, k, 0);

            if (more != NULL) {
                copies += 2 * isSet(more->digits[i][0], k, 0) + 4 * isSet(more->digits[i][1], k, 0);
            }
            if (copies != 0) {
                ultimateTeam_setCopies(i, cardBox_findNewNumber(k % OLD_CARDS), (CARD_KIND)(k / OLD_CARDS), copies);
            }
        }
    }
}

static void loadCardStats(const OldCardStats* old) {
    int i;
    int k;

    if (old->head.magic != 'CDST' || old->head.crc != mcardCrc16((u8*)old->stats, sizeof(old->stats))) {
        return;
    }
    for (i = 0; i < OLD_PROFILES; i++) {
        for (k = 0; k < OLD_RECENT_CARDS; k++) {
            CardStats stats = old->stats[i][k];

            if (stats.card != 0 && stats.card <= OLD_ALL_CARDS) {
                int place =
                    (stats.card - 1) / OLD_CARDS * CARD_COUNT + cardBox_findNewNumber((stats.card - 1) % OLD_CARDS);

                stats.card = place + 1;
                cardStats_getAll(i)[place] = stats;
            }
        }
    }
}

void oldSave_load(u8* padding) {
    if (loadProfiles(padding)) {
        loadBinders(find(padding, 0x2500, 'BIND', sizeof(FirstBinders)),
                    find(padding, 0x0E00, 'BND2', sizeof(OldBinders)));
        loadClubs(find(padding, 0x2600, 'CLB2', sizeof(OldClubs)), find(padding, 0x3100, 'CPYS', sizeof(OldCopies)));
        loadCardStats((OldCardStats*)&padding[0xAB80]);
    }
}

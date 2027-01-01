#include "main/mods/profile_pack.h"
#include "main/mods/card_binder.h"
#include "main/mods/card_stats.h"
#include "main/mods/ultimate_team.h"
#include "string.h"

#define PACK_VERSION 1

typedef struct PackHead {
    u16 version;
    u16 careerBytes; // that follow, and after them the Ultimate Team
} PackHead;

// A number is written as its length and then its bits. The lengths up to 14 take 4 bits.
#define LENGTH_BITS 4
#define LONG_NUMBER 15 // then all 32 bits follow

#define NAME_BITS 8
#define COPIES_BITS 3
#define STATS_NUMBERS (sizeof(CareerStats) / sizeof(u16))
#define DETAILS_NUMBERS ((sizeof(CareerDetails) - OFFSET_OF(CareerDetails, topHitSpeed)) / sizeof(u16))

typedef struct BitStream {
    u8* bytes;
    int bit;
    int end;
    BOOL isReading;
} BitStream;

// Each of these reads or writes, so that both ways can't differ.

static void passBits(BitStream* stream, u32* value, int count);
static int passInt(BitStream* stream, int value);
static BOOL passFlag(BitStream* stream, BOOL flag);
static BOOL isEmpty(const void* bytes, int size);

static void passShorts(BitStream* stream, u16* values, int count) {
    int i;

    for (i = 0; i < count; i++) {
        values[i] = passInt(stream, values[i]);
    }
}

// TRUE: its numbers follow. What is read starts out as 0.
static BOOL passIsUsed(BitStream* stream, const void* bytes, int size) {
    return passFlag(stream, !stream->isReading && !isEmpty(bytes, size));
}

static void passCharacter(BitStream* stream, CareerStats* stats, CareerDetails* details) {
    if (passIsUsed(stream, stats, sizeof(*stats))) {
        passShorts(stream, (u16*)stats, STATS_NUMBERS);
    }
    if (passIsUsed(stream, details, sizeof(*details))) {
        details->totalHitSpeed = passInt(stream, details->totalHitSpeed);
        passShorts(stream, &details->topHitSpeed, DETAILS_NUMBERS);
    }
}

static void passCareer(BitStream* stream, Profile* profile) {
    int i;

    for (i = 0; i < PROFILE_NAME_LENGTH; i++) {
        u32 letter = (u8)profile->name[i];

        passBits(stream, &letter, NAME_BITS);
        profile->name[i] = letter;
        if (letter == 0) {
            break;
        }
    }
    passBits(stream, &profile->achievements, 32);
    passShorts(stream, &profile->wins, 1);
    passShorts(stream, &profile->losses, 1);
    passShorts(stream, (u16*)profile->records, sizeof(profile->records) / sizeof(u16));
    for (i = 0; i < NUM_CHOOSABLE_CHARACTERS; i++) {
        passCharacter(stream, &profile->stats[i], &profile->details[i]);
    }
}

static void passCardStats(BitStream* stream, CardStats* card) {
    card->games = passInt(stream, card->games);
    card->homeRuns = passInt(stream, card->homeRuns);
    card->atBats = passInt(stream, card->atBats);
    card->hits = passInt(stream, card->hits);
    card->runsBattedIn = passInt(stream, card->runsBattedIn);
    card->outsPitched = passInt(stream, card->outsPitched);
    card->strikeouts = passInt(stream, card->strikeouts);
    card->earnedRuns = passInt(stream, card->earnedRuns);
}

static void passCard(BitStream* stream, int profile, int number, CARD_KIND kind) {
    u32 copies = ultimateTeam_getCopies(profile, number, kind);
    BOOL isPulled = cardBinder_has(profile, number, kind);
    CardStats* stats = &cardStats_getAll(profile)[kind * CARD_COUNT + number];
    BOOL hasStats = !isEmpty(stats, sizeof(*stats));

    if (!passFlag(stream, copies != 0 || isPulled || hasStats)) {
        return;
    }
    passBits(stream, &copies, COPIES_BITS);
    isPulled = passFlag(stream, isPulled);
    hasStats = passFlag(stream, hasStats);
    if (stream->isReading) {
        Card card;

        card.number = number;
        card.kind = kind;
        ultimateTeam_setCopies(profile, number, kind, copies);
        if (isPulled) {
            cardBinder_add(profile, &card);
        }
    }
    if (hasStats) {
        stats->card = kind * CARD_COUNT + number + 1;
        passCardStats(stream, stats);
    }
}

// Later versions can have more cards, after the others.
static void passUltimateTeam(BitStream* stream, int profile) {
    ClubSave club;
    int cardCount = passInt(stream, CARD_COUNT);
    int wins;
    int losses;
    int kind;
    int i;

    memset(&club, 0, sizeof(club));
    if (cardCount > CARD_COUNT) {
        stream->bit = stream->end + 1;
        return;
    }
    if (!stream->isReading) {
        ultimateTeam_getClub(profile, &club);
    }
    wins = passInt(stream, cardBinder_getWins(profile));
    losses = passInt(stream, cardBinder_getLosses(profile));
    club.dust = passInt(stream, club.dust);
    club.packs = passInt(stream, club.packs);
    club.isStarted = passFlag(stream, club.isStarted);
    club.hasTeam = passFlag(stream, club.hasTeam);
    if (club.hasTeam) {
        for (i = 0; i < PLAYERS_PER_TEAM; i++) {
            club.order[i] = passInt(stream, club.order[i]);
        }
        for (i = 0; i < TEAM_CARDS; i++) {
            club.players[i].number = passInt(stream, club.players[i].number);
            club.players[i].kind = passInt(stream, club.players[i].kind);
        }
    }
    if (stream->isReading) {
        cardBinder_setRecord(profile, wins, losses);
    }
    for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
        for (i = 0; i < cardCount; i++) {
            passCard(stream, profile, i, (CARD_KIND)kind);
        }
    }
    // v1.4.0 and older end here. Reading past the end gives 0, and those versions don't look at what follows.
    club.topPacks = passInt(stream, club.topPacks);
    // And v1.5.0 here
    for (i = 0; i < cardCount; i++) {
        BOOL hasOtherHand = ultimateTeam_hasOtherHand(profile, i);

        if (passFlag(stream, hasOtherHand) != hasOtherHand) {
            ultimateTeam_switchHand(profile, i);
        }
    }
    if (stream->isReading) {
        ultimateTeam_setClub(profile, &club);
    }
}

static void start(BitStream* stream, const u8* bytes, int size, BOOL isReading) {
    stream->bytes = (u8*)bytes;
    stream->bit = 0;
    stream->end = size * 8;
    stream->isReading = isReading;
}

static BOOL isWhole(const BitStream* stream) {
    return stream->bit <= stream->end;
}

static int countBytes(const BitStream* stream) {
    return (stream->bit + 7) / 8;
}

// Returns where the career ends, or 0.
static int writeCareer(const Profile* profile, u8* bytes, int size) {
    PackHead* head = (PackHead*)bytes;
    BitStream stream;

    memset(bytes, 0, size);
    start(&stream, bytes + sizeof(*head), size - sizeof(*head), FALSE);
    passCareer(&stream, (Profile*)profile);
    if (!isWhole(&stream)) {
        return 0;
    }
    head->version = PACK_VERSION;
    head->careerBytes = countBytes(&stream);
    return sizeof(*head) + head->careerBytes;
}

int profilePack_write(int profile, u8* bytes, int size) {
    int careerEnd = writeCareer(&profiles[profile], bytes, size);
    BitStream stream;

    if (careerEnd == 0) {
        return 0;
    }
    start(&stream, bytes + careerEnd, size - careerEnd, FALSE);
    passUltimateTeam(&stream, profile);
    return isWhole(&stream) ? careerEnd + countBytes(&stream) : 0;
}

BOOL profilePack_readCareer(Profile* profile, const u8* bytes, int size) {
    const PackHead* head = (PackHead*)bytes;
    BitStream stream;

    memset(profile, 0, sizeof(*profile));
    if (size < sizeof(*head) || head->version != PACK_VERSION || sizeof(*head) + head->careerBytes > size) {
        return FALSE;
    }
    start(&stream, bytes + sizeof(*head), head->careerBytes, TRUE);
    passCareer(&stream, profile);
    return isWhole(&stream);
}

BOOL profilePack_read(int profile, const u8* bytes, int size) {
    const PackHead* head = (PackHead*)bytes;
    BitStream stream;

    cardBinder_erase(profile);
    ultimateTeam_erase(profile);
    cardStats_erase(profile);
    if (!profilePack_readCareer(&profiles[profile], bytes, size)) {
        memset(&profiles[profile], 0, sizeof(profiles[profile]));
        return FALSE;
    }
    start(&stream, bytes + sizeof(*head) + head->careerBytes, size - sizeof(*head) - head->careerBytes, TRUE);
    passUltimateTeam(&stream, profile);
    return TRUE;
}

int profilePack_writeCareer(const Profile* profile, const u8* old, int oldSize, u8* bytes, int size) {
    const PackHead* oldHead = (PackHead*)old;
    int careerEnd = writeCareer(profile, bytes, size);
    int rest = oldSize == 0 ? 0 : oldSize - sizeof(*oldHead) - oldHead->careerBytes;

    if (careerEnd == 0 || careerEnd + rest > size) {
        return 0;
    }
    if (rest != 0) {
        memcpy(bytes + careerEnd, old + oldSize - rest, rest);
    }
    return careerEnd + rest;
}

// ---- Single numbers ----
//
// They come last so that the compiler doesn't put a copy of them wherever they are used.

static void passBits(BitStream* stream, u32* value, int count) {
    u32 read = 0;
    int i;

    if (stream->bit + count > stream->end) {
        stream->bit = stream->end + 1; // it stays too long
        *value = stream->isReading ? 0 : *value;
        return;
    }
    for (i = count - 1; i >= 0; i--, stream->bit++) {
        u8* byte = &stream->bytes[stream->bit >> 3];
        int shift = 7 - (stream->bit & 7);

        if (stream->isReading) {
            read = read << 1 | (*byte >> shift & 1);
        } else {
            *byte |= (*value >> i & 1) << shift;
        }
    }
    if (stream->isReading) {
        *value = read;
    }
}

static int passInt(BitStream* stream, int value) {
    u32 number = value;
    u32 length = 0;

    if (!stream->isReading) {
        while (length < LONG_NUMBER && number >> length != 0) {
            length++;
        }
    }
    passBits(stream, &length, LENGTH_BITS);
    passBits(stream, &number, length == LONG_NUMBER ? 32 : length);
    return number;
}

static BOOL passFlag(BitStream* stream, BOOL flag) {
    u32 bit = flag != 0;

    passBits(stream, &bit, 1);
    return bit;
}

static BOOL isEmpty(const void* bytes, int size) {
    int i;

    for (i = 0; i < size; i++) {
        if (((const u8*)bytes)[i] != 0) {
            return FALSE;
        }
    }
    return TRUE;
}

#include "main/mods/car_horn.h"
#include "main/sound/sound.h"
#include "musyx/musyx_priv.h"

// MusyX can play samples that a program makes itself, over and over from a buffer. This one is there already, so the update only
// watches how far it has come, and ends it after the first time. The code has to stay loaded, so it isn't with the park's.

#define HORN_RATE 12000

u32 sndStreamAllocEx(u8 prio, void* buffer, u32 samples, u32 frq, u8 vol, u8 pan, u8 span, u8 auxa, u8 auxb, u8 studio, u32 flags,
                     SND_STREAM_UPDATE_CALLBACK updateFunction, u32 user, SNDADPCMinfo* adpcmInfo);

static s16 hornSamples[] ATTRIBUTE_ALIGN(32) = {
#include "main/mods/car_horn.inc"
};

#define HORN_LENGTH ARRAY_COUNT(hornSamples)
#define HORN_SILENCE 1440 // at its end, make_horn.py
#define NO_STREAM 0xFFFFFFFF

static u32 hornStream = NO_STREAM;
static u32 hornPlayed;

// Called while it sounds, with how much has been played since the last time, in up to two parts. No buffer: its voice was taken.
static s32 updateHorn(void* first, u32 firstLength, void* second, u32 secondLength, void* user) {
    u32 stream = hornStream;

    hornPlayed += firstLength + secondLength;
    if ((first == NULL || hornPlayed >= HORN_LENGTH - HORN_SILENCE) && stream != NO_STREAM) {
        hornStream = NO_STREAM;
        sndStreamFree(stream);
        return 0;
    }
    return firstLength + secondLength;
}

void carHorn_play(int volume, int pan) {
    if (hornStream != NO_STREAM) {
        return;
    }
    hornPlayed = 0;
    hornStream = sndStreamAllocEx(100, hornSamples, HORN_LENGTH, HORN_RATE, volume, pan, 0, 0, 0, 0, 0, updateHorn, 0, NULL);
}

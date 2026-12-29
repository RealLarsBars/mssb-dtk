#include "main/mods/own_music.h"

typedef struct OwnTrack {
    u32 start; // in aaaa.dat
    u32 size;
} OwnTrack;

// tools/mods/pack_code.py finds the table by its first words, and fills in where the songs are.
#define OWN_TRACK_MARK 0x4E510000
#define UNPACKED(track) { OWN_TRACK_MARK + (track), 0 }
static OwnTrack ownTracks[OWN_TRACK_COUNT] = {
    UNPACKED(OWN_TRACK_STRETCH),
    UNPACKED(OWN_TRACK_RALLY_CLIMB),
    UNPACKED(OWN_TRACK_RALLY_CLAP),
    UNPACKED(OWN_TRACK_MOUNTAIN_KING),
    UNPACKED(OWN_TRACK_WILLIAM_TELL),
    UNPACKED(OWN_TRACK_CAN_CAN),
    UNPACKED(OWN_TRACK_FIRST_CALL),
    UNPACKED(OWN_TRACK_CAMPTOWN),
    UNPACKED(OWN_TRACK_SAINTS),
    UNPACKED(OWN_TRACK_CUCARACHA),
    UNPACKED(OWN_TRACK_YANKEE_DOODLE),
    UNPACKED(OWN_TRACK_TOREADOR),
    UNPACKED(OWN_TRACK_ENTERTAINER),
    UNPACKED(OWN_TRACK_FUNERAL_MARCH),
    UNPACKED(OWN_TRACK_THREE_BLIND_MICE),
    UNPACKED(OWN_TRACK_WEASEL),
};

static const char discFileName[] = "aaaa.dat";
static const char* discFile = discFileName;

static JukeboxTrack ownNode;

BOOL ownMusic_isPacked(void) {
    return ownTracks[0].size != 0;
}

void ownMusic_load(int track) {
    jukeboxSetMode(JUKEBOX_MODE_STOP_AT_END);
    if (jukeboxQueueTrack((char**)&discFile, &ownNode, 0, NULL, TRUE) == JUKEBOX_RESULT_OK) {
        ownNode.fileInfo.startAddr += ownTracks[track].start;
        ownNode.fileInfo.length = ownTracks[track].size;
    }
}

BOOL ownMusic_isLoaded(void) {
    return jukeboxGetCurrent() == &ownNode;
}

BOOL ownMusic_isPlaying(void) {
    return ownMusic_isLoaded() && jukeboxGetState() == JUKEBOX_STATE_PLAYING;
}

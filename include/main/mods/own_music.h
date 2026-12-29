#ifndef __MODS_OWN_MUSIC_H_
#define __MODS_OWN_MUSIC_H_

#include "main/sound/jukebox.h"
#include "mssbTypes.h"

// Songs that tools/mods/music records and tools/mods/pack_code.py puts on the disc. They stream like the stadium music, so
// only one of the two plays at a time. In a match, play them with queueStreamCommand (game/sound/m_sound.h).

// The order of TRACKS in tools/mods/music/make_music.py
typedef enum _OWN_TRACK {
    OWN_TRACK_STRETCH,
    // Rallies
    OWN_TRACK_RALLY_CLIMB,
    OWN_TRACK_RALLY_CLAP,
    OWN_TRACK_MOUNTAIN_KING,
    OWN_TRACK_WILLIAM_TELL,
    OWN_TRACK_CAN_CAN,
    OWN_TRACK_FIRST_CALL,
    // New batters
    OWN_TRACK_CAMPTOWN,
    OWN_TRACK_SAINTS,
    OWN_TRACK_CUCARACHA,
    OWN_TRACK_YANKEE_DOODLE,
    OWN_TRACK_TOREADOR,
    OWN_TRACK_ENTERTAINER,
    // Strikeouts
    OWN_TRACK_FUNERAL_MARCH,
    OWN_TRACK_THREE_BLIND_MICE,
    OWN_TRACK_WEASEL,
    OWN_TRACK_COUNT
} OWN_TRACK;

// Go on from the game's own stream IDs.
#define OWN_STREAM_FIRST 32
#define OWN_STREAM(track) (OWN_STREAM_FIRST + (track))

// FALSE in a build without the songs.
BOOL ownMusic_isPacked(void);

// Puts a song in the jukebox, which has to be empty. It plays once.
void ownMusic_load(int track);

// Whether the jukebox has one of the songs, and whether it can be heard now.
BOOL ownMusic_isLoaded(void);
BOOL ownMusic_isPlaying(void);

#endif // !__MODS_OWN_MUSIC_H_

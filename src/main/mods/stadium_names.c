#include "main/mods/stadium_names.h"
#include "main/mods/new_parks.h"

typedef struct StadiumName {
    s8 stadium;
    const char* name;
} StadiumName;

static const StadiumName stadiums[] = {
    { STADIUM_RANDOM, "Random Stadium" },
    { STADIUM_ID_MARIO_STADIUM, "Mario Stadium" },
    { STADIUM_ID_PEACH_GARDEN, "Peach Garden" },
    { STADIUM_ID_WARIO_PALACE, "Wario Palace" },
    { STADIUM_ID_YOHSI_PARK, "Yoshi Park" },
    { STADIUM_ID_DK_JUNGLE, "DK Jungle" },
    { STADIUM_ID_BOWSERS_CASTLE, "Bowser's Castle" },
    { STADIUM_PIANTA_PINTHOUSE, "Pianta Pinthouse" },
    { STADIUM_HAMMER_TOOLSHED, "Hammer Bros Toolshed" },
    { STADIUM_LUIGIS_MANSION, "Luigi's Mansion" },
    { STADIUM_TOADSWORTHS_BALLYARD, "Toadsworth's Ballyard" },
    { STADIUM_DRY_BONES_BONEYARD, "Dry Bones Boneyard" },
};

static int find(int stadium) {
    int i;

    for (i = 0; i < ARRAY_COUNT(stadiums); i++) {
        if (stadiums[i].stadium == stadium) {
            return i;
        }
    }
    return 0;
}

const char* stadiumNames_get(int stadium) {
    return stadiums[find(stadium)].name;
}

int stadiumNames_getNext(int stadium, int direction) {
    return stadiums[(find(stadium) + ARRAY_COUNT(stadiums) + direction) % ARRAY_COUNT(stadiums)].stadium;
}

#include "main/mods/new_parks.h"
#include "game/match_setup/match_loading.h"
#include "main/file/assets.h"
#include "main/file/character_files.h"
#include "main/file/disk_read.h"
#include "main/mods/mod_settings.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"

// The parks are in the order of their numbers.
typedef enum _OWN_FILE {
    OWN_FILE_MENU_PICTURES, // the game's own, with those of the new parks in place of some of them
    OWN_FILE_PIANTA_PINTHOUSE,
    OWN_FILE_HAMMER_TOOLSHED,
    OWN_FILE_LUIGIS_MANSION,
    OWN_FILE_TOADSWORTHS_BALLYARD,
    OWN_FILE_DRY_BONES_BONEYARD,
    OWN_FILE_CARDS,
    OWN_FILE_DUGOUT_PLAYERS,
    OWN_FILE_CARDS_PART, // the part of it to load, which newParks_getCards fills in
    OWN_FILE_COUNT
} OWN_FILE;

// tools/mods/pack_code.py finds these by their third word, and fills in the sizes and the places on the disc.
#define OWN_FILE_MARK 0x4E500000
static MatchFileDescriptor ownFiles[OWN_FILE_COUNT] = {
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_MENU_PICTURES, 0 },
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_PIANTA_PINTHOUSE, 0 },
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_HAMMER_TOOLSHED, 0 },
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_LUIGIS_MANSION, 0 },
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_TOADSWORTHS_BALLYARD, 0 },
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_DRY_BONES_BONEYARD, 0 },
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_CARDS, 0 },
    { 0x0000040B, 0, OWN_FILE_MARK + OWN_FILE_DUGOUT_PLAYERS, 0 },
};

static const MatchFileDescriptor menuPictures = { ASSET_TEX_SKY_AND_STADIUM_BACKGROUND_PANORAMAS };

static int chosenPark; // 0: none
static int chosenLook;

void newParks_choose(int stadium) {
    if (stadium > STADIUM_ID_TOY_FIELD + NEW_PARK_COUNT) {
        stadium = STADIUM_ID_MARIO_STADIUM; // a park that an older version had, from an unfinished game
    }
    if (stadium > STADIUM_ID_TOY_FIELD) {
        chosenPark = stadium;
        g_d_GameSettings.StadiumID = STADIUM_ID_MARIO_STADIUM;
    } else {
        chosenPark = 0;
        g_d_GameSettings.StadiumID = stadium;
    }
    chosenLook = modSettings[MOD_STADIUM_LOOK];
    if (chosenLook == MOD_STADIUM_LOOK_RANDOM) {
        chosenLook = randRangeInclusive(STADIUM_LOOK_ORIGINAL, STADIUM_LOOK_COUNT - 1);
    }
    // The night version is the one that Bob-omb Derby uses.
    g_d_GameSettings.miniGameStadiumIndicator = stadium == STADIUM_ID_MARIO_STADIUM && chosenLook == STADIUM_LOOK_NIGHT;
}

int newParks_getLook(void) {
    if (g_d_GameSettings.GameModeSelected != GAME_TYPE_EXHIBITION_GAME || g_d_GameSettings.miniGameStadiumIndicator != 0 ||
        g_d_GameSettings.StadiumID == STADIUM_ID_TOY_FIELD || newParks_isIn(STADIUM_LUIGIS_MANSION)) { // it is always night there
        return STADIUM_LOOK_ORIGINAL;
    }
    return chosenLook;
}

// The other modes set Mario Stadium themselves.
int newParks_getStadium(void) {
    if (chosenPark != 0 && g_d_GameSettings.GameModeSelected == GAME_TYPE_EXHIBITION_GAME &&
        g_d_GameSettings.StadiumID == STADIUM_ID_MARIO_STADIUM && g_d_GameSettings.miniGameStadiumIndicator == 0) {
        return chosenPark;
    }
    return g_d_GameSettings.StadiumID;
}

BOOL newParks_isIn(int park) {
    return newParks_getStadium() == park;
}

void* newParks_getFile(void* record) {
    if (((AssetLoadInstructions*)record)->diskLocation == ((AssetLoadInstructions*)&menuPictures)->diskLocation) {
        return &ownFiles[OWN_FILE_MENU_PICTURES];
    }
    if (record == &StadiumFiles[STADIUM_ID_MARIO_STADIUM] && newParks_getStadium() > STADIUM_ID_TOY_FIELD) {
        return &ownFiles[OWN_FILE_PIANTA_PINTHOUSE + newParks_getStadium() - STADIUM_PIANTA_PINTHOUSE];
    }
    return record;
}

void* newParks_getCards(u32 offset, u32 size) {
    MatchFileDescriptor* part = &ownFiles[OWN_FILE_CARDS_PART];

    part->_0 = ownFiles[OWN_FILE_CARDS]._0;
    part->flagsAndSize = size;
    part->diskLocation = ownFiles[OWN_FILE_CARDS].diskLocation + offset;
    part->_C = size;
    return part;
}

void* newParks_getDugoutPlayers(void) {
    return &ownFiles[OWN_FILE_DUGOUT_PLAYERS];
}

BOOL newParks_isOwnFile(const void* record) {
    return record >= ownFiles && record < ownFiles + OWN_FILE_COUNT;
}

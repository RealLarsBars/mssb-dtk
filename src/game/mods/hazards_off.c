#include "game/mods/hazards_off.h"
#include "game/mods/match_mods.h"
#include "game/stadium/sta_c2.h"
#include "game/stadium/sta_c5.h"
#include "game/stadium/stadium_framework.h"
#include "main/team_management/character_tables.h"
#include "main/mods/mod_settings.h"

// Peach Garden's object types from here on are the fountain (GARDEN_BLOCK_FOUNTAIN). The ones before it are the blocks with
// their shadows and pieces.
#define GARDEN_FIRST_SCENERY_TYPE 6

BOOL mods_areHazardsOff(void) {
    return MOD_ON(MOD_HAZARDS) && mods_isMatch();
}

static BOOL isHazard(const StadiumObject* object) {
    switch (g_d_GameSettings.StadiumID) {
    case STADIUM_ID_WARIO_PALACE:
        return object->type < PALACE_OBJ_TREE || object->onHit != NULL;
    case STADIUM_ID_PEACH_GARDEN:
        return object->type < GARDEN_FIRST_SCENERY_TYPE;
    case STADIUM_ID_DK_JUNGLE:
        return object->type <= DK_OBJ_KLAPTRAP;
    case STADIUM_ID_BOWSERS_CASTLE: // the fireballs have no onHit
    case STADIUM_ID_YOHSI_PARK:
        return object->onHit != NULL || object->shadowEnabled;
    default:
        return FALSE;
    }
}

void mods_removeHazards(void) {
    int i;

    if (!mods_areHazardsOff() || g_d_GameSettings.StadiumID == STADIUM_ID_MARIO_STADIUM) {
        return;
    }
    for (i = 0; i < stadiumObjectCollision.objectCount; i++) {
        StadiumObject* object = &stadiumObjectCollision.objects[i];

        if (isHazard(object)) {
            object->isVisible = FALSE;
            object->hasCollision = FALSE;
            object->shadowEnabled = FALSE;
            object->update = NULL;
            object->onHit = NULL;
        }
    }
    stadiumObjectCollision.boundingBoxCount = 0;
}

#include "menus/mods_menu/season_move.h"
#include "main/mods/menu_frame.h"
#include "main/mods/profiles.h"
#include "menus/mods_menu/profile_merge.h"
#include "string.h"

static SeasonSave inSlotA ATTRIBUTE_ALIGN(32); // no season: the magic is 0
static SeasonSave inSlotB ATTRIBUTE_ALIGN(32);
static SeasonSave moved ATTRIBUTE_ALIGN(32);

static BOOL exists(const SeasonSave* save) {
    return save->magic == SEASON_MAGIC && save->season.rules.teamCount != 0;
}

void seasonMove_readSlotA(void) {
    if (season_write((u8*)&inSlotA, sizeof(inSlotA)) == 0) {
        memset(&inSlotA, 0, sizeof(inSlotA));
    }
}

void seasonMove_readSlotB(const u8* bytes, int size) {
    season_copySave(&inSlotB, bytes, size);
}

SEASON_MOVE seasonMove_find(void) {
    const Season* a = &inSlotA.season;
    const Season* b = &inSlotB.season;

    if (!exists(&inSlotB)) {
        return exists(&inSlotA) ? SEASON_MOVE_TO_SLOT_B : SEASON_MOVE_NONE;
    }
    if (!exists(&inSlotA)) {
        return SEASON_MOVE_TO_SLOT_A;
    }
    if (a->id == b->id && a->id != 0) {
        return a->moves < b->moves   ? SEASON_MOVE_CLEAR_SLOT_A
               : a->moves > b->moves ? SEASON_MOVE_CLEAR_SLOT_B
                                     : SEASON_MOVE_SAME;
    }
    // A season that is over makes room.
    if (b->isRewarded) {
        return SEASON_MOVE_TO_SLOT_B;
    }
    return a->isRewarded ? SEASON_MOVE_TO_SLOT_A : SEASON_MOVE_TWO_SEASONS;
}

BOOL seasonMove_isReplacing(void) {
    return exists(&inSlotA) && exists(&inSlotB);
}

static BOOL isFromSlotB(void) {
    SEASON_MOVE move = seasonMove_find();

    return move == SEASON_MOVE_TO_SLOT_A || move == SEASON_MOVE_CLEAR_SLOT_A;
}

static const Season* getShown(void) {
    return isFromSlotB() ? &inSlotB.season : &inSlotA.season;
}

BOOL seasonMove_getPerson(int team, const char** name, int* target) {
    const Season* season = getShown();

    if (team >= season->rules.teamCount || season->teams[team].owner == 0) {
        return FALSE;
    }
    *name = season->teams[team].name;
    *target = profileMerge_findSame(season->teams[team].owner - 1, isFromSlotB());
    return TRUE;
}

// Each card keeps the history of the seasons that ended on it.
static void keepHistory(SeasonSave* save, const SeasonSave* onCard) {
    SeasonStats finals[SEASON_MOST_FINAL_STATS];

    memcpy(finals, save->extras.finals, sizeof(finals));
    save->extras = onCard->extras;
    memcpy(save->extras.finals, finals, sizeof(finals));
}

int seasonMove_prepare(u8* bytes) {
    int i;

    moved = isFromSlotB() ? inSlotB : inSlotA;
    keepHistory(&moved, isFromSlotB() ? &inSlotA : &inSlotB);
    for (i = 0; i < moved.season.rules.teamCount; i++) {
        const char* name;
        int target;

        // Somebody without a profile there goes on as a guest.
        if (seasonMove_getPerson(i, &name, &target)) {
            moved.season.teams[i].owner = target + 1;
        }
    }
    moved.season.moves++;
    if (bytes != NULL) {
        memcpy(bytes, &moved, sizeof(moved));
    }
    return sizeof(moved);
}

void seasonMove_putInGame(void) {
    seasonMove_prepare(NULL);
    memset(&seasonMatch, 0, sizeof(seasonMatch));
    season_read((u8*)&moved, sizeof(moved));
    season_noteChange();
}

int seasonMove_clearSlotB(u8* bytes) {
    memset(&moved, 0, sizeof(moved));
    keepHistory(&moved, &inSlotB);
    if (moved.extras.pastSeasons == 0) {
        return 0;
    }
    moved.magic = SEASON_MAGIC;
    memcpy(bytes, &moved, sizeof(moved));
    return sizeof(moved);
}

void seasonMove_clearGame(void) {
    memset(&moved, 0, sizeof(moved));
    keepHistory(&moved, &inSlotA);
    seasonStore_put(&moved.season);
    seasonStore_putExtras(&moved.extras);
    memset(&seasonMatch, 0, sizeof(seasonMatch));
    season_noteChange();
}

void seasonMove_undo(void) {
    seasonMove_clearGame();
    if (exists(&inSlotA)) {
        season_read((u8*)&inSlotA, sizeof(inSlotA));
    }
}

void seasonMove_write(char* text) {
    const Season* season = getShown();

    if (seasonMove_find() == SEASON_MOVE_NONE) {
        strcpy(text, "NO SEASON");
        return;
    }
    text = menuFrame_append(menuFrame_writeNumber(text, season->rules.teamCount), " teams, ");
    if (season->isRewarded) {
        menuFrame_append(text, "over");
    } else if (season->isInPlayoffs) {
        menuFrame_append(text, "playoffs");
    } else {
        menuFrame_writeNumber(menuFrame_append(text, "day "), season->day + 1);
    }
}

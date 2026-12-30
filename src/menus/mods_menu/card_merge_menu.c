#include "menus/mods_menu/card_merge_menu.h"
#include "Dolphin/card.h"
#include "main/mcard/mcard.h"
#include "main/mcard/save.h"
#include "main/mods/card_sector.h"
#include "main/mods/menu_frame.h"
#include "main/mods/mod_save.h"
#include "main/mods/old_save.h"
#include "main/mods/profile_pack.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/profile_merge.h"
#include "menus/mods_menu/season_move.h"
#include "string.h"

#define SLOT_A 0
#define SLOT_B 1
#define WORK_BYTES 0x18000 // more than a snapshot can take
#define PROBE_FRAMES 90
#define WATCH_FRAMES 30 // between two looks at whether a card is in Slot B
#define DONE_FRAMES 30  // so that a message can be read

#define ICON_TEAMS 30

#define WINDOW_X 60.0f
#define WINDOW_WIDTH 520.0f
#define TITLE_X (WINDOW_X + 22.0f)
#define TITLE_Y (MENU_PANEL_Y + 15.0f)
#define ROWS_Y (MENU_PANEL_Y + MENU_WINDOW_TOP)
#define SHARE_WINDOW_HEIGHT 176.0f
#define DONE_WINDOW_HEIGHT 190.0f
#define MOST_PITCH 38.0f
#define SHOWN_LINES 5
#define MORE_X 566.0f
#define NAME_X 86.0f
#define NAME_WIDTH 100.0f
#define ARROW_X 194.0f
#define PILL_X 250.0f
#define PILL_WIDTH 170.0f

// The people of a season, on the page that moves it
#define PEOPLE_NAME_X 126.0f
#define PEOPLE_ARROW_X 260.0f
#define PEOPLE_PILL_X 340.0f
#define RIGHT_X 554.0f
#define BUTTON_WIDTH 300.0f
#define BUTTON_Y 254.0f
#define SHARE_ROW PROFILE_COUNT // the button

typedef enum PAGE_STEP {
    PAGE_STEP_WATCH, // the page isn't open, and the card may come and go
    PAGE_STEP_READ,
    PAGE_STEP_READ_OWN, // the snapshots in Slot A, if the card in Slot B is the main card
    PAGE_STEP_CONFIRM,
    PAGE_STEP_STAMP,
    PAGE_STEP_ADD,  // to the main card in Slot B
    PAGE_STEP_SAVE, // waits for the save file in Slot A
    PAGE_STEP_GIVE,
    PAGE_STEP_MOVE, // the page of the season
    PAGE_STEP_WRITE_SEASON,
    PAGE_STEP_CLEAR_SEASON,
    PAGE_STEP_MESSAGE,
    PAGE_STEP_DONE,
} PAGE_STEP;

// What happens on the card, one after the other.
typedef enum CARD_STEP {
    CARD_STEP_FIND,
    CARD_STEP_MOUNT,
    CARD_STEP_CHECK,
    CARD_STEP_STORE,
} CARD_STEP;

typedef struct Message {
    const char* title;
    const char* text;
} Message;

extern const char saveFileName[];
extern u64 cardSerials[4];

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static const Message noCardMessage = {
    "No Card in Slot B",
    "To share games with another memory card, put it in Slot B.\nIn Nintendont, that's a second card file ending in B."
};
static const Message noFileMessage = { "No Save File", "The card in Slot B has no save file of this game." };
static const Message oldFileMessage = {
    "Old Save File", "The save in Slot B is from an older version of the mod.\nStart the game once with that card in Slot A."
};
static const Message noSpaceMessage = {
    "Save File Full", "The save file in Slot B has no room left\nto remember which games it has shared."
};
static const Message badCardInSlotAMessage = { "Card Error", "The card in Slot A couldn't be read.\nNothing has changed." };
static const Message notGivenToSlotAMessage = {
    "Slot A Not Finished", "The games are safe in Slot B, but Slot A didn't get the totals.\nShare again now to finish. No game counts twice."
};
static const Message badCardMessage = { "Card Error",
                                        "The card in Slot B couldn't be read or written.\nNothing has changed." };
static const Message notGivenMessage = {
    "Slot B Not Finished",
    "The games are safe in Slot A, but Slot B didn't get the totals.\nShare again now to finish. No game counts twice."
};
static const Message noMainMessage = {
    "No Card in Slot A", "To share games, both slots need a memory card\nwith a save file of this game."
};
static const Message notSavedMessage = { "Not Saved", "Slot A wasn't saved, so Slot B stays as it was." };
static const Message movedMessage = { "Season Moved", "Go on with it on the other card from now on." };
static const Message clearedMessage = { "All Done", "The old copy is gone. The season goes on on the other card." };
static const Message seasonNotSavedMessage = { "Not Saved", "Slot A wasn't saved, so the season stays in Slot B." };
static const Message leftInSlotAMessage = {
    "Slot A Not Finished", "The season is in Slot B now, but Slot A still has an old copy.\nCome back to this page to remove it."
};
static const Message leftInSlotBMessage = {
    "Slot B Not Finished", "The season is in Slot A now, but Slot B still has an old copy.\nCome back to this page to remove it."
};
static const Message readingMessage = { "Reading Slot B", "Looking for new games on the other memory card." };
static const Message checkMessages[] = {
    { "", "" },
    { "No Profiles", "The card in Slot B has no profiles yet.\nMake one on it first, and then it can share." },
    { "Same Card", "The card in Slot B is a copy of the one in Slot A,\nso there is nothing to share." },
    { "Shares with Another",
      "The card in Slot A already shares with a third card.\nPut that third card in Slot A instead." },
    { "Shares with Another", "The card in Slot B already shares with a third card,\nand it can only share with one." },
    { "Can't Share", "Both cards already share with other cards,\nso they can't share with each other." },
    { "Too Many Cards", "The card in Slot A already shares with 16 others." },
};

static PAGE_STEP page;
static const Message* message;
static int messageFrames;
static int row; // of the Share Games page
static int firstLine; // that it shows

static int watchFrames;
static BOOL isCardIn;          // it was read, or couldn't be
static const Message* problem; // why it can't share. NULL: it can, or it isn't read yet
static BOOL isReady;           // mergeLines is about this card
static u16 gamesBefore[PROFILE_COUNT];

static CARD_STEP cardStep;
static int probeFrames;
static BOOL hasOldFile;
static BOOL isUnreadable; // a profile of it
static BOOL isSeasonUnreadable;
static BOOL isSeasonPage; // the page that is open is the one of the season
static BOOL isMounted;
static u64 serial; // of the card that was read
static PAGE_STEP afterSave;
static int newSnapshot;
static BOOL isAlone; // it starts by itself

static SaveStore store;
static SaveImage theirImage ATTRIBUTE_ALIGN(32); // of the card in Slot B, like all of `their`
static Profile theirProfiles[PROFILE_COUNT];
static u8 theirObjects[PROFILE_COUNT][PROFILE_PACK_BYTES] ATTRIBUTE_ALIGN(32); // with their Ultimate Teams
static int theirSizes[PROFILE_COUNT];
static Snapshot snapshots[STORE_SNAPSHOTS]; // of the card that isn't the main card
static u8 work[WORK_BYTES] ATTRIBUTE_ALIGN(32);
static u8 snapshotRoom[WORK_BYTES] ATTRIBUTE_ALIGN(32);

static void show(const Message* newMessage) {
    message = newMessage;
    messageFrames = 0;
    page = PAGE_STEP_MESSAGE;
    playModsMenuSound(MENU_SFX_DENIED);
}

// ---- The card ----

// The card in Slot A only gets read here. The game saves it.
static int getSlot(void) {
    return page == PAGE_STEP_READ_OWN ? SLOT_A : SLOT_B;
}

static void startJob(PAGE_STEP job) {
    page = job;
    cardStep = CARD_STEP_FIND;
    probeFrames = 0;
}

static void endJob(void) {
    if (isMounted) {
        CARDUnmount(getSlot());
        isMounted = FALSE;
    }
}

static const Message* findMessage(s32 result) {
    switch (result) {
        case CARD_RESULT_NOCARD:
            return &noCardMessage;
        case CARD_RESULT_NOFILE:
            return hasOldFile ? &oldFileMessage : &noFileMessage;
        case CARD_RESULT_INSSPACE:
        case CARD_RESULT_NOENT:
            return &noSpaceMessage;
        default:
            return &badCardMessage;
    }
}

static void fail(s32 result) {
    if (cardStep == CARD_STEP_STORE) {
        CARDClose(&store.file);
    }
    endJob();
    if (page == PAGE_STEP_READ_OWN) {
        problem = &badCardInSlotAMessage;
        page = PAGE_STEP_WATCH;
    } else if (page == PAGE_STEP_READ) {
        problem = findMessage(result);
        isCardIn = result != CARD_RESULT_NOCARD;
        page = PAGE_STEP_WATCH;
    } else {
        show(page == PAGE_STEP_GIVE           ? &notGivenMessage
             : page == PAGE_STEP_CLEAR_SEASON ? &leftInSlotBMessage
                                              : findMessage(result));
    }
}

static s32 openSave(void) {
    CARDStat status;
    s32 result = CARDOpen(getSlot(), (char*)saveFileName, &store.file);

    hasOldFile = FALSE;
    if (result == CARD_RESULT_NOFILE) {
        hasOldFile = CARDOpen(getSlot(), OLD_SAVE_FILE, &store.file) == CARD_RESULT_READY;
        if (hasOldFile) {
            CARDClose(&store.file);
        }
        return result;
    }
    if (result == CARD_RESULT_READY) {
        cardStep = CARD_STEP_STORE; // the file is open
        result = CARDGetStatus(getSlot(), store.file.fileNo, &status);
        if (result == CARD_RESULT_READY && !saveStore_isWhole(&status)) {
            result = CARD_RESULT_NOFILE;
        }
    }
    return result;
}

static void takeObject(int object, const u8* bytes, int size) {
    if (object == STORE_SEASON) {
        if (page == PAGE_STEP_READ) {
            seasonMove_readSlotB(bytes, size);
            isSeasonUnreadable = size == 0; // moving one there would write over it
        }
        return;
    }
    if (object >= STORE_FIRST_SNAPSHOT) {
        profileMerge_unpackSnapshot(&snapshots[object - STORE_FIRST_SNAPSHOT], bytes, size);
    } else if (page == PAGE_STEP_READ && size != 0 && size <= PROFILE_PACK_BYTES &&
               profilePack_readCareer(&theirProfiles[object], bytes, size)) {
        memcpy(theirObjects[object], bytes, size);
        theirSizes[object] = size;
    } else if (page == PAGE_STEP_READ) {
        isUnreadable = TRUE; // sharing would write over it
    }
}

static int giveObject(int object, u8** bytes, int size) {
    if (page == PAGE_STEP_WRITE_SEASON && object == STORE_SEASON) {
        return seasonMove_prepare(*bytes);
    }
    if (page == PAGE_STEP_CLEAR_SEASON && object == STORE_SEASON) {
        return seasonMove_clearSlotB(*bytes);
    }
    if (object == STORE_SEASON || page == PAGE_STEP_WRITE_SEASON || page == PAGE_STEP_CLEAR_SEASON) {
        return STORE_KEEP;
    }
    if (object >= STORE_FIRST_SNAPSHOT) {
        if (profileMerge_isReversed()) {
            return STORE_KEEP;
        }
        return profileMerge_packSnapshot(&snapshots[object - STORE_FIRST_SNAPSHOT], *bytes, size);
    }
    if (!profiles_isUsed(&theirProfiles[object])) {
        return 0;
    }
    size = profilePack_writeCareer(&theirProfiles[object], theirObjects[object], theirSizes[object], *bytes,
                                   PROFILE_PACK_BYTES);
    return size != 0 ? size : STORE_KEEP;
}

static s32 startStore(void) {
    s32 result = openSave();
    CARDFileInfo file = store.file;

    if (result != CARD_RESULT_READY) {
        return result;
    }
    memset(&store, 0, sizeof(store));
    store.chan = getSlot();
    store.file = file;
    store.image = &theirImage;
    store.work = work;
    store.workBytes = sizeof(work);
    if (page != PAGE_STEP_READ && page != PAGE_STEP_READ_OWN) {
        store.give = giveObject;
        return saveStore_startWrite(&store, FALSE);
    }
    store.take = takeObject;
    memset(snapshots, 0, sizeof(snapshots));
    if (page == PAGE_STEP_READ_OWN) {
        store.image = (SaveImage*)snapshotRoom; // the game has its main part
    } else {
        memset(theirProfiles, 0, sizeof(theirProfiles));
        memset(theirSizes, 0, sizeof(theirSizes));
        seasonMove_readSlotB(NULL, 0);
        isUnreadable = isSeasonUnreadable = FALSE;
    }
    return saveStore_startRead(&store);
}

static s32 checkCard(void) {
    u64 now;
    s32 result = CARDGetSerialNo(getSlot(), &now);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    if (page == PAGE_STEP_READ) {
        serial = now;
    } else if (page == PAGE_STEP_READ_OWN ? !modSave_isOwnCard(now) : now != serial) {
        return CARD_RESULT_WRONGDEVICE; // it was swapped
    }
    return CARD_RESULT_READY;
}

// TRUE once the job is done. A failure shows a message instead.
static BOOL updateJob(void) {
    s32 result, sectorSize;

    if (cardStep == CARD_STEP_FIND) {
        if (cardSector_isWriting()) {
            return FALSE;
        }
        result = CARDProbeEx(getSlot(), NULL, &sectorSize);
        if (result == CARD_RESULT_BUSY && probeFrames++ < PROBE_FRAMES) {
            return FALSE;
        }
        if (result == CARD_RESULT_READY && sectorSize != CARD_SECTOR_BYTES) {
            result = CARD_RESULT_WRONGDEVICE;
        }
        if (result == CARD_RESULT_READY) {
            result = CARDMountAsync(getSlot(), (CARDMemoryCard*)mcardGetWorkArea(), NULL, NULL);
            isMounted = result >= 0;
        }
        cardStep = CARD_STEP_MOUNT;
        if (result < 0) {
            fail(result);
        }
        return FALSE;
    }
    if (cardStep == CARD_STEP_STORE) {
        result = saveStore_update(&store);
        if (result == CARD_RESULT_READY) {
            CARDClose(&store.file);
            endJob();
            return TRUE;
        }
    } else {
        result = CARDGetResultCode(getSlot());
        if (result == CARD_RESULT_READY && cardStep == CARD_STEP_MOUNT) {
            cardStep = CARD_STEP_CHECK;
            result = CARDCheckAsync(getSlot(), NULL);
        } else if (result == CARD_RESULT_READY) {
            result = checkCard();
            if (result == CARD_RESULT_READY) {
                result = startStore();
            }
        }
    }
    if (result < 0 && result != CARD_RESULT_BUSY) {
        fail(result);
    }
    return FALSE;
}

// ---- Before the page opens ----

typedef char ObjectsAreRoom[sizeof(theirObjects) >= MOD_SAVE_ROOM_BYTES ? 1 : -1];

u8* cardMerge_getRoom(void) {
    return theirObjects[0];
}

void cardMerge_start(void) {
    seasonMove_readSlotA();
    page = PAGE_STEP_WATCH;
    watchFrames = 0;
    isCardIn = FALSE;
    problem = NULL;
    isReady = FALSE;
}

void cardMerge_noteChange(void) {
    if (isReady) {
        MERGE_CHECK check = profileMerge_check(theirImage.padding, theirProfiles, snapshots);

        problem = isUnreadable ? &badCardMessage : check != MERGE_CHECK_OK ? &checkMessages[check] : NULL;
    }
}

static void updateRead(void) {
    if (!updateJob()) {
        return;
    }
    if (page == PAGE_STEP_READ) {
        isCardIn = TRUE;
        profileMerge_check(theirImage.padding, theirProfiles, snapshots);
        if (profileMerge_isReversed()) {
            startJob(PAGE_STEP_READ_OWN);
            return;
        }
    }
    page = PAGE_STEP_WATCH;
    isReady = TRUE;
    cardMerge_noteChange();
}

BOOL cardMerge_isReading(void) {
    return page == PAGE_STEP_READ || page == PAGE_STEP_READ_OWN;
}

static void readAgain(void) {
    seasonMove_readSlotA();
    isReady = FALSE;
    problem = NULL;
    startJob(PAGE_STEP_READ);
}

void cardMerge_watch(void) {
    s32 sectorSize;

    if (cardMerge_isReading()) {
        updateRead();
    } else if (!modSave_isPossible()) {
        problem = &noMainMessage;
    } else if (watchFrames-- <= 0) {
        watchFrames = WATCH_FRAMES;
        if (CARDProbeEx(SLOT_B, NULL, &sectorSize) == CARD_RESULT_NOCARD) {
            problem = &noCardMessage;
            isCardIn = FALSE;
            isReady = FALSE;
            seasonMove_readSlotB(NULL, 0);
        } else if (!isCardIn) {
            readAgain();
        }
    }
}

BOOL cardMerge_finish(void) {
    if (!cardMerge_isReading()) {
        return TRUE;
    }
    if (cardStep == CARD_STEP_FIND) {
        page = PAGE_STEP_WATCH;
        return TRUE;
    }
    updateRead();
    return FALSE;
}

const u8* cardMerge_getTheirPadding(void) {
    return isReady ? theirImage.padding : NULL;
}

const char* cardMerge_getProblemTitle(void) {
    return problem != NULL ? problem->title : NULL;
}

static BOOL hasNews(void) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];

        if (line->name != NULL && (!line->isSent || profileMerge_isReversed()) &&
            (line->target == PROFILE_NONE || line->isNew || line->isSent || line->games != 0 || line->gamesOwed != 0)) {
            return TRUE;
        }
    }
    return mergeTeams != 0;
}

void cardMerge_drawStatus(f32 leftX, f32 rightX, f32 y, BOOL isSelected) {
    const MenuTextStyle* style = isSelected ? &menuSelectedText : &menuValueText;
    char names[PROFILE_COUNT * (PROFILE_NAME_LENGTH + 4)];
    char* end = names;
    f32 namesWidth = 0.62f * (rightX - leftX);
    int count = 0;
    int i;

    if (problem != NULL || !isReady) {
        const Message* status = problem != NULL ? problem : &readingMessage;

        menuDraw_text(status->title, leftX, y, 12.0f, isSelected ? style : &quietText, MENU_TEXT_LEFT, 0.0f);
        return;
    }
    names[0] = '\0';
    for (i = 0; i < PROFILE_COUNT; i++) {
        const char* name = profileMerge_getNameInSlotB(i);

        if (name != NULL) {
            end = menuFrame_append(end != names ? menuFrame_append(end, ", ") : end, name);
            count++;
        }
    }
    if (count == 0) {
        menuFrame_append(names, "NO PROFILES YET");
    } else if (menuDraw_textWidth(names, 12.0f, style) > 1.3f * namesWidth) {
        menuFrame_append(menuFrame_writeNumber(names, count), " PROFILES");
    }
    menuDraw_text(names, leftX, y, 12.0f, style, MENU_TEXT_LEFT, namesWidth);
    if (hasNews()) {
        menuDraw_text("NEW GAMES", rightX, y, 12.0f, &menuSelectedText, MENU_TEXT_RIGHT, 0.0f);
    } else {
        menuDraw_text("UP TO DATE", rightX, y, 12.0f, &quietText, MENU_TEXT_RIGHT, 0.0f);
    }
}

void cardMerge_drawStatusHelp(void) {
    if (problem != NULL || !isReady) {
        const Message* status = problem != NULL ? problem : &readingMessage;

        menuFrame_drawHelp(status->title, status->text, "");
    } else if (hasNews()) {
        menuFrame_drawHelp("Share Games",
                           "Press A to share. Then the profiles have the games\nof both cards, on both cards.", "");
    } else {
        menuFrame_drawHelp("Up to Date", "Both cards have the same games.", "");
    }
}

// ---- The season ----

static BOOL canMove(void) {
    return isReady && !isUnreadable && !isSeasonUnreadable;
}

void cardMerge_drawSeason(f32 leftX, f32 rightX, f32 y, BOOL isSelected) {
    static const char* const places[] = { "", "IN SLOT A", "IN SLOT B", "IN SLOT B", "IN SLOT A", "ON BOTH", "ON BOTH" };
    SEASON_MOVE move = seasonMove_find();
    const MenuTextStyle* style = isSelected ? &menuSelectedText : move == SEASON_MOVE_NONE ? &quietText : &menuValueText;
    char text[32];

    seasonMove_write(text);
    menuDraw_text("Season", leftX, y, 12.0f, style, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(text, 320.0f, y, 12.0f, style, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(places[move], rightX, y, 12.0f, &quietText, MENU_TEXT_RIGHT, 0.0f);
}

void cardMerge_drawSeasonHelp(void) {
    static const Message helps[] = {
        { "Season", "There is no season on these cards.\nSeason in the main menu starts one." },
        { "Move Season", "Press A to take the season to the card in Slot B.\nIt goes on there with the same players." },
        { "Move Season", "Press A to take the season to the card in Slot A.\nIt goes on there with the same players." },
        { "Old Copy in Slot A", "The season has moved to Slot B already.\nPress A to remove the old copy." },
        { "Old Copy in Slot B", "The season has moved to Slot A already.\nPress A to remove the old copy." },
        { "Two Seasons", "Each card can only have one season.\nFinish one of them first." },
        { "Same Season", "One card is a copy of the other,\nso both have this season already." },
    };
    const Message* help = &badCardMessage;

    if (canMove()) {
        help = &helps[seasonMove_find()];
    } else if (!isReady) {
        help = problem != NULL ? problem : &readingMessage;
    }
    menuFrame_drawHelp(help->title, help->text, "");
}

BOOL cardMerge_openSeason(void) {
    SEASON_MOVE move = seasonMove_find();

    if (!canMove() || move == SEASON_MOVE_NONE || move >= SEASON_MOVE_TWO_SEASONS) {
        return FALSE;
    }
    page = PAGE_STEP_MOVE;
    isSeasonPage = TRUE;
    firstLine = 0;
    return TRUE;
}

// ---- The page ----

BOOL cardMerge_open(void) {
    if (problem != NULL || !isReady) {
        return FALSE;
    }
    page = PAGE_STEP_CONFIRM;
    isSeasonPage = FALSE;
    row = SHARE_ROW;
    firstLine = 0;
    return TRUE;
}

static void showDone(void) {
    messageFrames = 0;
    firstLine = 0;
    page = PAGE_STEP_DONE;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void showGood(const Message* newMessage) {
    message = newMessage;
    messageFrames = 0;
    page = PAGE_STEP_MESSAGE;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static CARD_MERGE_RESULT saveSlotA(PAGE_STEP next) {
    afterSave = next;
    page = PAGE_STEP_SAVE;
    return CARD_MERGE_SAVE;
}

static void addGames(void) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];

        gamesBefore[i] = line->name == NULL || line->target == PROFILE_NONE || line->isNew ? 0 : profileMerge_countGames(line->target);
    }
    profileMerge_apply(theirImage.padding);
}

// The snapshots of the card in Slot A go along when the game saves it.
static void addSnapshots(void) {
    int i;

    for (i = 0; i < STORE_SNAPSHOTS; i++) {
        modSave_addObject(STORE_FIRST_SNAPSHOT + i, NULL, snapshots[i].magic == 0 ? 0 : STORE_KEEP);
    }
    modSave_addObject(STORE_FIRST_SNAPSHOT + newSnapshot, snapshotRoom,
                      profileMerge_packSnapshot(&snapshots[newSnapshot], snapshotRoom, sizeof(snapshotRoom)));
}

static void dropSnapshots(void) {
    int i;

    for (i = 0; i < STORE_SNAPSHOTS; i++) {
        modSave_addObject(STORE_FIRST_SNAPSHOT + i, NULL, STORE_KEEP);
    }
}

// Sharing is on its way from here on.
static CARD_MERGE_RESULT startSharing(void) {
    newSnapshot = profileMerge_stamp(theirImage.padding, snapshots);
    if (profileMerge_isReversed()) {
        addSnapshots();
        return saveSlotA(PAGE_STEP_ADD);
    }
    startJob(PAGE_STEP_STAMP);
    return CARD_MERGE_OPEN;
}

void cardMerge_noteSaved(BOOL isSaved) {
    dropSnapshots();
    if (afterSave == PAGE_STEP_CLEAR_SEASON) {
        if (isSaved) {
            startJob(PAGE_STEP_CLEAR_SEASON);
        } else {
            seasonMove_undo();
            show(&seasonNotSavedMessage);
        }
    } else if (afterSave == PAGE_STEP_MESSAGE) {
        if (isSaved) {
            showGood(seasonMove_find() == SEASON_MOVE_CLEAR_SLOT_A ? &clearedMessage : &movedMessage);
        } else {
            show(&leftInSlotAMessage);
        }
    } else if (!isSaved) {
        if (afterSave == PAGE_STEP_DONE) {
            profileMerge_undoGiveBack();
        }
        show(afterSave == PAGE_STEP_DONE ? &notGivenToSlotAMessage : &notSavedMessage);
    } else if (afterSave == PAGE_STEP_GIVE) {
        profileMerge_giveBack(theirImage.padding, snapshots);
        startJob(PAGE_STEP_GIVE);
    } else if (afterSave == PAGE_STEP_ADD) {
        addGames();
        startJob(PAGE_STEP_ADD);
    } else {
        showDone();
    }
}

BOOL cardMerge_openAlone(void) {
    if (problem != NULL || !isReady) {
        return FALSE;
    }
    mergeTeams = 0; // one that was erased would come back every time
    if (!hasNews() || !profileMerge_isSure()) {
        return FALSE;
    }
    isAlone = TRUE;
    isSeasonPage = FALSE;
    return TRUE;
}

BOOL cardMerge_isDone(void) {
    return page == PAGE_STEP_DONE;
}

BOOL cardMerge_isOver(void) {
    return page == PAGE_STEP_DONE || page == PAGE_STEP_MESSAGE;
}

// The lines of the last page, with the saved teams
static int countDone(void) {
    int count = mergeTeams != 0;
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        count += mergeLines[i].name != NULL && mergeLines[i].target != PROFILE_NONE;
    }
    return count;
}

static CARD_MERGE_RESULT closePage(void) {
    playModsMenuSound(MENU_SFX_CANCEL);
    readAgain();
    return CARD_MERGE_CLOSED;
}

static CARD_MERGE_RESULT updateConfirm(const controllerInputStruct* input) {
    if (input->processedInput & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        int step = (input->processedInput & INPUT_BUTTON_UP) ? PROFILE_COUNT : 1;

        do {
            row = (row + step) % (PROFILE_COUNT + 1);
        } while (row != SHARE_ROW && mergeLines[row].name == NULL);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (row != SHARE_ROW &&
               (input->processedInput & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT | INPUT_BUTTON_A))) {
        playModsMenuSound(profileMerge_changeTarget(row, (input->processedInput & INPUT_BUTTON_LEFT) ? -1 : 1)
                              ? MENU_SFX_CURSOR
                              : MENU_SFX_DENIED);
    } else if (row == SHARE_ROW && (input->newInput & INPUT_BUTTON_A)) {
        playModsMenuSound(MENU_SFX_CONFIRM);
        return startSharing();
    }
    return CARD_MERGE_OPEN;
}

static int countPeople(void) {
    const char* name;
    int target;
    int count = 0;
    int i;

    for (i = 0; i < SEASON_MOST_TEAMS; i++) {
        count += seasonMove_getPerson(i, &name, &target);
    }
    return count;
}

static CARD_MERGE_RESULT startMoving(void) {
    playModsMenuSound(MENU_SFX_CONFIRM);
    switch (seasonMove_find()) {
        case SEASON_MOVE_TO_SLOT_B:
            startJob(PAGE_STEP_WRITE_SEASON);
            return CARD_MERGE_OPEN;
        case SEASON_MOVE_TO_SLOT_A:
            seasonMove_putInGame();
            return saveSlotA(PAGE_STEP_CLEAR_SEASON);
        case SEASON_MOVE_CLEAR_SLOT_A:
            seasonMove_clearGame();
            return saveSlotA(PAGE_STEP_MESSAGE);
        default:
            startJob(PAGE_STEP_CLEAR_SEASON);
            return CARD_MERGE_OPEN;
    }
}

static CARD_MERGE_RESULT updateMove(const controllerInputStruct* input) {
    if (input->newInput & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        page = PAGE_STEP_WATCH;
        return CARD_MERGE_CLOSED;
    }
    if (input->newInput & INPUT_BUTTON_A) {
        return startMoving();
    }
    if ((input->processedInput & INPUT_BUTTON_UP) && firstLine > 0) {
        firstLine--;
    } else if ((input->processedInput & INPUT_BUTTON_DOWN) && firstLine + SHOWN_LINES < countPeople()) {
        firstLine++;
    }
    return CARD_MERGE_OPEN;
}

CARD_MERGE_RESULT cardMerge_update(const controllerInputStruct* input) {
    if (isAlone) {
        isAlone = FALSE;
        return startSharing();
    }
    switch (page) {
        case PAGE_STEP_CONFIRM:
            if (input->newInput & INPUT_BUTTON_B) {
                playModsMenuSound(MENU_SFX_CANCEL);
                page = PAGE_STEP_WATCH;
                return CARD_MERGE_CLOSED;
            }
            return updateConfirm(input);
        case PAGE_STEP_STAMP:
            if (updateJob()) {
                addGames();
                return saveSlotA(PAGE_STEP_GIVE);
            }
            break;
        case PAGE_STEP_ADD:
            if (updateJob()) {
                newSnapshot = profileMerge_giveBack(theirImage.padding, snapshots);
                addSnapshots();
                return saveSlotA(PAGE_STEP_DONE);
            }
            break;
        case PAGE_STEP_GIVE:
            if (updateJob()) {
                showDone();
            }
            break;
        case PAGE_STEP_MOVE:
            return updateMove(input);
        case PAGE_STEP_WRITE_SEASON:
            if (updateJob()) {
                seasonMove_clearGame();
                return saveSlotA(PAGE_STEP_MESSAGE);
            }
            break;
        case PAGE_STEP_CLEAR_SEASON:
            if (updateJob()) {
                showGood(seasonMove_find() == SEASON_MOVE_CLEAR_SLOT_B ? &clearedMessage : &movedMessage);
            }
            break;
        case PAGE_STEP_MESSAGE:
        case PAGE_STEP_DONE:
            if (page == PAGE_STEP_DONE && (input->processedInput & INPUT_BUTTON_UP) && firstLine > 0) {
                firstLine--;
            } else if (page == PAGE_STEP_DONE && (input->processedInput & INPUT_BUTTON_DOWN) &&
                       firstLine + SHOWN_LINES < countDone()) {
                firstLine++;
            }
            if (messageFrames < DONE_FRAMES) {
                messageFrames++;
            } else if (input->newInput & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
                return closePage();
            }
            break;
        default:
            break;
    }
    return CARD_MERGE_OPEN;
}

// ---- Drawing ----

// The lines before `end`
static int countLines(int end) {
    int count = 0;
    int i;

    for (i = 0; i < end; i++) {
        count += mergeLines[i].name != NULL;
    }
    return count;
}

static f32 findPitch(f32 windowHeight, int lines) {
    f32 pitch = (windowHeight - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / (lines < SHOWN_LINES ? lines : SHOWN_LINES);

    return pitch < MOST_PITCH ? pitch : MOST_PITCH;
}

static void writeGames(char* text, int count, const char* one, const char* more) {
    menuFrame_append(menuFrame_writeNumber(text, count), count == 1 ? one : more);
}

static BOOL isShown(int line) {
    return line >= firstLine && line < firstLine + SHOWN_LINES;
}

static void drawMore(f32 pitch, int count) {
    menuFrame_drawMore(MORE_X, ROWS_Y + 4.0f, ROWS_Y + SHOWN_LINES * pitch, firstLine > 0, firstLine + SHOWN_LINES < count);
}

static void drawArrow(f32 x, f32 y) {
    int i;

    screenDraw_rect(x, y - 1.0f, 38.0f, 3.0f, 0x9DB6CCFF);
    for (i = 0; i < 7; i++) {
        screenDraw_rect(x + 38.0f + i, y - 6.5f + i, 1.3f, 14.0f - 2 * i, 0x9DB6CCFF);
    }
}

static void drawLines(void) {
    int count = countLines(PROFILE_COUNT);
    f32 pitch = findPitch(SHARE_WINDOW_HEIGHT, count);
    f32 y = ROWS_Y + 2.0f + 0.5f * pitch;
    char text[24];
    int i;
    int place = 0;

    if (row != SHARE_ROW) {
        firstLine = menuFrame_scroll(firstLine, countLines(row), SHOWN_LINES);
    }

    menuDraw_window(WINDOW_X, MENU_PANEL_Y, WINDOW_WIDTH, SHARE_WINDOW_HEIGHT);
    menuDraw_text(profileMerge_isReversed() ? "CARD IN SLOT A" : "CARD IN SLOT B", TITLE_X, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("IS THE SAME PERSON AS", PILL_X + 0.5f * PILL_WIDTH, TITLE_Y, 9.0f, &titleText, MENU_TEXT_CENTER,
                  0.0f);
    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];
        BOOL hasRoom = line->target != PROFILE_NONE;

        if (line->name == NULL || !isShown(place++)) {
            continue;
        }
        if (i == row) {
            screenDraw_rect(WINDOW_X + MENU_WINDOW_SIDE, y - 0.5f * pitch, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE,
                            pitch, 0xFFFFFF6B);
        }
        menuDraw_text(line->isSent ? "NEW PROFILE" : line->name, NAME_X, y, 12.0f,
                      line->isSent ? &quietText
                      : i == row   ? &menuSelectedText
                                   : &menuValueText,
                      MENU_TEXT_LEFT, NAME_WIDTH);
        drawArrow(ARROW_X, y);
        menuDraw_pill(PILL_X, y, PILL_WIDTH, pitch < 30.0f ? pitch - 3.0f : 27.0f, 0x0A2250A0);
        menuDraw_text(!hasRoom      ? "NO ROOM"
                      : line->isNew ? "NEW PROFILE"
                                    : profileMerge_getName(line->target),
                      PILL_X + 0.5f * PILL_WIDTH, y, 12.0f, hasRoom ? &menuSelectedText : &quietText, MENU_TEXT_CENTER,
                      PILL_WIDTH - 20.0f);
        if (!hasRoom) {
            text[0] = '\0';
        } else if (line->games != 0) {
            writeGames(text, line->games, " new game", " new games");
        } else if (line->gamesOwed != 0) {
            writeGames(menuFrame_append(text, "gets "), line->gamesOwed, " game", " games");
        } else {
            menuFrame_append(text, "up to date");
        }
        menuDraw_text(text, RIGHT_X, y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, RIGHT_X - PILL_X - PILL_WIDTH - 8.0f);
        y += pitch;
    }
    drawMore(pitch, count);
}

static void drawConfirm(void) {
    static const FooterItem shareFooter[] = { { FOOTER_UP_DOWN, "Move" }, { FOOTER_A, "Share" }, { FOOTER_B, "Back" } };
    static const FooterItem lineFooter[] = { { FOOTER_ARROWS, "Change" }, { FOOTER_B, "Back" } };
    char text[48];

    drawLines();
    if (row == SHARE_ROW) {
        menuDraw_orangePill(320.0f - 0.5f * BUTTON_WIDTH, BUTTON_Y, BUTTON_WIDTH, 40.0f);
    } else {
        menuDraw_pill(320.0f - 0.5f * BUTTON_WIDTH, BUTTON_Y, BUTTON_WIDTH, 40.0f, 0x0A2250A0);
    }
    menuDraw_text("Share", 320.0f, BUTTON_Y, 16.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    text[0] = '\0';
    if (row == SHARE_ROW) {
        if (mergeTeams != 0) {
            writeGames(text, mergeTeams, " saved team comes along.", " saved teams come along.");
        }
        menuFrame_drawHelp("Share",
                           "These profiles get the games of both cards, on both cards.\nNo game counts twice. To "
                           "match someone else, go up.",
                           text);
        menuFrame_drawFooter(shareFooter, ARRAY_COUNT(shareFooter));
        return;
    }
    if (mergeLines[row].isSent && profileMerge_isReversed()) {
        menuFrame_drawHelp(mergeLines[row].name, "This profile is only on the card in Slot B.\nThe card in Slot A gets it too.", "");
        menuFrame_drawFooter(&lineFooter[1], 1);
    } else if (mergeLines[row].isSent) {
        menuFrame_drawHelp(mergeLines[row].name,
                           "This profile is only on the card in Slot A.\nThe card in Slot B gets it too.", "");
        menuFrame_drawFooter(&lineFooter[1], 1);
    } else if (mergeLines[row].isLinked) {
        menuFrame_drawHelp(mergeLines[row].name, "These two have shared games before,\nso they stay the same person.",
                           "");
        menuFrame_drawFooter(&lineFooter[1], 1);
    } else {
        menuFrame_drawHelp(
            mergeLines[row].name,
            mergeLines[row].target == PROFILE_NONE
                ? "The other card already has twelve profiles.\nLeft and right look for one that is the same person."
                : "Left and right choose who this is on the other card.\nOnce they have shared, the two stay together.",
            "");
        menuFrame_drawFooter(lineFooter, ARRAY_COUNT(lineFooter));
    }
}

static void drawDone(void) {
    static const FooterItem doneFooter[] = { { FOOTER_A, "OK" } };
    int count = countDone();
    f32 pitch = findPitch(DONE_WINDOW_HEIGHT, count);
    f32 y = ROWS_Y + 2.0f + 0.5f * pitch;
    char text[32];
    int place = 0;
    int i;

    menuDraw_window(WINDOW_X, MENU_PANEL_Y, WINDOW_WIDTH, DONE_WINDOW_HEIGHT);
    menuDraw_text("BOTH CARDS ARE UP TO DATE", TITLE_X, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];

        if (line->name == NULL || line->target == PROFILE_NONE || !isShown(place++)) {
            continue;
        }
        menuDraw_text(profileMerge_getName(line->target), NAME_X, y, 13.0f, &menuValueText, MENU_TEXT_LEFT, 130.0f);
        if (line->isNew || line->isSent) {
            menuFrame_append(text, line->isNew != profileMerge_isReversed() ? "new in Slot A" : "new in Slot B");
        } else {
            writeGames(text, gamesBefore[i], " game before", " games before");
        }
        menuDraw_text(text, 320.0f, y, 11.0f, &quietText, MENU_TEXT_CENTER, 0.0f);
        writeGames(text, profileMerge_countGames(line->target), " game", " games");
        menuDraw_text(text, RIGHT_X, y, 13.0f, &menuSelectedText, MENU_TEXT_RIGHT, 0.0f);
        y += pitch;
    }
    drawMore(pitch, count);
    if (mergeTeams != 0 && isShown(place)) {
        writeGames(text, mergeTeams, " saved team added", " saved teams added");
        menuDraw_text(text, NAME_X, y, 11.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
    }
    menuFrame_drawHelp(
        "All Done", "You can take the card in Slot B out now.\nWhen it has new games, the Memory Cards page shows it.", "");
    menuFrame_drawFooter(doneFooter, ARRAY_COUNT(doneFooter));
}

// The people of the season, and who they are on the other card
static BOOL drawPeople(void) {
    int count = countPeople();
    f32 pitch = findPitch(SHARE_WINDOW_HEIGHT, count != 0 ? count : 1);
    f32 y = ROWS_Y + 2.0f + 0.5f * pitch;
    SEASON_MOVE move = seasonMove_find();
    BOOL isToSlotB = move == SEASON_MOVE_TO_SLOT_B || move == SEASON_MOVE_CLEAR_SLOT_A;
    BOOL hasEverybody = TRUE;
    int place = 0;
    int i;

    menuDraw_window(WINDOW_X, MENU_PANEL_Y, WINDOW_WIDTH, SHARE_WINDOW_HEIGHT);
    menuDraw_text(isToSlotB ? "IN SLOT A" : "IN SLOT B", PEOPLE_NAME_X, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(isToSlotB ? "PROFILE IN SLOT B" : "PROFILE IN SLOT A", PEOPLE_PILL_X + 0.5f * PILL_WIDTH, TITLE_Y, 9.0f, &titleText,
                  MENU_TEXT_CENTER, 0.0f);
    for (i = 0; i < SEASON_MOST_TEAMS; i++) {
        const char* name;
        int target;

        if (!seasonMove_getPerson(i, &name, &target)) {
            continue;
        }
        hasEverybody = hasEverybody && target != PROFILE_NONE;
        if (!isShown(place++)) {
            continue;
        }
        menuDraw_text(name, PEOPLE_NAME_X, y, 12.0f, &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
        drawArrow(PEOPLE_ARROW_X, y);
        menuDraw_pill(PEOPLE_PILL_X, y, PILL_WIDTH, pitch < 30.0f ? pitch - 3.0f : 27.0f, 0x0A2250A0);
        menuDraw_text(target == PROFILE_NONE ? "GUEST"
                      : isToSlotB            ? profiles_getNameOf(&theirProfiles[target], target)
                                             : profiles_getName(target),
                      PEOPLE_PILL_X + 0.5f * PILL_WIDTH, y, 12.0f, target != PROFILE_NONE ? &menuSelectedText : &quietText, MENU_TEXT_CENTER,
                      PILL_WIDTH - 20.0f);
        y += pitch;
    }
    if (count == 0) {
        menuDraw_text("Nobody in this season has a profile.", 320.0f, y, 12.0f, &quietText, MENU_TEXT_CENTER, 0.0f);
    }
    drawMore(pitch, count);
    return hasEverybody;
}

static void drawMove(void) {
    static const FooterItem footer[] = { { FOOTER_UP_DOWN, "Move" }, { FOOTER_A, "Move Season" }, { FOOTER_B, "Back" } };
    static const FooterItem clearFooter[] = { { FOOTER_A, "Remove" }, { FOOTER_B, "Back" } };
    SEASON_MOVE move = seasonMove_find();
    BOOL hasEverybody = drawPeople();
    BOOL isMove = move == SEASON_MOVE_TO_SLOT_A || move == SEASON_MOVE_TO_SLOT_B;
    BOOL isScrolled = countPeople() > SHOWN_LINES;

    menuDraw_orangePill(320.0f - 0.5f * BUTTON_WIDTH, BUTTON_Y, BUTTON_WIDTH, 40.0f);
    menuDraw_text(!isMove                         ? "Remove the Old Copy"
                  : move == SEASON_MOVE_TO_SLOT_B ? "Move to Slot B"
                                                  : "Move to Slot A",
                  320.0f, BUTTON_Y, 16.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    if (!isMove) {
        menuFrame_drawHelp("Old Copy", "The last move broke off after the season was on both cards.\nThe other card has the right one.", "");
        menuFrame_drawFooter(clearFooter, ARRAY_COUNT(clearFooter));
        return;
    }
    menuFrame_drawHelp("Move Season",
                       hasEverybody && seasonMove_isReplacing()
                           ? "The games, stats, cards and packs all come along.\nIt takes the place of the finished season there."
                       : hasEverybody ? "The games, stats, cards and packs all come along.\nIt doesn't stay on this card."
                                    : "Guests get no rewards at the end. To take their profiles\nalong, go back and share games first.",
                       "");
    menuFrame_drawFooter(&footer[!isScrolled], ARRAY_COUNT(footer) - !isScrolled);
}

static void drawBehind(void) {
    if (isSeasonPage) {
        drawPeople();
    } else {
        drawLines();
    }
}

void cardMerge_draw(void) {
    static const FooterItem messageFooter[] = { { FOOTER_B, "Back" } };

    menuFrame_drawHeader(isSeasonPage ? "Move Season" : "Share Games", ICON_TEAMS);
    switch (page) {
        case PAGE_STEP_WATCH: // it closes
        case PAGE_STEP_READ:
            break;
        case PAGE_STEP_CONFIRM:
            drawConfirm();
            break;
        case PAGE_STEP_DONE:
            drawDone();
            break;
        case PAGE_STEP_MOVE:
            drawMove();
            break;
        case PAGE_STEP_MESSAGE:
            drawBehind();
            menuFrame_drawHelp(message->title, message->text, "");
            menuFrame_drawFooter(messageFooter, ARRAY_COUNT(messageFooter));
            break;
        default:
            drawBehind();
            menuFrame_drawHelp(isSeasonPage ? "Moving" : "Sharing", "Leave both memory cards in and the power on.", "");
            menuFrame_drawFooter(messageFooter, 0);
            break;
    }
}

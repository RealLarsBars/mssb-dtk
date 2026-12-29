#include "menus/mods_menu/card_merge_menu.h"
#include "Dolphin/card.h"
#include "main/mcard/mcard.h"
#include "main/mcard/save.h"
#include "main/mods/card_sector.h"
#include "main/mods/menu_frame.h"
#include "main/mods/mod_save.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/profile_merge.h"
#include "string.h"

#define SLOT_A 0
#define SLOT_B 1
#define SHARED_FILE "MarioBaseballShared"
#define SAVE_FILE_BYTES 0x14000
#define FIRST_WRITTEN 0xA000 // of the save file: from here on is everything that a merge changes
#define SHARED_FILE_BYTES (SHARED_PARTS * SHARED_PART_BYTES)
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
#define NAME_X 86.0f
#define NAME_WIDTH 100.0f
#define ARROW_X 194.0f
#define PILL_X 250.0f
#define PILL_WIDTH 170.0f
#define RIGHT_X 554.0f
#define BUTTON_WIDTH 300.0f
#define BUTTON_Y 254.0f
#define SHARE_ROW PROFILE_COUNT // the button

typedef enum PAGE_STEP {
    PAGE_STEP_WATCH, // the page isn't open, and the card may come and go
    PAGE_STEP_READ,
    PAGE_STEP_READ_OWN, // from here on, OWN is for the card in Slot A, if the one in Slot B is the main card
    PAGE_STEP_CONFIRM,
    PAGE_STEP_STAMP,
    PAGE_STEP_STAMP_OWN,
    PAGE_STEP_ADD, // to the main card in Slot B
    PAGE_STEP_SAVE, // waits for the save file in Slot A
    PAGE_STEP_GIVE,
    PAGE_STEP_GIVE_OWN,
    PAGE_STEP_MESSAGE,
    PAGE_STEP_DONE,
} PAGE_STEP;

// What happens on the card, one after the other. Every job starts with the first three and leaves out what isn't its
// own.
typedef enum CARD_STEP {
    CARD_STEP_FIND,
    CARD_STEP_MOUNT,
    CARD_STEP_CHECK,
    CARD_STEP_READ_SAVE,
    CARD_STEP_READ_SHARED,
    CARD_STEP_CREATE_SHARED,
    CARD_STEP_LABEL_SHARED,
    CARD_STEP_WRITE_SHARED,
    CARD_STEP_WRITE_SAVE,
    CARD_STEP_DONE,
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
static const Message noSpaceMessage = {
    "Card Full", "The card in Slot B needs 8 free blocks\nto remember which games it has shared."
};
static const Message noSpaceInSlotAMessage = {
    "Card Full", "The card in Slot A needs 8 free blocks\nto remember which games it has shared."
};
static const Message badCardInSlotAMessage = { "Card Error", "The card in Slot A couldn't be read or written.\nNothing has changed." };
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

static int watchFrames;
static BOOL isCardIn;          // it was read, or couldn't be
static const Message* problem; // why it can't share. NULL: it can, or it isn't read yet
static BOOL isReady;           // mergeLines is about this card
static u16 gamesBefore[PROFILE_COUNT];

static CARD_STEP cardStep;
static int probeFrames;
static CARDFileInfo file;
static BOOL isMounted;
static u64 serial; // of the card that was read
static u8 saveFile[SAVE_FILE_BYTES] __attribute__((aligned(32)));
static u8 sharedFile[SHARED_FILE_BYTES] __attribute__((aligned(32)));
typedef char SharedProfilesHaveTheirSize[sizeof(SharedProfiles) == SHARED_FILE_BYTES ? 1 : -1];
static int sharedPart; // the one to write
static BOOL hasRoom;   // for the shared profiles
static PAGE_STEP afterSave;

#define SHARED ((SharedProfiles*)sharedFile)
#define THEIR_PADDING (((SaveImage*)&saveFile[CARD_SECTOR_FILE_HEADER])->padding)

static void show(const Message* newMessage) {
    message = newMessage;
    messageFrames = 0;
    page = PAGE_STEP_MESSAGE;
    playModsMenuSound(MENU_SFX_DENIED);
}

// ---- The card ----

// The jobs of the card in Slot A only read and write its shared profiles. The game saves the rest.
static BOOL isInSlotA(void) {
    return page == PAGE_STEP_READ_OWN || page == PAGE_STEP_STAMP_OWN || page == PAGE_STEP_GIVE_OWN;
}

static int getSlot(void) {
    return isInSlotA() ? SLOT_A : SLOT_B;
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
            return &noFileMessage;
        case CARD_RESULT_INSSPACE:
        case CARD_RESULT_NOENT:
            return &noSpaceMessage;
        default:
            return &badCardMessage;
    }
}

static const Message* findMessageOfSlotA(s32 result) {
    return result == CARD_RESULT_INSSPACE || result == CARD_RESULT_NOENT ? &noSpaceInSlotAMessage : &badCardInSlotAMessage;
}

static void fail(s32 result) {
    endJob();
    if (page == PAGE_STEP_READ_OWN) {
        problem = findMessageOfSlotA(result);
        page = PAGE_STEP_WATCH;
    } else if (page == PAGE_STEP_STAMP_OWN) {
        show(findMessageOfSlotA(result));
    } else if (page == PAGE_STEP_GIVE_OWN) {
        profileMerge_undoGiveBack();
        show(&notGivenToSlotAMessage);
    } else if (page == PAGE_STEP_READ) {
        problem = findMessage(result);
        isCardIn = result != CARD_RESULT_NOCARD;
        page = PAGE_STEP_WATCH;
    } else {
        show(page == PAGE_STEP_GIVE ? &notGivenMessage : findMessage(result));
    }
}

static s32 openSave(void) {
    CARDStat status;
    s32 result = CARDOpen(getSlot(), (char*)saveFileName, &file);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    result = CARDGetStatus(getSlot(), file.fileNo, &status);
    if (result == CARD_RESULT_READY &&
        (status.commentAddr != CARD_SECTOR_FILE_HEADER || status.length != SAVE_FILE_BYTES)) {
        result = CARD_RESULT_NOFILE; // of the game without mods, or something else
    }
    return result;
}

static s32 checkRoom(void) {
    s32 bytes, files;
    s32 result = CARDFreeBlocks(getSlot(), &bytes, &files);

    hasRoom = result == CARD_RESULT_READY && bytes >= SHARED_FILE_BYTES && files >= 1;
    return result;
}

static s32 startWriteSave(void) {
    s32 result = openSave();

    return result == CARD_RESULT_READY
               ? CARDWriteAsync(&file, &saveFile[FIRST_WRITTEN], SAVE_FILE_BYTES - FIRST_WRITTEN, FIRST_WRITTEN, NULL)
               : result;
}

static s32 startLabel(void) {
    CARDStat status;
    s32 result = CARDGetStatus(getSlot(), file.fileNo, &status);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    status.commentAddr = 0;
    status.iconAddr = 0xFFFFFFFF;
    return CARDSetStatusAsync(getSlot(), file.fileNo, &status, NULL);
}

static s32 startReadShared(void) {
    s32 result;

    memset(sharedFile, 0, sizeof(sharedFile));
    hasRoom = TRUE;
    result = CARDOpen(getSlot(), SHARED_FILE, &file);
    if (result == CARD_RESULT_NOFILE) {
        cardStep = CARD_STEP_DONE;
        return checkRoom();
    }
    cardStep = CARD_STEP_READ_SHARED;
    return result == CARD_RESULT_READY ? CARDReadAsync(&file, sharedFile, SHARED_FILE_BYTES, 0, NULL) : result;
}

// Starts what comes after the step that is done. Returns the result of starting it.
static s32 startNext(void) {
    s32 result = CARD_RESULT_READY;
    u64 now;

    switch (cardStep) {
        case CARD_STEP_MOUNT:
            cardStep = CARD_STEP_CHECK;
            return CARDCheckAsync(getSlot(), NULL);
        case CARD_STEP_CHECK:
            result = CARDGetSerialNo(getSlot(), &now);
            if (result != CARD_RESULT_READY) {
                return result;
            }
            if (page == PAGE_STEP_READ) {
                serial = now;
                cardStep = CARD_STEP_READ_SAVE;
                result = openSave();
                return result == CARD_RESULT_READY ? CARDReadAsync(&file, saveFile, SAVE_FILE_BYTES, 0, NULL) : result;
            }
            if (now != (isInSlotA() ? cardSerials[SLOT_A] : serial)) {
                return CARD_RESULT_WRONGDEVICE; // it was swapped
            }
            if (page == PAGE_STEP_READ_OWN) {
                return startReadShared();
            }
            if (page == PAGE_STEP_ADD) {
                cardStep = CARD_STEP_WRITE_SAVE;
                return startWriteSave();
            }
            result = CARDOpen(getSlot(), SHARED_FILE, &file);
            if (result == CARD_RESULT_NOFILE) {
                cardStep = CARD_STEP_CREATE_SHARED;
                return CARDCreateAsync(getSlot(), SHARED_FILE, SHARED_FILE_BYTES, &file, NULL);
            }
            cardStep = CARD_STEP_LABEL_SHARED;
            return result == CARD_RESULT_READY ? startLabel() : result;
        case CARD_STEP_READ_SAVE:
            CARDClose(&file);
            return startReadShared();
        case CARD_STEP_CREATE_SHARED:
            cardStep = CARD_STEP_LABEL_SHARED;
            return startLabel();
        case CARD_STEP_LABEL_SHARED:
            cardStep = CARD_STEP_WRITE_SHARED;
            return CARDWriteAsync(&file, &sharedFile[sharedPart * SHARED_PART_BYTES], SHARED_PART_BYTES,
                                  sharedPart * SHARED_PART_BYTES, NULL);
        case CARD_STEP_WRITE_SHARED:
            CARDClose(&file);
            if (isInSlotA()) {
                cardStep = CARD_STEP_DONE;
                return CARD_RESULT_READY;
            }
            cardStep = CARD_STEP_WRITE_SAVE;
            return startWriteSave();
        default:
            CARDClose(&file);
            cardStep = CARD_STEP_DONE;
            return CARD_RESULT_READY;
    }
}

// TRUE once the job is done. A failure shows a message instead.
static BOOL updateJob(void) {
    s32 result, sectorSize;

    if (cardStep == CARD_STEP_FIND) {
        if (cardSector_isBusy()) {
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
    result = CARDGetResultCode(getSlot());
    if (result == CARD_RESULT_BUSY) {
        return FALSE;
    }
    if (result >= 0) {
        result = startNext();
    }
    if (result < 0) {
        fail(result);
        return FALSE;
    }
    if (cardStep == CARD_STEP_DONE) {
        endJob();
        return TRUE;
    }
    return FALSE;
}

// ---- Before the page opens ----

void cardMerge_start(void) {
    page = PAGE_STEP_WATCH;
    watchFrames = 0;
    isCardIn = FALSE;
    problem = NULL;
    isReady = FALSE;
}

void cardMerge_noteChange(void) {
    if (isReady) {
        MERGE_CHECK check = profileMerge_check(THEIR_PADDING, SHARED);

        problem = check != MERGE_CHECK_OK ? &checkMessages[check]
                  : hasRoom               ? NULL
                  : profileMerge_isReversed() ? &noSpaceInSlotAMessage
                                              : &noSpaceMessage;
    }
}

static void updateRead(void) {
    if (!updateJob()) {
        return;
    }
    if (page == PAGE_STEP_READ) {
        isCardIn = TRUE;
        profileMerge_check(THEIR_PADDING, SHARED);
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

// ---- The page ----

BOOL cardMerge_open(void) {
    if (problem != NULL || !isReady) {
        return FALSE;
    }
    page = PAGE_STEP_CONFIRM;
    row = SHARE_ROW;
    return TRUE;
}

static void startStamp(void) {
    sharedPart = profileMerge_stamp(THEIR_PADDING, SHARED);
    startJob(profileMerge_isReversed() ? PAGE_STEP_STAMP_OWN : PAGE_STEP_STAMP);
}

static void showDone(void) {
    messageFrames = 0;
    page = PAGE_STEP_DONE;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static CARD_MERGE_RESULT saveSlotA(PAGE_STEP next) {
    afterSave = next;
    page = PAGE_STEP_SAVE;
    return CARD_MERGE_SAVE;
}

void cardMerge_noteSaved(BOOL isSaved) {
    if (isSaved) {
        if (afterSave == PAGE_STEP_GIVE) {
            sharedPart = profileMerge_giveBack(THEIR_PADDING, SHARED);
            startJob(PAGE_STEP_GIVE);
        } else if (afterSave == PAGE_STEP_STAMP_OWN) {
            startStamp();
        } else {
            showDone();
        }
    } else {
        show(afterSave == PAGE_STEP_DONE ? &notGivenToSlotAMessage : &notSavedMessage);
    }
}

static void addGames(void) {
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];

        gamesBefore[i] = line->name == NULL || line->target == PROFILE_NONE || line->isNew ? 0 : profileMerge_countGames(line->target);
    }
    profileMerge_apply(THEIR_PADDING);
}

BOOL cardMerge_openAlone(void) {
    if (problem != NULL || !isReady) {
        return FALSE;
    }
    mergeTeams = 0; // one that was erased would come back every time
    if (!hasNews() || !profileMerge_isSure()) {
        return FALSE;
    }
    startStamp();
    return TRUE;
}

BOOL cardMerge_isDone(void) {
    return page == PAGE_STEP_DONE;
}

BOOL cardMerge_isOver(void) {
    return page == PAGE_STEP_DONE || page == PAGE_STEP_MESSAGE;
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
        if (profileMerge_makeID()) {
            return saveSlotA(PAGE_STEP_STAMP_OWN);
        }
        startStamp();
    }
    return CARD_MERGE_OPEN;
}

CARD_MERGE_RESULT cardMerge_update(const controllerInputStruct* input) {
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
        case PAGE_STEP_STAMP_OWN:
            if (updateJob()) {
                addGames();
                startJob(PAGE_STEP_ADD);
            }
            break;
        case PAGE_STEP_ADD:
            if (updateJob()) {
                sharedPart = profileMerge_giveBack(THEIR_PADDING, SHARED);
                startJob(PAGE_STEP_GIVE_OWN);
            }
            break;
        case PAGE_STEP_GIVE_OWN:
            if (updateJob()) {
                return saveSlotA(PAGE_STEP_DONE);
            }
            break;
        case PAGE_STEP_GIVE:
            if (updateJob()) {
                showDone();
            }
            break;
        case PAGE_STEP_MESSAGE:
        case PAGE_STEP_DONE:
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

static int countLines(void) {
    int count = 0;
    int i;

    for (i = 0; i < PROFILE_COUNT; i++) {
        count += mergeLines[i].name != NULL;
    }
    return count;
}

static f32 findPitch(f32 windowHeight, int lines) {
    f32 pitch = (windowHeight - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / lines;

    return pitch < MOST_PITCH ? pitch : MOST_PITCH;
}

static void writeGames(char* text, int count, const char* one, const char* more) {
    menuFrame_append(menuFrame_writeNumber(text, count), count == 1 ? one : more);
}

static void drawArrow(f32 y) {
    int i;

    screenDraw_rect(ARROW_X, y - 1.0f, 38.0f, 3.0f, 0x9DB6CCFF);
    for (i = 0; i < 7; i++) {
        screenDraw_rect(ARROW_X + 38.0f + i, y - 6.5f + i, 1.3f, 14.0f - 2 * i, 0x9DB6CCFF);
    }
}

static void drawLines(void) {
    f32 pitch = findPitch(SHARE_WINDOW_HEIGHT, countLines());
    f32 y = ROWS_Y + 2.0f + 0.5f * pitch;
    char text[24];
    int i;

    menuDraw_window(WINDOW_X, MENU_PANEL_Y, WINDOW_WIDTH, SHARE_WINDOW_HEIGHT);
    menuDraw_text(profileMerge_isReversed() ? "CARD IN SLOT A" : "CARD IN SLOT B", TITLE_X, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("IS THE SAME PERSON AS", PILL_X + 0.5f * PILL_WIDTH, TITLE_Y, 9.0f, &titleText, MENU_TEXT_CENTER,
                  0.0f);
    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];
        BOOL hasRoom = line->target != PROFILE_NONE;

        if (line->name == NULL) {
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
        drawArrow(y);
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
                ? "The other card already has five profiles.\nLeft and right look for one that is the same person."
                : "Left and right choose who this is on the other card.\nOnce they have shared, the two stay together.",
            "");
        menuFrame_drawFooter(lineFooter, ARRAY_COUNT(lineFooter));
    }
}

static void drawDone(void) {
    static const FooterItem doneFooter[] = { { FOOTER_A, "OK" } };
    f32 pitch = findPitch(DONE_WINDOW_HEIGHT, countLines() + (mergeTeams != 0));
    f32 y = ROWS_Y + 2.0f + 0.5f * pitch;
    char text[32];
    int i;

    menuDraw_window(WINDOW_X, MENU_PANEL_Y, WINDOW_WIDTH, DONE_WINDOW_HEIGHT);
    menuDraw_text("BOTH CARDS ARE UP TO DATE", TITLE_X, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];

        if (line->name == NULL || line->target == PROFILE_NONE) {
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
    if (mergeTeams != 0) {
        writeGames(text, mergeTeams, " saved team added", " saved teams added");
        menuDraw_text(text, NAME_X, y, 11.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
    }
    menuFrame_drawHelp(
        "All Done", "You can take the card in Slot B out now.\nWhen it has new games, the Profiles page shows it.", "");
    menuFrame_drawFooter(doneFooter, ARRAY_COUNT(doneFooter));
}

void cardMerge_draw(void) {
    static const FooterItem messageFooter[] = { { FOOTER_B, "Back" } };

    menuFrame_drawHeader("Share Games", ICON_TEAMS);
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
        case PAGE_STEP_MESSAGE:
            drawLines();
            menuFrame_drawHelp(message->title, message->text, "");
            menuFrame_drawFooter(messageFooter, ARRAY_COUNT(messageFooter));
            break;
        default:
            drawLines();
            menuFrame_drawHelp("Sharing", "Leave both memory cards in and the power on.", "");
            menuFrame_drawFooter(messageFooter, 0);
            break;
    }
}

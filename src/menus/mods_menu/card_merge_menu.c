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

#define SLOT_B 1
#define SHARED_FILE "MarioBaseballShare"
#define SAVE_FILE_BYTES 0x14000
#define FIRST_WRITTEN 0xA000 // of the save file: from here on is everything that a merge changes
#define SHARED_FILE_BYTES 0x8000
#define PROBE_FRAMES 90
#define DONE_FRAMES 30 // so that a message can be read

#define ICON_TEAMS 30

#define PANEL_HEIGHT 256.0f
#define TITLES_Y 68.0f
#define FIRST_ROW_Y 100.0f
#define ROW_PITCH 42.0f
#define THEIRS_X 74.0f
#define THEIRS_WIDTH 116.0f
#define OURS_X 312.0f
#define OURS_WIDTH 180.0f
#define GAMES_X 480.0f

typedef enum PAGE_STEP {
    PAGE_STEP_READ,
    PAGE_STEP_CONFIRM,
    PAGE_STEP_STAMP,
    PAGE_STEP_SAVE, // waits for the save file in Slot A
    PAGE_STEP_GIVE,
    PAGE_STEP_MESSAGE,
} PAGE_STEP;

// What happens on the card, one after the other. Every job starts with the first three and leaves out what isn't its own.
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

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static const Message doneMessage = { "Merged", "Both cards now have the games of both.\nMerge again any time to add the newest ones." };
static const Message noCardMessage = { "No Card in Slot B", "Put the other memory card in Slot B. In Nintendont,\nthat's a second card file with a B at the end of its name." };
static const Message noFileMessage = { "No Save File", "The card in Slot B has no save file of this game." };
static const Message noSpaceMessage = { "Card Full", "The card in Slot B needs 4 free blocks\nto remember which games it has shared." };
static const Message badCardMessage = { "Card Error", "The card in Slot B couldn't be read or written.\nNothing has changed." };
static const Message notGivenMessage = { "Slot B Not Finished", "The games are safe in Slot A, but Slot B didn't get the totals.\nMerge again now to finish. No game counts twice." };
static const Message noMainMessage = { "Can't Save to Slot A", "There is no memory card in Slot A that takes a save." };
static const Message notSavedMessage = { "Not Saved", "Slot A wasn't saved, so Slot B stays as it was." };
static const Message checkMessages[] = {
    { "", "" },
    { "No Profiles", "The save file in Slot B has no profiles." },
    { "Same Card", "The card in Slot B is a copy of the one in Slot A." },
    { "Not the Main Card", "The card in Slot A gives its games to another main card.\nPut that main card in Slot A." },
    { "Different Main Card", "The card in Slot B already shares with another main card.\nA card can only share with one." },
    { "Two Main Cards", "The card in Slot B is a main card with games from others.\nPut it in Slot A, and the other one in Slot B." },
    { "Too Many Cards", "The card in Slot A already shares with 16 others." },
};

static PAGE_STEP page;
static const Message* message;
static int messageFrames;

static CARD_STEP cardStep;
static int probeFrames;
static CARDFileInfo file;
static BOOL isMounted;
static u64 serial; // of the card that was read
static u8 saveFile[SAVE_FILE_BYTES] __attribute__((aligned(32)));
static u8 sharedFile[SHARED_FILE_BYTES] __attribute__((aligned(32)));
typedef char SharedProfilesFitInTheirFile[sizeof(SharedProfiles) <= SHARED_FILE_BYTES ? 1 : -1];

#define SHARED ((SharedProfiles*)sharedFile)
#define THEIR_PADDING (((SaveImage*)&saveFile[CARD_SECTOR_FILE_HEADER])->padding)

static void show(const Message* newMessage) {
    message = newMessage;
    messageFrames = 0;
    page = PAGE_STEP_MESSAGE;
    playModsMenuSound(newMessage == &doneMessage ? MENU_SFX_CONFIRM : MENU_SFX_DENIED);
}

// ---- The card ----

static void startJob(PAGE_STEP job) {
    page = job;
    cardStep = CARD_STEP_FIND;
    probeFrames = 0;
}

static void endJob(void) {
    if (isMounted) {
        CARDUnmount(SLOT_B);
        isMounted = FALSE;
    }
}

static void fail(s32 result) {
    endJob();
    if (page == PAGE_STEP_GIVE) {
        show(&notGivenMessage);
    } else if (result == CARD_RESULT_NOCARD) {
        show(&noCardMessage);
    } else if (result == CARD_RESULT_NOFILE) {
        show(&noFileMessage);
    } else if (result == CARD_RESULT_INSSPACE || result == CARD_RESULT_NOENT) {
        show(&noSpaceMessage);
    } else {
        show(&badCardMessage);
    }
}

static s32 openSave(void) {
    CARDStat status;
    s32 result = CARDOpen(SLOT_B, (char*)saveFileName, &file);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    result = CARDGetStatus(SLOT_B, file.fileNo, &status);
    if (result == CARD_RESULT_READY && (status.commentAddr != CARD_SECTOR_FILE_HEADER || status.length != SAVE_FILE_BYTES)) {
        result = CARD_RESULT_NOFILE; // of the game without mods, or something else
    }
    return result;
}

static s32 checkSpace(void) {
    s32 bytes, files;
    s32 result = CARDFreeBlocks(SLOT_B, &bytes, &files);

    if (result == CARD_RESULT_READY && (bytes < SHARED_FILE_BYTES || files < 1)) {
        result = CARD_RESULT_INSSPACE;
    }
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
    s32 result = CARDGetStatus(SLOT_B, file.fileNo, &status);

    if (result != CARD_RESULT_READY) {
        return result;
    }
    status.commentAddr = 0;
    status.iconAddr = 0xFFFFFFFF;
    return CARDSetStatusAsync(SLOT_B, file.fileNo, &status, NULL);
}

// Starts what comes after the step that is done. Returns the result of starting it.
static s32 startNext(void) {
    s32 result = CARD_RESULT_READY;
    u64 now;

    switch (cardStep) {
    case CARD_STEP_MOUNT:
        cardStep = CARD_STEP_CHECK;
        return CARDCheckAsync(SLOT_B, NULL);
    case CARD_STEP_CHECK:
        result = CARDGetSerialNo(SLOT_B, &now);
        if (result != CARD_RESULT_READY) {
            return result;
        }
        if (page == PAGE_STEP_READ) {
            serial = now;
            cardStep = CARD_STEP_READ_SAVE;
            result = openSave();
            return result == CARD_RESULT_READY ? CARDReadAsync(&file, saveFile, SAVE_FILE_BYTES, 0, NULL) : result;
        }
        if (now != serial) {
            return CARD_RESULT_WRONGDEVICE; // it was swapped
        }
        if (page == PAGE_STEP_STAMP) {
            cardStep = CARD_STEP_WRITE_SAVE;
            return startWriteSave();
        }
        result = CARDOpen(SLOT_B, SHARED_FILE, &file);
        if (result == CARD_RESULT_NOFILE) {
            cardStep = CARD_STEP_CREATE_SHARED;
            return CARDCreateAsync(SLOT_B, SHARED_FILE, SHARED_FILE_BYTES, &file, NULL);
        }
        cardStep = CARD_STEP_LABEL_SHARED;
        return result == CARD_RESULT_READY ? startLabel() : result;
    case CARD_STEP_READ_SAVE:
        CARDClose(&file);
        memset(sharedFile, 0, sizeof(sharedFile));
        result = CARDOpen(SLOT_B, SHARED_FILE, &file);
        if (result == CARD_RESULT_NOFILE) {
            cardStep = CARD_STEP_DONE;
            return checkSpace();
        }
        cardStep = CARD_STEP_READ_SHARED;
        return result == CARD_RESULT_READY ? CARDReadAsync(&file, sharedFile, SHARED_FILE_BYTES, 0, NULL) : result;
    case CARD_STEP_CREATE_SHARED:
        cardStep = CARD_STEP_LABEL_SHARED;
        return startLabel();
    case CARD_STEP_LABEL_SHARED:
        cardStep = CARD_STEP_WRITE_SHARED;
        return CARDWriteAsync(&file, sharedFile, SHARED_FILE_BYTES, 0, NULL);
    case CARD_STEP_WRITE_SHARED:
        CARDClose(&file);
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
        result = CARDProbeEx(SLOT_B, NULL, &sectorSize);
        if (result == CARD_RESULT_BUSY && probeFrames++ < PROBE_FRAMES) {
            return FALSE;
        }
        if (result == CARD_RESULT_READY && sectorSize != CARD_SECTOR_BYTES) {
            result = CARD_RESULT_WRONGDEVICE;
        }
        if (result == CARD_RESULT_READY) {
            result = CARDMountAsync(SLOT_B, (CARDMemoryCard*)mcardGetWorkArea(), NULL, NULL);
            isMounted = result >= 0;
        }
        cardStep = CARD_STEP_MOUNT;
        if (result < 0) {
            fail(result);
        }
        return FALSE;
    }
    result = CARDGetResultCode(SLOT_B);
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

// ---- The page ----

void cardMerge_open(void) {
    if (modSave_isPossible()) {
        startJob(PAGE_STEP_READ);
    } else {
        show(&noMainMessage);
    }
}

void cardMerge_noteSaved(BOOL isSaved) {
    if (isSaved) {
        profileMerge_giveBack(THEIR_PADDING, SHARED);
        startJob(PAGE_STEP_GIVE);
    } else {
        show(&notSavedMessage);
    }
}

CARD_MERGE_RESULT cardMerge_update(const controllerInputStruct* input) {
    MERGE_CHECK check;

    switch (page) {
    case PAGE_STEP_READ:
        if (updateJob()) {
            check = profileMerge_check(THEIR_PADDING, SHARED);
            if (check == MERGE_CHECK_OK) {
                page = PAGE_STEP_CONFIRM;
            } else {
                show(&checkMessages[check]);
            }
        }
        break;
    case PAGE_STEP_CONFIRM:
        if (input->newInput & INPUT_BUTTON_B) {
            playModsMenuSound(MENU_SFX_CANCEL);
            return CARD_MERGE_CLOSED;
        }
        if (input->newInput & INPUT_BUTTON_A) {
            playModsMenuSound(MENU_SFX_CONFIRM);
            profileMerge_stamp(THEIR_PADDING);
            startJob(PAGE_STEP_STAMP);
        }
        break;
    case PAGE_STEP_STAMP:
        if (updateJob()) {
            profileMerge_apply(THEIR_PADDING, SHARED);
            page = PAGE_STEP_SAVE;
            return CARD_MERGE_SAVE;
        }
        break;
    case PAGE_STEP_SAVE:
        break;
    case PAGE_STEP_GIVE:
        if (updateJob()) {
            show(&doneMessage);
        }
        break;
    case PAGE_STEP_MESSAGE:
        if (messageFrames < DONE_FRAMES) {
            messageFrames++;
        } else if (input->newInput & (INPUT_BUTTON_A | INPUT_BUTTON_B)) {
            playModsMenuSound(MENU_SFX_CANCEL);
            return CARD_MERGE_CLOSED;
        }
        break;
    }
    return CARD_MERGE_OPEN;
}

// ---- Drawing ----

static void drawLines(void) {
    int row = 0;
    int i;

    menuDraw_text("IN SLOT B", THEIRS_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("BECOMES IN SLOT A", OURS_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("NEW GAMES", GAMES_X, TITLES_Y, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    for (i = 0; i < PROFILE_COUNT; i++) {
        const MergeLine* line = &mergeLines[i];
        f32 y = FIRST_ROW_Y + ROW_PITCH * row;
        char text[16];

        if (line->name == NULL) {
            continue;
        }
        if (row != 0) {
            screenDraw_rect(64.0f, y - 0.5f * ROW_PITCH, 512.0f, 1.0f, 0x14285A59);
        }
        menuDraw_text(line->name, THEIRS_X, y, 12.0f, &menuValueText, MENU_TEXT_LEFT, THEIRS_WIDTH);
        menuDraw_text(line->target == PROFILE_NONE ? "NO ROOM" : line->isNew ? "NEW PROFILE" : profiles_getName(line->target), OURS_X, y,
                      12.0f, line->target == PROFILE_NONE ? &quietText : &menuSelectedText, MENU_TEXT_CENTER, OURS_WIDTH);
        if (line->target != PROFILE_NONE) {
            menuFrame_writeNumber(text, line->games);
            menuDraw_text(text, GAMES_X, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        }
        row++;
    }
}

void cardMerge_draw(void) {
    static const FooterItem confirmFooter[] = { { FOOTER_A, "Merge" }, { FOOTER_B, "Back" } };
    static const FooterItem messageFooter[] = { { FOOTER_B, "Back" } };
    char note[48];

    menuFrame_drawHeader("Merge Memory Cards", ICON_TEAMS);
    menuFrame_drawPanel(PANEL_HEIGHT);
    if (page == PAGE_STEP_MESSAGE) {
        menuFrame_drawHelp(message->title, message->text, "");
        menuFrame_drawFooter(messageFooter, ARRAY_COUNT(messageFooter));
        return;
    }
    if (page != PAGE_STEP_READ) {
        drawLines();
    }
    if (page == PAGE_STEP_CONFIRM) {
        note[0] = '\0';
        if (mergeTeams != 0) {
            menuFrame_append(menuFrame_writeNumber(note, mergeTeams), mergeTeams == 1 ? " saved team comes along." : " saved teams come along.");
        }
        menuFrame_drawHelp("Merge", "Slot A gets these games, and Slot B gets the new totals.\nThe same name on both cards is the same person.", note);
        menuFrame_drawFooter(confirmFooter, ARRAY_COUNT(confirmFooter));
    } else {
        menuFrame_drawHelp(page == PAGE_STEP_READ ? "Reading" : "Saving", "Leave both memory cards in and the power on.", "");
        menuFrame_drawFooter(messageFooter, 0);
    }
}

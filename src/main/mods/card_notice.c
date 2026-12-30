#include "main/mods/card_notice.h"
#include "main/mods/menu_draw.h"
#include "main/mods/menu_frame.h"
#include "main/sound/sound_ids.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/sound/sound_setup.h"
#include "musyx/musyx.h"

#define NOTICE_LAYER 2 // in front of the screens, but not of the fades between them
#define OPEN_STEP 32   // of 255 a frame
#define LINE_BYTES 80

#define playSound(id) sndFXStartEx(id, menuFxVolumes[(id) - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0)

#define WINDOW_WIDTH 464.0f
#define WINDOW_X (320.0f - 0.5f * WINDOW_WIDTH)
#define TITLE_HEIGHT 46.0f
#define LINE_HEIGHT 18.0f
#define CHOICE_HEIGHT 27.0f
#define CHOICE_WIDTH 260.0f
#define CHOICE_GAP 10.0f // under the lines
#define FOOT_HEIGHT 11.0f

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static const CardNotice* notice;
static E(u8, BOOL) isOpen;
static s8 cursor;
static int shown; // 0 to 255
static CARD_NOTICE_ANSWER answer;
static DrawingSceneStruct* task;

static const CardNotice otherNotice = {
    "A Different Memory Card",
    "The card in Slot A has another save on it, or a newer\ncopy of yours. Nothing on it has changed.\n"
    "Put your own card back in to save, or press\nReset to play with this card.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" },
      { CARD_NOTICE_SAVE_HERE, "Save Over It" },
      { CARD_NOTICE_LEAVE, "Go On Without Saving" } },
};
static const CardNotice replaceNotice = {
    "Save Over This Card",
    "This replaces the whole save on the card in Slot A.\nIts profiles, stats and cards will be gone for good.",
    { { CARD_NOTICE_LEAVE, "Go Back" }, { CARD_NOTICE_SAVE_HERE, "Save Over It" } },
};
static const CardNotice damagedNotice = {
    "A Different Memory Card",
    "The card in Slot A isn't the one you started with,\nand the save on it is damaged.\n"
    "Put your own card back to save.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" },
      { CARD_NOTICE_SAVE_HERE, "Replace the Damaged Save" },
      { CARD_NOTICE_LEAVE, "Go On Without Saving" } },
};
static const CardNotice emptyNotice = {
    "A Different Memory Card",
    "The card in Slot A isn't the one you started with.\nIt has no save of this game yet.\n"
    "Put your own card back in, or save a copy on this one.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" },
      { CARD_NOTICE_SAVE_HERE, "Save a Copy Here" },
      { CARD_NOTICE_LEAVE, "Go On Without Saving" } },
};
static const CardNotice firstNotice = {
    "New Save File",
    "The card in Slot A has no save of this game yet.\nA new one takes 39 blocks.",
    { { CARD_NOTICE_SAVE_HERE, "Make the Save File" }, { CARD_NOTICE_LEAVE, "Go On Without Saving" } },
};
static const CardNotice fullNotice = {
    "Memory Card Full",
    "Your save needs 39 free blocks and 1 free file,\nand the card in Slot A doesn't have that.\n"
    "Make room on it, or put in another card.",
    { { CARD_NOTICE_TRY_AGAIN, "Try Again" }, { CARD_NOTICE_LEAVE, "Go On Without Saving" } },
};

static int countChoices(void) {
    int count = 0;

    while (count < CARD_NOTICE_CHOICES && notice->choices[count].answer != CARD_NOTICE_NONE) {
        count++;
    }
    return count;
}

static int countLines(void) {
    const char* c;
    int count = 1;

    for (c = notice->text; *c != '\0'; c++) {
        count += *c == '\n';
    }
    return count;
}

static void close(CARD_NOTICE_ANSWER newAnswer) {
    if (notice == &otherNotice && newAnswer == CARD_NOTICE_SAVE_HERE) {
        notice = &replaceNotice;
        cursor = 0;
        return;
    }
    if (notice == &replaceNotice && newAnswer == CARD_NOTICE_LEAVE) {
        notice = &otherNotice;
        cursor = 0;
        return;
    }
    answer = newAnswer;
    isOpen = FALSE;
}

static void update(void) {
    int count = countChoices();
    u16 trg = 0;
    u16 rep = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        trg |= g_PadInput[port].trg;
        rep |= g_PadInput[port].rep;
    }
    if (trg & INPUT_BUTTON_A) {
        close(notice->choices[cursor].answer);
        playSound(MENU_SFX_CONFIRM);
    } else if (trg & INPUT_BUTTON_B) {
        close(CARD_NOTICE_LEAVE);
        playSound(MENU_SFX_CANCEL);
    } else if (rep & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        cursor = (cursor + count + (rep & INPUT_BUTTON_UP ? -1 : 1)) % count;
        playSound(MENU_SFX_CURSOR);
    }
}

static f32 drawLines(f32 y) {
    char line[LINE_BYTES];
    const char* c = notice->text;

    while (TRUE) {
        int length = 0;

        while (*c != '\0' && *c != '\n' && length < LINE_BYTES - 1) {
            line[length++] = *c++;
        }
        line[length] = '\0';
        menuDraw_text(line, 320.0f, y, 10.0f, &menuValueText, MENU_TEXT_CENTER, WINDOW_WIDTH - 4.0f * MENU_WINDOW_SIDE);
        y += LINE_HEIGHT;
        if (*c++ == '\0') {
            return y;
        }
    }
}

static void draw(void) {
    int count = countChoices();
    f32 height = TITLE_HEIGHT + LINE_HEIGHT * countLines() + CHOICE_GAP + CHOICE_HEIGHT * count + FOOT_HEIGHT;
    f32 y = 224.0f - 0.5f * height;
    int i;

    screenDraw_begin(NOTICE_LAYER);
    screenDraw_setAlpha(shown);
    menuDraw_window(WINDOW_X, y, WINDOW_WIDTH, height);
    menuDraw_text(notice->title, 320.0f, y + 15.0f, 11.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    y = drawLines(y + TITLE_HEIGHT) + CHOICE_GAP;
    for (i = 0; i < count; i++) {
        if (i == cursor) {
            menuDraw_orangePill(320.0f - 0.5f * CHOICE_WIDTH, y, CHOICE_WIDTH, CHOICE_HEIGHT - 3.0f);
        }
        menuDraw_text(notice->choices[i].name, 320.0f, y, 11.0f, &menuValueText, MENU_TEXT_CENTER,
                      CHOICE_WIDTH - 20.0f);
        y += CHOICE_HEIGHT;
    }
}

static void noticeTask(void) {
    if (isOpen && shown == 255) {
        update();
    }
    shown += isOpen ? OPEN_STEP : -OPEN_STEP;
    if (shown > 255) {
        shown = 255;
    } else if (shown <= 0) {
        shown = 0;
        removeCurrentDrawingItem();
        return;
    }
    draw();
}

void cardNotice_open(const CardNotice* newNotice) {
    menuDraw_init();
    notice = newNotice;
    isOpen = TRUE;
    cursor = 0;
    answer = CARD_NOTICE_NONE;
    if (task == NULL || task->func != noticeTask) {
        shown = 0;
        task = insertSceneTask(noticeTask, SCREEN_DRAW_PRIORITY + 1);
    }
}

void cardNotice_openForOwner(SAVE_OWNER owner) {
    static const CardNotice* const notices[] = { &firstNotice, &otherNotice, &damagedNotice, &emptyNotice, &fullNotice };

    cardNotice_open(notices[owner]);
}

CARD_NOTICE_ANSWER cardNotice_getAnswer(void) {
    return answer;
}

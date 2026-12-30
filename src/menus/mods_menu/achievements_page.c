#include "menus/mods_menu/achievements_page.h"
#include "main/mods/menu_frame.h"
#include "main/system/input_types.h"
#include "menus/mods_menu/mods_menu.h"

#define PANEL_HEIGHT 256.0f
#define WINDOW_X 60.0f
#define WINDOW_WIDTH 520.0f
#define ACHIEVEMENT_ROWS 8
#define ACHIEVEMENT_PITCH ((PANEL_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / ACHIEVEMENT_ROWS)
#define ACHIEVEMENT_X (WINDOW_X + MENU_WINDOW_SIDE)
#define ACHIEVEMENT_WIDTH (0.5f * WINDOW_WIDTH - MENU_WINDOW_SIDE)
#define ACHIEVEMENT_FIRST_Y (MENU_PANEL_Y + MENU_WINDOW_TOP + 0.5f * ACHIEVEMENT_PITCH)

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static int profile;
static int achievement;

void achievementsPage_open(int shown) {
    profile = shown;
    achievement = 0;
}

void achievementsPage_update(u16 repeated) {
    int moved = 0;

    if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        moved = ACHIEVEMENT_ROWS;
    } else if (repeated & INPUT_BUTTON_UP) {
        moved = ACHIEVEMENT_COUNT - 1;
    } else if (repeated & INPUT_BUTTON_DOWN) {
        moved = 1;
    }
    if (moved != 0) {
        achievement = (achievement + moved) % ACHIEVEMENT_COUNT;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

void achievementsPage_draw(void) {
    char text[32];
    int i;

    menuDraw_window(WINDOW_X, MENU_PANEL_Y, WINDOW_WIDTH, PANEL_HEIGHT);
    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, achievements_count(profile)), " of "),
                          ACHIEVEMENT_COUNT);
    menuDraw_text(text, WINDOW_X + 22.0f, MENU_PANEL_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);

    for (i = 0; i < ACHIEVEMENT_COUNT; i++) {
        BOOL isDone = achievements_has(profile, (ACHIEVEMENT)i);
        f32 x = ACHIEVEMENT_X + ACHIEVEMENT_WIDTH * (i / ACHIEVEMENT_ROWS);
        f32 y = ACHIEVEMENT_FIRST_Y + ACHIEVEMENT_PITCH * (i % ACHIEVEMENT_ROWS);

        if (i == achievement) {
            screenDraw_rect(x, y - 0.5f * ACHIEVEMENT_PITCH, ACHIEVEMENT_WIDTH, ACHIEVEMENT_PITCH, 0xFFFFFF6B);
        }
        if (isDone) {
            menuDraw_orangePill(x + 12.0f, y, 17.0f, 17.0f);
        } else {
            menuDraw_pill(x + 12.0f, y, 17.0f, 17.0f, 0x0A2250A0);
        }
        menuDraw_text(achievementNames[i], x + 39.0f, y, 11.5f, isDone ? &menuValueText : &quietText, MENU_TEXT_LEFT,
                      ACHIEVEMENT_WIDTH - 50.0f);
    }
    menuFrame_drawHelp(achievementNames[achievement], achievementHelp[achievement],
                       achievements_has(profile, (ACHIEVEMENT)achievement) ? "Achieved." : "");
}

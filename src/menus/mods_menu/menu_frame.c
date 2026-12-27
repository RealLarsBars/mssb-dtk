#include "menus/mods_menu/menu_frame.h"
#include "menus/system/menu_screen.h"
#include "main/ui/ui_records.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS
#define LAST_FRAME 9999 // of a layout element: its final state
#define HELP_LENGTH 128
#define HELP_LINE_PITCH 17.0f
#define HELP_WIDTH 560.0f

// Pictures and layout elements of GLYPHS
enum {
    ICON_A = 147,
    ICON_B = 148,
    ICON_ARROW_UP = 346,
    ELEMENT_HEADER_BAR = 0xE8,
    ELEMENT_FOOTER = 0xEA,
};

const MenuTextStyle menuValueText = { 0xFFFFFFFF, 0xE1E1E8FF, FALSE, TRUE };
const MenuTextStyle menuSelectedText = { 0xFFB03CFF, 0xEC7808FF, FALSE, TRUE };
static const MenuTextStyle pageTitleText = { 0xFFFAEBFF, 0xFFF0CDFF, TRUE, TRUE };
static const MenuTextStyle helpTitleText = { 0xEBCDEBFF, 0xCDA5CDFF, FALSE, TRUE };
static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };

UIRecordDescriptor menuFrame_background[] = {
    UI_DESC(301, UI_DESC_PLAYING, 22, UI_NO_PARENT, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(291, UI_DESC_PLAYING, 22, 0, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(302, UI_DESC_PLAYING, 21, UI_NO_PARENT, UI_TAG_GLYPH_SHEETS, 0),
    { UI_DESC_END },
};

void menuFrame_drawHeader(const char* title, int icon) {
    f32 width = menuDraw_textWidth(title, 13.0f, &pageTitleText);

    screenDraw_element(GLYPHS, ELEMENT_HEADER_BAR, 0, 0.0f, 11.0f, 1.0f, 1.0f, COLOR_WHITE);
    screenDraw_icon(GLYPHS, icon, 312.0f - 0.5f * width, 13.0f, 17.0f, 0, COLOR_WHITE);
    menuDraw_text(title, 330.0f, 13.0f, 13.0f, &pageTitleText, MENU_TEXT_CENTER, 0.0f);
}

void menuFrame_drawFooter(const FooterItem* items, int count) {
    f32 x = 196.0f;
    int i;

    screenDraw_element(GLYPHS, ELEMENT_FOOTER, LAST_FRAME, 0.0f, 0.0f, 1.0f, 1.0f, COLOR_WHITE);
    for (i = 0; i < count; i++) {
        if (items[i].icon == FOOTER_ARROWS) {
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 24.0f, 425.0f, 16.0f, 3, COLOR_WHITE);
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 9.0f, 425.0f, 16.0f, 1, COLOR_WHITE);
            x += 5.0f;
        } else if (items[i].icon == FOOTER_START) {
            x += menuDraw_text("START", x - 8.0f, 425.0f, 9.0f, &menuSelectedText, MENU_TEXT_LEFT, 0.0f);
        } else if (items[i].icon == FOOTER_Y) {
            x += menuDraw_text("Y", x - 8.0f, 425.0f, 9.0f, &menuSelectedText, MENU_TEXT_LEFT, 0.0f);
        } else {
            screenDraw_icon(GLYPHS, items[i].icon == FOOTER_A ? ICON_A : ICON_B, x, 425.0f, 17.0f, 0, COLOR_WHITE);
            x += 13.0f;
        }
        x += menuDraw_text(items[i].text, x, 425.0f, 9.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f) + 22.0f;
    }
}

void menuFrame_drawHelpLines(const char* help, const char* note) {
    char line[HELP_LENGTH];
    int lines = 1;
    int i;
    f32 y;

    for (i = 0; help[i] != '\0'; i++) {
        if (help[i] == '\n') {
            lines++;
        }
    }
    y = (note[0] != '\0' ? 366.0f : 374.0f) - 0.5f * HELP_LINE_PITCH * (lines - 1);
    for (; lines > 0; lines--) {
        for (i = 0; *help != '\0' && *help != '\n'; i++) {
            line[i] = *help++;
        }
        line[i] = '\0';
        help++;
        menuDraw_text(line, 320.0f, y, 11.0f, &helpText, MENU_TEXT_CENTER, HELP_WIDTH);
        y += HELP_LINE_PITCH;
    }
    if (note[0] != '\0') {
        menuDraw_text(note, 320.0f, 391.0f, 10.0f, &menuSelectedText, MENU_TEXT_CENTER, HELP_WIDTH);
    }
}

void menuFrame_drawHelp(const char* title, const char* help, const char* note) {
    screenDraw_rect(193.0f, 316.0f, 250.0f, 30.0f, 0x969BB980);
    menuDraw_text(title, 320.0f, 331.0f, 12.0f, &helpTitleText, MENU_TEXT_CENTER, 230.0f);
    menuFrame_drawHelpLines(help, note);
}

#include "main/mods/menu_frame.h"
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
    ICON_R = 149,
    ICON_L = 150,
    ICON_DISC = 232,
    ICON_ARROW_UP = 346,
    ELEMENT_HEADER_BAR = 0xE8,
    ELEMENT_FOOTER = 0xEA,
    ELEMENT_RULES_PANEL = 0x10D,
    ELEMENT_BACKGROUND = 301,
    ELEMENT_BACKGROUND_EDGE = 302,
};

#define PAGE_FADE_STEP 64

#define PANEL_X 60.0f
#define PANEL_ELEMENT_HEIGHT 130.0f
#define OPTIONS_X 197.0f
#define OPTIONS_WIDTH 346.0f

#define TRACK_X 218.0f
#define TRACK_WIDTH 230.0f
#define SLIDER_VALUE_X 474.0f
#define SLIDER_VALUE_WIDTH 60.0f

const MenuTextStyle menuValueText = { 0xFFFFFFFF, 0xE1E1E8FF, FALSE, TRUE };
const MenuTextStyle menuSelectedText = { 0xFFB03CFF, 0xEC7808FF, FALSE, TRUE };
static const MenuTextStyle pageTitleText = { 0xFFFAEBFF, 0xFFF0CDFF, TRUE, TRUE };
static const MenuTextStyle helpTitleText = { 0xEBCDEBFF, 0xCDA5CDFF, FALSE, TRUE };
static const MenuTextStyle emptyValueText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle labelText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };
static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };

UIRecordDescriptor menuFrame_background[] = {
    UI_DESC(301, UI_DESC_PLAYING, 22, UI_NO_PARENT, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(291, UI_DESC_PLAYING, 22, 0, UI_TAG_GLYPH_SHEETS, 0),
    UI_DESC(302, UI_DESC_PLAYING, 21, UI_NO_PARENT, UI_TAG_GLYPH_SHEETS, 0),
    { UI_DESC_END },
};

BOOL menuFrame_drawPage(PageFade* fade, BOOL isOpen, int layer) {
    if (fade->isCovering) {
        uncoverSprites();
        fade->contents += isOpen ? PAGE_FADE_STEP : -PAGE_FADE_STEP;
        fade->contents = fade->contents < 0 ? 0 : fade->contents > 255 ? 255 : fade->contents;
    } else {
        fade->background += isOpen ? PAGE_FADE_STEP : -PAGE_FADE_STEP;
        fade->background = fade->background < 0 ? 0 : fade->background > 255 ? 255 : fade->background;
    }
    fade->isCovering = fade->background == 255 && (isOpen || fade->contents != 0);
    if (fade->isCovering) {
        coverNextSprites(layer);
    }
    if (fade->background == 0) {
        return FALSE;
    }
    screenDraw_setAlpha(fade->background);
    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, 0x0C1430FF);
    screenDraw_element(GLYPHS, ELEMENT_BACKGROUND, 0, 0.0f, 0.0f, 1.0f, 1.0f, COLOR_WHITE);
    screenDraw_element(GLYPHS, ELEMENT_BACKGROUND_EDGE, 0, 0.0f, 0.0f, 1.0f, 1.0f, COLOR_WHITE);
    screenDraw_setAlpha(fade->contents);
    return fade->contents != 0;
}

char* menuFrame_append(char* end, const char* text) {
    while (*text != '\0') {
        *end++ = *text++;
    }
    *end = '\0';
    return end;
}

char* menuFrame_writeNumber(char* end, int number) {
    if (number >= 10) {
        end = menuFrame_writeNumber(end, number / 10);
    }
    *end++ = '0' + number % 10;
    *end = '\0';
    return end;
}

void menuFrame_drawPanel(f32 height) {
    screenDraw_element(GLYPHS, ELEMENT_RULES_PANEL, LAST_FRAME, PANEL_X, MENU_PANEL_Y, 1.0f, height / PANEL_ELEMENT_HEIGHT,
                       COLOR_WHITE);
}

void menuFrame_drawPageArrows(void) {
    screenDraw_icon(GLYPHS, ICON_L, 40.0f, 15.0f, 24.0f, 0, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_R, 600.0f, 15.0f, 24.0f, 0, COLOR_WHITE);
}

void menuFrame_drawRow(const char* name, f32 y, BOOL isFirst, BOOL isSelected) {
    if (isSelected) {
        screenDraw_rect(OPTIONS_X, y - 13.0f, OPTIONS_WIDTH, 26.0f, 0xFFFFFF6B);
    } else if (!isFirst) {
        screenDraw_rect(OPTIONS_X, y - 15.5f, OPTIONS_WIDTH, 1.0f, 0x14285A59);
    }
    menuDraw_text(name, 72.0f, y, 11.5f, isSelected ? &menuSelectedText : &labelText, MENU_TEXT_LEFT, 118.0f);
}

void menuFrame_drawChoices(f32 y, const char* const* names, int count, int chosen, BOOL isFirstEmpty) {
    static const f32 pillWidths[MENU_MOST_CHOICES + 1] = { 0.0f, 200.0f, 124.0f, 106.0f, 78.0f, 62.0f, 44.0f, 44.0f };
    f32 slotWidth = OPTIONS_WIDTH / count;
    f32 pillWidth = pillWidths[count];
    int i;

    for (i = 0; i < count; i++) {
        f32 centerX = OPTIONS_X + slotWidth * (i + 0.5f);

        if (i == chosen) {
            menuDraw_orangePill(centerX - 0.5f * pillWidth, y, pillWidth, 22.0f);
        }
        menuDraw_text(names[i], centerX, y, 9.5f, isFirstEmpty && i == 0 ? &emptyValueText : &menuValueText,
                      MENU_TEXT_CENTER, pillWidth - 10.0f);
    }
}

void menuFrame_drawSlider(f32 y, f32 position, f32 normal, const char* value, BOOL isMarked) {
    f32 knobX = TRACK_X + TRACK_WIDTH * position;

    menuDraw_pill(TRACK_X - 5.0f, y, TRACK_WIDTH + 10.0f, 10.0f, 0x0A2250FF);
    menuDraw_orangePill(TRACK_X - 4.0f, y, knobX - TRACK_X + 8.0f, 8.0f);
    if (normal != position) {
        screenDraw_rect(TRACK_X + TRACK_WIDTH * normal - 1.5f, y - 7.0f, 3.0f, 14.0f, COLOR_WHITE);
    }
    screenDraw_icon(GLYPHS, ICON_DISC, knobX, y, 20.0f, 0, 0x14161EFF);
    screenDraw_icon(GLYPHS, ICON_DISC, knobX, y, 17.0f, 0, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_DISC, knobX, y, 9.0f, 0, 0xF08C1EFF);
    if (isMarked) {
        menuDraw_orangePill(SLIDER_VALUE_X, y, SLIDER_VALUE_WIDTH, 22.0f);
    } else {
        menuDraw_pill(SLIDER_VALUE_X, y, SLIDER_VALUE_WIDTH, 22.0f, 0x0A2250FF);
    }
    menuDraw_text(value, SLIDER_VALUE_X + 0.5f * SLIDER_VALUE_WIDTH, y, 10.5f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

void menuFrame_drawHeader(const char* title, int icon) {
    f32 width = menuDraw_textWidth(title, 13.0f, &pageTitleText);

    screenDraw_element(GLYPHS, ELEMENT_HEADER_BAR, 0, 0.0f, 11.0f, 1.0f, 1.0f, COLOR_WHITE);
    screenDraw_icon(GLYPHS, icon, 312.0f - 0.5f * width, 13.0f, 17.0f, 0, COLOR_WHITE);
    menuDraw_text(title, 330.0f, 13.0f, 13.0f, &pageTitleText, MENU_TEXT_CENTER, 0.0f);
}

static BOOL hasNewFooter;

BOOL menuFrame_takeFooter(void) {
    BOOL hasOne = hasNewFooter;

    hasNewFooter = FALSE;
    return hasOne;
}

#define FOOTER_ITEMS_X 200.0f // to the left of it is who plays (profile_switch.h)

void menuFrame_drawFooter(const FooterItem* items, int count) {
    f32 x = FOOTER_ITEMS_X;
    int i;

    hasNewFooter = TRUE;
    screenDraw_element(GLYPHS, ELEMENT_FOOTER, LAST_FRAME, 0.0f, 0.0f, 1.0f, 1.0f, COLOR_WHITE);
    for (i = 0; i < count; i++) {
        if (items[i].icon == FOOTER_ARROWS) {
            x += 14.0f;
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 24.0f, 425.0f, 16.0f, 3, COLOR_WHITE);
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 9.0f, 425.0f, 16.0f, 1, COLOR_WHITE);
            x += 5.0f;
        } else if (items[i].icon == FOOTER_UP_DOWN) {
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 7.0f, 419.0f, 14.0f, 0, COLOR_WHITE);
            screenDraw_icon(GLYPHS, ICON_ARROW_UP, x - 7.0f, 431.0f, 14.0f, 2, COLOR_WHITE);
            x += 5.0f;
        } else if (items[i].icon == FOOTER_START) {
            x += menuDraw_text("START", x - 8.0f, 425.0f, 9.0f, &menuSelectedText, MENU_TEXT_LEFT, 0.0f);
        } else if (items[i].icon == FOOTER_Y || items[i].icon == FOOTER_X) {
            x += menuDraw_text(items[i].icon == FOOTER_Y ? "Y" : "X", x - 8.0f, 425.0f, 9.0f, &menuSelectedText, MENU_TEXT_LEFT, 0.0f);
        } else {
            screenDraw_icon(GLYPHS, items[i].icon == FOOTER_A ? ICON_A : ICON_B, x, 425.0f, 17.0f, 0, COLOR_WHITE);
            x += 13.0f;
        }
        x += menuDraw_text(items[i].text, x, 425.0f, 9.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f) + (count > 4 ? 16.0f : 22.0f);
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

// ---- Long lists ----

int menuFrame_scroll(int first, int row, int visible) {
    if (row < first) {
        return row;
    }
    return row >= first + visible ? row - visible + 1 : first;
}

void menuFrame_drawMore(f32 x, f32 topY, f32 bottomY, BOOL hasAbove, BOOL hasBelow) {
    int i;

    for (i = 0; i < 6; i++) {
        if (hasAbove) {
            screenDraw_rect(x - 1.0f - i, topY + i, 2.0f + 2 * i, 1.3f, 0xFFFFFFFF);
        }
        if (hasBelow) {
            screenDraw_rect(x - 1.0f - i, bottomY - i, 2.0f + 2 * i, 1.3f, 0xFFFFFFFF);
        }
    }
}

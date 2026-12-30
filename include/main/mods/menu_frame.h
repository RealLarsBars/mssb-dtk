#ifndef __MODS_MENU_FRAME_H_
#define __MODS_MENU_FRAME_H_

#include "main/ui/ui_records.h"
#include "main/mods/menu_draw.h"

// What every page of the mods has around its rows, in the menus and in a match: the background, the header, the help and the footer.

typedef enum _FOOTER_ICON { FOOTER_ARROWS, FOOTER_UP_DOWN, FOOTER_A, FOOTER_B, FOOTER_Y, FOOTER_X, FOOTER_START } FOOTER_ICON;

typedef struct FooterItem {
    FOOTER_ICON icon;
    const char* text;
} FooterItem;

extern UIRecordDescriptor menuFrame_background[];
extern const MenuTextStyle menuValueText;
extern const MenuTextStyle menuSelectedText;

// A page that opens over a screen of the game. First its background fades in, then its contents; the screen behind isn't
// drawn while the contents are, as both at once are too much for the sprite buffer.
typedef struct PageFade {
    int background; // 0 to 255
    int contents;
    BOOL isCovering; // the screen behind isn't drawn in this frame
} PageFade;

// Call it once a frame after screenDraw_begin(layer). FALSE: the contents don't show yet.
BOOL menuFrame_drawPage(PageFade* fade, BOOL isOpen, int layer);

// Each writes at `end` and returns the new end.
char* menuFrame_append(char* end, const char* text);
char* menuFrame_writeNumber(char* end, int number);

// A panel of rows, with the row's name on the left and its choices or slider on the right
#define MENU_PANEL_Y 50.0f
void menuFrame_drawPanel(f32 height);
void menuFrame_drawPageArrows(void); // L and R at the ends of the header
void menuFrame_drawRow(const char* name, f32 y, BOOL isFirst, BOOL isSelected);

#define MENU_MOST_CHOICES 7

// `chosen` can be -1. isFirstEmpty dims the first choice.
void menuFrame_drawChoices(f32 y, const char* const* names, int count, int chosen, BOOL isFirstEmpty);

// `position` and `normal` go from 0 to 1. A slider that isn't at `normal` has a mark there. Its value is only orange if
// isMarked.
void menuFrame_drawSlider(f32 y, f32 position, f32 normal, const char* value, BOOL isMarked);

// For a list that is longer than its window: the first line to show, so that `row` can be seen. `first` is the one before.
int menuFrame_scroll(int first, int row, int visible);
void menuFrame_drawMore(f32 x, f32 topY, f32 bottomY, BOOL hasAbove, BOOL hasBelow); // arrows where there is more

void menuFrame_drawHeader(const char* title, int icon);
void menuFrame_drawFooter(const FooterItem* items, int count);
BOOL menuFrame_takeFooter(void); // whether one was drawn since the last call

// The help has one or two lines. The orange note below it can be empty; if it isn't, it moves them up.
void menuFrame_drawHelp(const char* title, const char* help, const char* note);
void menuFrame_drawHelpLines(const char* help, const char* note); // without the title

#endif // !__MODS_MENU_FRAME_H_

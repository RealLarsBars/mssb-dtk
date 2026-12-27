#ifndef __MENUS_MODS_MENU_MENU_FRAME_H_
#define __MENUS_MODS_MENU_MENU_FRAME_H_

#include "main/ui/ui_records.h"
#include "main/mods/menu_draw.h"

// What every page of the Mods menu has around its rows: the background, the header, the help and the footer.

typedef enum _FOOTER_ICON { FOOTER_ARROWS, FOOTER_A, FOOTER_B, FOOTER_Y, FOOTER_START } FOOTER_ICON;

typedef struct FooterItem {
    FOOTER_ICON icon;
    const char* text;
} FooterItem;

extern UIRecordDescriptor menuFrame_background[];
extern const MenuTextStyle menuValueText;
extern const MenuTextStyle menuSelectedText;

void menuFrame_drawHeader(const char* title, int icon);
void menuFrame_drawFooter(const FooterItem* items, int count);

// The help has one or two lines. The orange note below it can be empty; if it isn't, it moves them up.
void menuFrame_drawHelp(const char* title, const char* help, const char* note);
void menuFrame_drawHelpLines(const char* help, const char* note); // without the title

#endif // !__MENUS_MODS_MENU_MENU_FRAME_H_

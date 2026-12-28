#include "menus/mods_menu/card_binder_menu.h"
#include "main/mods/card_binder.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/card_draw.h"
#include "menus/mods_menu/card_pictures.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/mods_menu.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

#define PAGE_CARDS TEAM_CARDS
#define PAGE_COUNT (CARD_COUNT / PAGE_CARDS)
#define COLUMNS 5
#define COLUMN_PITCH 100.0f
#define ROW_PITCH 106.0f
#define FIRST_X (320.0f - 0.5f * COLUMN_PITCH * (COLUMNS - 1))
#define FIRST_Y 114.0f
#define CARD_SIZE 98.0f
#define TITLES_Y 45.0f

static int profile;
static int firstPlace;
static int cursor; // the number of a card
static BOOL isLooking;

static void loadPage(void) {
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    int i;

    for (i = 0; i < PAGE_CARDS; i++) {
        if (cardBinder_has(profile, first + i)) {
            cardPictures_loadCard(firstPlace + i, first + i);
        }
    }
}

void cardBinderMenu_open(int number, int place) {
    profile = number;
    firstPlace = place;
    cursor = 0;
    isLooking = FALSE;
    loadPage();
    playModsMenuSound(MENU_SFX_OPEN);
}

static void moveCursor(int distance) {
    int page = cursor / PAGE_CARDS;

    cursor = (cursor + distance + CARD_COUNT) % CARD_COUNT;
    if (cursor / PAGE_CARDS != page) {
        loadPage();
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

BOOL cardBinderMenu_update(u16 pressed, u16 repeated) {
    if (isLooking) {
        if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_Y)) {
            isLooking = FALSE;
            playModsMenuSound(MENU_SFX_CANCEL);
        }
    } else if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return TRUE;
    } else if ((pressed & INPUT_BUTTON_A) && cardBinder_has(profile, cursor)) {
        isLooking = TRUE;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (repeated & INPUT_BUTTON_LEFT) {
        moveCursor(-1);
    } else if (repeated & INPUT_BUTTON_RIGHT) {
        moveCursor(1);
    } else if (repeated & INPUT_BUTTON_UP) {
        moveCursor(-COLUMNS);
    } else if (repeated & INPUT_BUTTON_DOWN) {
        moveCursor(COLUMNS);
    }
    return FALSE;
}

static void getCard(int number, Card* card) {
    card->number = number;
    card->isFoil = cardBinder_hasFoil(profile, number);
}

static void drawTitles(void) {
    char text[48];
    char* end;

    end = menuFrame_append(menuFrame_append(text, profiles_getName(profile)), " - ");
    menuFrame_append(menuFrame_writeNumber(end, cardBinder_count(profile, FALSE)), " of 90 cards");
    menuDraw_text(text, 30.0f, TITLES_Y, 11.0f, &menuSelectedText, MENU_TEXT_LEFT, 250.0f);
    menuFrame_append(menuFrame_writeNumber(text, cardBinder_count(profile, TRUE)), " foils");
    menuDraw_text(text, 330.0f, TITLES_Y, 11.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    end = menuFrame_append(menuFrame_writeNumber(text, cardBinder_getWins(profile)), " wins - ");
    menuFrame_append(menuFrame_writeNumber(end, cardBinder_getLosses(profile)), " losses");
    menuDraw_text(text, 610.0f, TITLES_Y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 210.0f);
}

void cardBinderMenu_draw(int frame) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Turn pages" }, { FOOTER_A, "Look" }, { FOOTER_B, "Back" } };
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    char text[64];
    Card card;
    int i;

    menuFrame_drawHeader("Card Binder", ICON_TEAMS);
    drawTitles();
    for (i = 0; i < PAGE_CARDS; i++) {
        f32 x = FIRST_X + COLUMN_PITCH * (i % COLUMNS);
        f32 y = FIRST_Y + ROW_PITCH * (i / COLUMNS);
        CardPose pose;

        if (first + i == cursor) {
            screenDraw_rect(x - 37.0f, y - 51.5f, 74.0f, 103.0f, 0xFF9A20FF);
        }
        cardDraw_setPose(&pose, x, y, CARD_SIZE);
        getCard(first + i, &card);
        if (!cardBinder_has(profile, first + i)) {
            pose.turn = PI;
        }
        cardDraw_card(&card, firstPlace + i, &pose, frame, 0);
        if (!cardBinder_has(profile, first + i)) {
            screenDraw_rect(x - 35.0f, y - 49.0f, 70.0f, 98.0f, 0x02040CB4);
        }
    }
    getCard(cursor, &card);
    if (cardBinder_has(profile, cursor)) {
        menuFrame_append(menuFrame_append(menuFrame_append(text, characterNames[cardBox_getCharacter(cursor)]), " - "),
                         cardDraw_getRarityName(cardBox_getRarity(cursor)));
    } else {
        menuFrame_append(menuFrame_append(text, "Not pulled yet - "), cardDraw_getRarityName(cardBox_getRarity(cursor)));
    }
    menuDraw_text(text, 320.0f, 396.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER, 400.0f);
    menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Page "), cursor / PAGE_CARDS + 1), " of 6");
    menuDraw_text(text, 610.0f, 396.0f, 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    if (isLooking) {
        cardTeamMenu_drawLook(&card, firstPlace + cursor % PAGE_CARDS, frame);
    }
}

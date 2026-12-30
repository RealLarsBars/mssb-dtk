#include "menus/mods_menu/card_pick_menu.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_look.h"
#include "main/mods/card_pictures.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/card_club.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/mods_menu.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

#define COLUMNS 4
#define PAGE_CARDS 12 // the team has more places for pictures, and one of those is the card that is there now

#define WINDOW_Y 34.0f
#define WINDOW_HEIGHT 350.0f
#define TITLE_Y (WINDOW_Y + 15.0f)
#define NOW_X 13.0f
#define NOW_WIDTH 186.0f
#define NOW_MIDDLE (NOW_X + 0.5f * NOW_WIDTH)
#define NOW_CARD_Y 176.0f
#define NOW_CARD 190.0f
#define CARDS_X 206.0f
#define CARDS_WIDTH 421.0f
#define COLUMN_PITCH 97.0f
#define ROW_PITCH 100.0f
#define FIRST_X (CARDS_X + 0.5f * CARDS_WIDTH - 0.5f * COLUMN_PITCH * (COLUMNS - 1))
#define FIRST_Y 110.0f
#define CARD_SIZE 88.0f
#define MORE_X 617.0f
#define HELP_Y 397.0f

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

typedef struct Choice {
    Card card;
    s16 rating;
} Choice;

static Choice choices[ALL_CARDS]; // the best first
static int choiceCount;
static const CardTeam* team;
static int spot;
static int cursor;
static int firstRow;
static BOOL isLooking;

static BOOL isSame(const Card* a, const Card* b) {
    return a->number == b->number && a->kind == b->kind;
}

static int countOnTeam(const Card* card) {
    int count = 0;
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        count += isSame(&team->cards[i], card);
    }
    return count;
}

static void addChoice(const Card* card, int rating) {
    int i;

    for (i = choiceCount++; i > 0 && choices[i - 1].rating < rating; i--) {
        choices[i] = choices[i - 1];
    }
    choices[i].card = *card;
    choices[i].rating = rating;
}

// A picture for each card of the page, except in the place of the card that is at the spot
static int getPlace(int shown) {
    int place = shown;

    if (place >= team->spots[spot]) {
        place++;
    }
    return CARD_PLACE(team - cardTeams, place);
}

static void loadPage(void) {
    int first = firstRow * COLUMNS;
    int i;

    for (i = 0; i < PAGE_CARDS && first + i < choiceCount; i++) {
        cardPictures_loadCard(getPlace(i), choices[first + i].card.number);
    }
}

void cardPickMenu_open(int number, int shownSpot, int (*rate)(const Card* card, int spot)) {
    int i;
    int k;

    team = &cardTeams[number];
    spot = shownSpot;
    choiceCount = cursor = firstRow = 0;
    isLooking = FALSE;
    for (i = 0; i < CARD_COUNT; i++) {
        for (k = 0; k < CARD_KIND_COUNT; k++) {
            int copies = cardClub_getCopies(number, i, (CARD_KIND)k);
            Card card;

            card.number = i;
            card.kind = k;
            // The only copy of the card that is there already isn't a choice.
            if (copies > 0 && (!isSame(&card, &team->cards[team->spots[spot]]) || copies > countOnTeam(&card))) {
                addChoice(&card, rate(&card, spot));
            }
        }
    }
    loadPage();
    playModsMenuSound(MENU_SFX_OPEN);
}

const Card* cardPickMenu_getCard(void) {
    return &choices[cursor].card;
}

static void moveCursor(int distance) {
    int next = cursor + distance;
    int first;

    if (next >= choiceCount && next / COLUMNS == (choiceCount - 1) / COLUMNS + 1 && cursor / COLUMNS != (choiceCount - 1) / COLUMNS) {
        next = choiceCount - 1; // the last row isn't full
    }
    if (next < 0 || next >= choiceCount) {
        return;
    }
    cursor = next;
    first = menuFrame_scroll(firstRow, cursor / COLUMNS, PAGE_CARDS / COLUMNS);
    if (first != firstRow) {
        firstRow = first;
        loadPage();
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

CARD_PICK cardPickMenu_update(u16 pressed, u16 repeated) {
    if (isLooking) {
        if (cardLook_update(pressed, repeated)) {
            isLooking = FALSE;
        }
    } else if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return CARD_PICK_CLOSED;
    } else if (choiceCount == 0) {
        return CARD_PICK_OPEN;
    } else if (pressed & INPUT_BUTTON_A) {
        playModsMenuSound(MENU_SFX_CONFIRM);
        return CARD_PICK_DONE;
    } else if (pressed & INPUT_BUTTON_Y) {
        isLooking = TRUE;
        cardLook_open();
    } else if (repeated & INPUT_BUTTON_LEFT) {
        moveCursor(-1);
    } else if (repeated & INPUT_BUTTON_RIGHT) {
        moveCursor(1);
    } else if (repeated & INPUT_BUTTON_UP) {
        moveCursor(-COLUMNS);
    } else if (repeated & INPUT_BUTTON_DOWN) {
        moveCursor(COLUMNS);
    }
    return CARD_PICK_OPEN;
}

// ---- Drawing ----

static const char* getSpotName(int place) {
    return place < PLAYERS_PER_TEAM ? positionNames[place] : "BENCH";
}

// How well a card plays the position, as its pages show it
static void writeFit(const Card* card, char* text) {
    u8 ratings[PLAYERS_PER_TEAM];

    cardDraw_ratePositions(card, ratings);
    menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, positionNames[spot]), " "), ratings[spot]);
}

static void drawPill(f32 x, f32 y, const char* text) {
    menuDraw_orangePill(x - 24.0f, y, 48.0f, 15.0f);
    menuDraw_text(text, x, y, 9.0f, &menuValueText, MENU_TEXT_CENTER, 42.0f);
}

static void drawNow(int frame) {
    int place = team->spots[spot];
    const Card* card = &team->cards[place];
    char text[32];
    CardPose pose;

    menuDraw_window(NOW_X, WINDOW_Y, NOW_WIDTH, WINDOW_HEIGHT);
    menuFrame_append(menuFrame_append(text, "Now at "), getSpotName(spot));
    menuDraw_text(spot < PLAYERS_PER_TEAM ? text : "On the bench", NOW_MIDDLE, TITLE_Y, 11.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    cardDraw_setPose(&pose, NOW_MIDDLE, NOW_CARD_Y, NOW_CARD);
    cardDraw_card(card, team->places[place], &pose, frame, 255);
    menuDraw_text(characterNames[cardBox_getCharacter(card->number)], NOW_MIDDLE, 300.0f, 13.0f, &menuValueText, MENU_TEXT_CENTER,
                  NOW_WIDTH - 40.0f);
    if (spot < PLAYERS_PER_TEAM) {
        writeFit(card, text);
        drawPill(NOW_MIDDLE, 326.0f, text);
    }
}

static void drawChoice(int shown, int frame) {
    int index = firstRow * COLUMNS + shown;
    const Card* card = &choices[index].card;
    f32 x = FIRST_X + COLUMN_PITCH * (shown % COLUMNS);
    f32 y = FIRST_Y + ROW_PITCH * (shown / COLUMNS);
    int i;
    CardPose pose;

    if (index == cursor) {
        screenDraw_rect(x - 34.5f, y - 47.0f, 69.0f, 94.0f, 0xFF9A20FF);
    }
    cardDraw_setPose(&pose, x, y, CARD_SIZE);
    cardDraw_card(card, getPlace(shown), &pose, frame, 0);
    if (spot < PLAYERS_PER_TEAM) {
        char text[8];

        writeFit(card, text);
        drawPill(x, y + 40.0f, text);
    }
    // One that is on the team, but has no other copy, comes from there.
    if (cardClub_getCopies(team - cardTeams, card->number, (CARD_KIND)card->kind) <= countOnTeam(card)) {
        for (i = 0; !isSame(&team->cards[team->spots[i]], card); i++) {
        }
        menuDraw_pill(x - 24.0f, y - 40.0f, 48.0f, 14.0f, 0x10588EFF);
        menuDraw_text(getSpotName(i), x, y - 40.0f, 8.5f, &menuValueText, MENU_TEXT_CENTER, 42.0f);
    }
}

static void drawHelp(void) {
    char text[96];

    if (choiceCount == 0) {
        menuDraw_text("You have no other cards yet.", 320.0f, HELP_Y, 10.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        return;
    }
    cardDraw_writePositions(cardPickMenu_getCard(),
                            menuFrame_append(menuFrame_append(text, characterNames[cardBox_getCharacter(cardPickMenu_getCard()->number)]),
                                             " plays best at "));
    menuDraw_text(text, 320.0f, HELP_Y, 10.0f, &menuValueText, MENU_TEXT_CENTER, 580.0f);
}

void cardPickMenu_draw(int frame) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Put Here" }, { FOOTER_Y, "Look" }, { FOOTER_B, "Back" } };
    int rows = (choiceCount + COLUMNS - 1) / COLUMNS;
    char text[32];
    int i;

    menuFrame_drawHeader("Pick a Card", ICON_TEAMS);
    drawNow(frame);
    menuDraw_window(CARDS_X, WINDOW_Y, CARDS_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("All your cards, best fits first", CARDS_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuFrame_append(menuFrame_writeNumber(text, choiceCount), " cards");
    menuDraw_text(text, CARDS_X + CARDS_WIDTH - 22.0f, TITLE_Y, 9.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    for (i = 0; i < PAGE_CARDS && firstRow * COLUMNS + i < choiceCount; i++) {
        drawChoice(i, frame);
    }
    menuFrame_drawMore(MORE_X, 74.0f, 354.0f, firstRow > 0, firstRow + PAGE_CARDS / COLUMNS < rows);
    drawHelp();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    if (isLooking) {
        cardLook_draw(cardPickMenu_getCard(), getPlace(cursor - firstRow * COLUMNS), team->profile, frame);
    }
}

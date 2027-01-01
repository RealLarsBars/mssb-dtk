#include "menus/mods_menu/card_grid.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_look.h"
#include "main/mods/card_pictures.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "menus/mods_menu/mods_menu.h"

#define PAGE_CARDS TEAM_CARDS
#define COLUMNS 5
#define COLUMN_PITCH 100.0f
#define ROW_PITCH 106.0f
#define FIRST_X (320.0f - 0.5f * COLUMN_PITCH * (COLUMNS - 1))
#define FIRST_Y 112.0f
#define CARD_SIZE 98.0f
#define TEXT_Y 396.0f

typedef struct GridCard {
    Card card;
    u8 copies;
    u8 isNew;
} GridCard;

static GridCard cards[ALL_CARDS];
static int count;
static int cursor;
static int team;
static int profile;
static BOOL isLooking;
static int position; // that the cards show their rating for, or NO_CARD

void cardGrid_start(int placeTeam, int owner) {
    team = placeTeam;
    profile = owner;
    count = cursor = 0;
    isLooking = FALSE;
    position = NO_CARD;
}

void cardGrid_showPosition(int shown) {
    position = shown;
}

void cardGrid_add(const Card* card, int copies, BOOL isNew) {
    int i;

    for (i = 0; i < count && (cards[i].card.number != card->number || cards[i].card.kind != card->kind); i++) {
    }
    if (i == count) {
        cards[count].card = *card;
        cards[count].copies = 0;
        cards[count++].isNew = FALSE;
    }
    cards[i].copies += copies;
    cards[i].isNew |= isNew;
}

static int getRank(const Card* card) {
    return (cardDraw_getBase(card) * 100 + cardBox_rate(card)) * CARD_COUNT - card->number;
}

void cardGrid_sort(void) {
    int i;
    int k;

    for (i = 1; i < count; i++) {
        GridCard moved = cards[i];

        for (k = i; k > 0 && getRank(&cards[k - 1].card) < getRank(&moved.card); k--) {
            cards[k] = cards[k - 1];
        }
        cards[k] = moved;
    }
}

static void loadPage(void) {
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    int i;

    for (i = 0; i < PAGE_CARDS && first + i < count; i++) {
        cardPictures_loadCard(CARD_PLACE(team, i), cards[first + i].card.number);
    }
}

void cardGrid_open(void) {
    loadPage();
}

int cardGrid_getCount(void) {
    return count;
}

const Card* cardGrid_getCard(int index) {
    return &cards[index].card;
}

const Card* cardGrid_getChosen(void) {
    return &cards[cursor].card;
}

BOOL cardGrid_isLooking(void) {
    return isLooking;
}

static void moveCursor(int distance) {
    int page = cursor / PAGE_CARDS;

    cursor += distance;
    if (cursor < 0) {
        cursor = count - 1;
    } else if (cursor >= count) {
        // From a full row or page to one that isn't
        cursor = distance > 1 && (cursor - distance) / distance < (count - 1) / distance ? count - 1 : 0;
    }
    if (cursor / PAGE_CARDS != page) {
        loadPage();
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

CARD_GRID_ACTION cardGrid_update(u16 pressed, u16 repeated) {
    if (isLooking) {
        if (cardLook_update(pressed, repeated)) {
            isLooking = FALSE;
        }
    } else if (pressed & INPUT_BUTTON_B) {
        return CARD_GRID_ACTION_BACK;
    } else if (count == 0) {
        return CARD_GRID_ACTION_NONE;
    } else if (pressed & INPUT_BUTTON_A) {
        return CARD_GRID_ACTION_CHOOSE;
    } else if (pressed & INPUT_BUTTON_Y) {
        isLooking = TRUE;
        cardLook_open();
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        moveCursor((pressed & INPUT_TRIGGER_L) ? -PAGE_CARDS : PAGE_CARDS);
    } else if (repeated & INPUT_BUTTON_LEFT) {
        moveCursor(-1);
    } else if (repeated & INPUT_BUTTON_RIGHT) {
        moveCursor(1);
    } else if (repeated & INPUT_BUTTON_UP) {
        moveCursor(-COLUMNS);
    } else if (repeated & INPUT_BUTTON_DOWN) {
        moveCursor(COLUMNS);
    }
    return CARD_GRID_ACTION_NONE;
}

static void drawCard(int index, f32 x, f32 y, int frame) {
    const GridCard* shown = &cards[index];
    CardPose pose;
    char text[16];

    if (index == cursor) {
        screenDraw_rect(x - 38.0f, y - 52.0f, 76.0f, 104.0f, 0xFF9A20FF);
    }
    cardDraw_setPose(&pose, x, y, CARD_SIZE);
    cardDraw_card(&shown->card, CARD_PLACE(team, index % PAGE_CARDS), &pose, frame, 0);
    if (shown->copies > 1) {
        menuDraw_pill(x + 13.0f, y - 43.0f, 26.0f, 15.0f, 0x1C2434FF);
        menuFrame_writeNumber(menuFrame_append(text, "x"), shown->copies);
        menuDraw_text(text, x + 26.0f, y - 43.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
    if (shown->isNew) {
        menuDraw_orangePill(x - 19.0f, y + 43.0f, 38.0f, 15.0f);
        menuDraw_text("NEW", x, y + 43.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    } else if (position != NO_CARD) {
        u8 ratings[PLAYERS_PER_TEAM];

        cardDraw_ratePositions(&shown->card, ratings);
        menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, positionNames[position]), " "), ratings[position]);
        menuDraw_orangePill(x - 24.0f, y + 43.0f, 48.0f, 15.0f);
        menuDraw_text(text, x, y + 43.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 42.0f);
    }
}

static void drawText(void) {
    const Card* card = cardGrid_getChosen();
    char text[96];
    char* end;

    end = menuFrame_append(menuFrame_append(text, characterNames[cardBox_getCharacter(card->number)]), " - ");
    menuFrame_append(end, cardDraw_getTierName(card));
    menuDraw_text(text, 290.0f, TEXT_Y, 11.0f, &menuValueText, MENU_TEXT_CENTER, 440.0f);
    end = menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Page "), cursor / PAGE_CARDS + 1), " of ");
    menuFrame_writeNumber(end, (count + PAGE_CARDS - 1) / PAGE_CARDS);
    menuDraw_text(text, 610.0f, TEXT_Y, 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

void cardGrid_draw(int frame) {
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    int i;

    if (count == 0) {
        return;
    }
    if (count > PAGE_CARDS) {
        menuFrame_drawPageArrows();
    }
    for (i = 0; i < PAGE_CARDS && first + i < count; i++) {
        drawCard(first + i, FIRST_X + COLUMN_PITCH * (i % COLUMNS), FIRST_Y + ROW_PITCH * (i / COLUMNS), frame);
    }
    drawText();
}

void cardGrid_drawLook(int frame) {
    if (isLooking) {
        const Card* card = cardGrid_getChosen();

        cardLook_draw(card, CARD_PLACE(team, cursor % PAGE_CARDS), profile,
                      profile != PROFILE_NONE && ultimateTeam_hasOtherHand(profile, card->number), frame);
    }
}

#include "menus/mods_menu/card_binder_menu.h"
#include "main/mods/card_binder.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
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
static CardTeam* team; // of Ultimate Team, whose cards these are then, or NULL for the binder
static BOOL isAsking;  // whether to spend the dust
static const char* warning;

static BOOL hasCard(int number) {
    return team != NULL ? ultimateTeam_getKind(profile, number) != NO_CARD : cardBinder_has(profile, number);
}

static void getCard(int number, Card* card) {
    card->number = number;
    if (team != NULL) {
        card->kind = hasCard(number) ? ultimateTeam_getKind(profile, number) : CARD_NORMAL;
    } else {
        card->kind = cardBinder_hasFoil(profile, number) ? CARD_FOIL : CARD_NORMAL;
    }
}

static BOOL isOnTeam(int number) {
    int i;

    for (i = 0; team != NULL && i < TEAM_CARDS; i++) {
        if (team->cards[i].number == number) {
            return TRUE;
        }
    }
    return FALSE;
}

static void loadPage(void) {
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    int i;

    for (i = 0; i < PAGE_CARDS; i++) {
        if (hasCard(first + i)) {
            cardPictures_loadCard(firstPlace + i, first + i);
        }
    }
}

static void open(int number, int place) {
    profile = number;
    firstPlace = place;
    cursor = 0;
    isLooking = isAsking = FALSE;
    warning = NULL;
    loadPage();
    playModsMenuSound(MENU_SFX_OPEN);
}

void cardBinderMenu_open(int number, int place) {
    team = NULL;
    open(number, place);
}

void cardBinderMenu_openClub(int number) {
    team = &cardTeams[number];
    open(team->profile, CARD_PLACE(number, 0));
}

// ---- Ultimate Team ----

// The card goes to the front of the bench, and the one at its end leaves the team.
static void putOnTeam(void) {
    int slot = team->spots[TEAM_CARDS - 1];
    int i;

    if (isOnTeam(cursor)) {
        warning = "This card is on your team already.";
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    getCard(cursor, &team->cards[slot]);
    for (i = TEAM_CARDS - 1; i > PLAYERS_PER_TEAM; i--) {
        team->spots[i] = team->spots[i - 1];
    }
    team->spots[PLAYERS_PER_TEAM] = slot;
    ultimateTeam_keepTeam(profile, team);
    warning = "It is on your bench now, in place of the last card.";
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void upgrade(void) {
    int price = ultimateTeam_getUpgradePrice(profile, cursor);

    if (price == 0) {
        warning = "This card can not get any better.";
    } else if (ultimateTeam_getDust(profile) < price) {
        warning = "Not enough dust. Cards that you already have turn into dust.";
    } else if (!isAsking) {
        isAsking = TRUE;
        playModsMenuSound(MENU_SFX_OPEN);
        return;
    } else {
        ultimateTeam_upgrade(profile, cursor);
        isAsking = FALSE;
        warning = "Your card is better now.";
        playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        return;
    }
    playModsMenuSound(MENU_SFX_DENIED);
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
    if ((pressed | repeated) != 0) {
        warning = NULL;
        isAsking = isAsking && pressed == INPUT_BUTTON_X;
    }
    if (isLooking) {
        if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_Y)) {
            isLooking = FALSE;
            playModsMenuSound(MENU_SFX_CANCEL);
        }
    } else if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return TRUE;
    } else if ((pressed & INPUT_BUTTON_X) && team != NULL && hasCard(cursor)) {
        upgrade();
    } else if ((pressed & INPUT_BUTTON_A) && team != NULL && hasCard(cursor)) {
        putOnTeam();
    } else if ((pressed & (INPUT_BUTTON_A | INPUT_BUTTON_Y)) && hasCard(cursor)) {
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

static void drawTitles(void) {
    char text[48];
    char* end;

    end = menuFrame_append(menuFrame_append(text, profiles_getName(profile)), " - ");
    menuFrame_append(menuFrame_writeNumber(end, team != NULL ? ultimateTeam_countCards(profile) : cardBinder_count(profile, FALSE)),
                     " of 90 cards");
    menuDraw_text(text, 30.0f, TITLES_Y, 11.0f, &menuSelectedText, MENU_TEXT_LEFT, 250.0f);
    if (team != NULL) {
        menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_getDust(profile)), " dust");
        menuDraw_text(text, 610.0f, TITLES_Y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 210.0f);
        return;
    }
    menuFrame_append(menuFrame_writeNumber(text, cardBinder_count(profile, TRUE)), " foils");
    menuDraw_text(text, 330.0f, TITLES_Y, 11.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    end = menuFrame_append(menuFrame_writeNumber(text, cardBinder_getWins(profile)), " wins - ");
    menuFrame_append(menuFrame_writeNumber(end, cardBinder_getLosses(profile)), " losses");
    menuDraw_text(text, 610.0f, TITLES_Y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 210.0f);
}

// What the card of the cursor is, and what its next kind costs
static void drawHelp(void) {
    char text[96];
    char* end;
    Card card;
    int price;

    getCard(cursor, &card);
    end = menuFrame_append(menuFrame_append(text, hasCard(cursor) ? characterNames[cardBox_getCharacter(cursor)] : "Not pulled yet"), " - ");
    end = menuFrame_append(end, cardDraw_getRarityName(cardBox_getRarity(cursor)));
    if (card.kind != CARD_NORMAL) {
        end = menuFrame_append(menuFrame_append(end, " - "), cardDraw_getKindName((CARD_KIND)card.kind));
    }
    if (team != NULL && hasCard(cursor)) {
        price = ultimateTeam_getUpgradePrice(profile, cursor);
        if (isAsking) {
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Press X again to spend "), price), " dust on this card.");
        } else if (price != 0) {
            end = menuFrame_append(menuFrame_append(end, " - "), cardDraw_getKindName((CARD_KIND)(card.kind + 1)));
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(end, " for "), price), " dust");
        }
    }
    menuDraw_text(warning != NULL ? warning : text, 290.0f, 396.0f, 11.0f, warning != NULL || isAsking ? &menuSelectedText : &menuValueText,
                  MENU_TEXT_CENTER, 500.0f);
    menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Page "), cursor / PAGE_CARDS + 1), " of 6");
    menuDraw_text(text, 610.0f, 396.0f, 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

void cardBinderMenu_draw(int frame) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Turn pages" }, { FOOTER_A, "Look" }, { FOOTER_B, "Back" } };
    static const FooterItem clubFooter[] = {
        { FOOTER_A, "Put on team" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Upgrade" }, { FOOTER_B, "Back" },
    };
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    Card card;
    int i;

    menuFrame_drawHeader(team != NULL ? "My Cards" : "Card Binder", ICON_TEAMS);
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
        if (!hasCard(first + i)) {
            pose.turn = PI;
        }
        cardDraw_card(&card, firstPlace + i, &pose, frame, 0);
        if (!hasCard(first + i)) {
            screenDraw_rect(x - 35.0f, y - 49.0f, 70.0f, 98.0f, 0x02040CB4);
        } else if (isOnTeam(first + i)) {
            menuDraw_orangePill(x - 23.0f, y + 41.0f, 46.0f, 15.0f);
            menuDraw_text("TEAM", x, y + 41.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        }
    }
    drawHelp();
    if (team != NULL) {
        menuFrame_drawFooter(clubFooter, ARRAY_COUNT(clubFooter));
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    }
    if (isLooking) {
        getCard(cursor, &card);
        cardTeamMenu_drawLook(&card, firstPlace + cursor % PAGE_CARDS, frame);
    }
}

#include "menus/mods_menu/card_binder_menu.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/season.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_look.h"
#include "main/mods/card_pictures.h"
#include "main/mods/card_stats.h"
#include "menus/mods_menu/card_club.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "string.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

#define PAGE_CARDS TEAM_CARDS
#define COLUMNS 5
#define COLUMN_PITCH 100.0f
#define ROW_PITCH 102.0f
#define FIRST_X (320.0f - 0.5f * COLUMN_PITCH * (COLUMNS - 1))
#define FIRST_Y 125.0f
#define CARD_SIZE 94.0f
#define TITLES_Y 43.0f
#define KINDS_Y 64.0f
#define KIND_PITCH 118.0f

// What the player has to confirm
typedef enum _QUESTION { QUESTION_NONE, QUESTION_UPGRADE, QUESTION_GIVE_UP } QUESTION;

static CardTeam* team;
static int teamNumber;
static int profile;
static int cursor; // the number of a card, or its place in `owned`
static CARD_KIND kind; // the cards on the page. In Ultimate Team every kind has its own pages
static BOOL isLooking;
static QUESTION question; // the same button again is the yes
static const char* warning;

// The season only shows the cards that the team has, the better kinds first.
#define MOST_OWNED (SEASON_MOST_PACKS * SEASON_PACK_CARDS)
static Card owned[MOST_OWNED];
static int ownedCount;

static void listOwned(void) {
    int i;
    int k;

    ownedCount = 0;
    for (k = CARD_KIND_COUNT - 1; k >= 0; k--) {
        for (i = 0; i < CARD_COUNT && ownedCount < MOST_OWNED; i++) {
            if (cardClub_getCopies(teamNumber, i, (CARD_KIND)k) != 0) {
                owned[ownedCount].number = i;
                owned[ownedCount++].kind = k;
            }
        }
    }
}

static int countShown(void) {
    return cardClub_isSeason() ? ownedCount : CARD_COUNT;
}

static int countPages(void) {
    return (countShown() + PAGE_CARDS - 1) / PAGE_CARDS; // the last one isn't full
}

static void getCard(int index, Card* card) {
    if (cardClub_isSeason()) {
        *card = owned[index];
    } else {
        card->number = index;
        card->kind = kind;
    }
}

static int getCopies(int index) {
    Card card;

    if (index >= countShown()) {
        return 0;
    }
    getCard(index, &card);
    return cardClub_getCopies(teamNumber, card.number, (CARD_KIND)card.kind);
}

static BOOL hasCard(int index) {
    return getCopies(index) != 0;
}

// A card that the profile only had for a game or a season keeps its stats, so there is something to look at.
static BOOL hasPlayed(int index) {
    Card card;

    if (index >= countShown() || profile == PROFILE_NONE) {
        return FALSE;
    }
    getCard(index, &card);
    return cardStats_find(profile, &card) != NULL;
}

static BOOL isFaceUp(int index) {
    return hasCard(index) || hasPlayed(index);
}

// How many copies of a card are on the team
static int countOnTeam(int index) {
    Card card;
    int count = 0;
    int i;

    getCard(index, &card);
    for (i = 0; i < TEAM_CARDS; i++) {
        count += team->cards[i].number == card.number && team->cards[i].kind == card.kind;
    }
    return count;
}

static void loadPage(void) {
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    int i;

    for (i = 0; i < PAGE_CARDS; i++) {
        if (isFaceUp(first + i)) {
            Card card;

            getCard(first + i, &card);
            cardPictures_loadCard(CARD_PLACE(teamNumber, i), card.number);
        }
    }
}

void cardBinderMenu_open(int number) {
    teamNumber = number;
    team = &cardTeams[number];
    profile = team->profile;
    cursor = 0;
    kind = CARD_NORMAL;
    isLooking = FALSE;
    question = QUESTION_NONE;
    warning = NULL;
    listOwned();
    loadPage();
    playModsMenuSound(MENU_SFX_OPEN);
}

static void setKind(CARD_KIND shown) {
    kind = shown;
    loadPage();
}

// ---- Changing the team and its cards ----

// The card goes to the front of the bench, and the one at its end leaves the team.
static void putOnTeam(void) {
    int slot = team->spots[TEAM_CARDS - 1];
    int copies = getCopies(cursor);
    int i;

    if (countOnTeam(cursor) >= copies) {
        warning = copies == 1 ? "This card is on your team already." : "All of your copies are on the team.";
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    getCard(cursor, &team->cards[slot]);
    for (i = TEAM_CARDS - 1; i > PLAYERS_PER_TEAM; i--) {
        team->spots[i] = team->spots[i - 1];
    }
    team->spots[PLAYERS_PER_TEAM] = slot;
    cardClub_keepTeam(teamNumber);
    warning = "It is on your bench. The last card left.";
    playModsMenuSound(MENU_SFX_CONFIRM);
}

// Turns a copy that isn't on the team into dust. The last one of a card always stays.
static void giveUp(void) {
    int copies = getCopies(cursor);

    if (copies == 1) {
        warning = "This is your only copy, so you keep it.";
    } else if (countOnTeam(cursor) >= copies) {
        warning = "All of your copies are on the team.";
    } else if (question != QUESTION_GIVE_UP) {
        question = QUESTION_GIVE_UP;
        playModsMenuSound(MENU_SFX_OPEN);
        return;
    } else {
        ultimateTeam_giveUp(profile, cursor, kind);
        question = QUESTION_NONE;
        warning = "One copy is dust now.";
        playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        return;
    }
    playModsMenuSound(MENU_SFX_DENIED);
}

static void upgrade(void) {
    int price = ultimateTeam_getUpgradePrice(profile, cursor, kind);

    if (price == 0) {
        warning = kind == CARD_LEGEND ? "This card can not get any better." : "You have enough copies of its next kind.";
    } else if (ultimateTeam_getDust(profile) < price) {
        warning = "Not enough dust for the next kind.";
    } else if (question != QUESTION_UPGRADE) {
        question = QUESTION_UPGRADE;
        playModsMenuSound(MENU_SFX_OPEN);
        return;
    } else {
        ultimateTeam_upgrade(profile, cursor, kind);
        question = QUESTION_NONE;
        setKind((CARD_KIND)(kind + 1));
        warning = "New card. You keep the old one too.";
        playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        return;
    }
    playModsMenuSound(MENU_SFX_DENIED);
}

static void moveCursor(int distance) {
    int page = cursor / PAGE_CARDS;

    cursor += distance;
    if (cursor < 0) {
        cursor = countShown() - 1;
    } else if (cursor >= countShown()) {
        cursor = 0;
    }
    if (cursor / PAGE_CARDS != page) {
        loadPage();
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

BOOL cardBinderMenu_isLooking(void) {
    return isLooking;
}

BOOL cardBinderMenu_update(u16 pressed, u16 repeated) {
    if ((pressed | repeated) != 0) {
        warning = NULL;
        if (pressed != (question == QUESTION_UPGRADE ? INPUT_BUTTON_X : INPUT_BUTTON_START)) {
            question = QUESTION_NONE;
        }
    }
    if (isLooking) {
        if (cardLook_update(pressed, repeated)) {
            isLooking = FALSE;
        }
    } else if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return TRUE;
    } else if ((pressed & INPUT_BUTTON_X) && !cardClub_isSeason() && hasCard(cursor)) {
        upgrade();
    } else if ((pressed & INPUT_BUTTON_START) && !cardClub_isSeason() && hasCard(cursor)) {
        giveUp();
    } else if ((pressed & INPUT_BUTTON_A) && hasCard(cursor)) {
        putOnTeam();
    } else if ((pressed & INPUT_BUTTON_Y) && isFaceUp(cursor)) {
        isLooking = TRUE;
        cardLook_open();
    } else if (cardClub_isSeason() && (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R))) {
        moveCursor((pressed & INPUT_TRIGGER_L) ? -PAGE_CARDS : PAGE_CARDS);
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        setKind((CARD_KIND)((kind + CARD_KIND_COUNT + ((pressed & INPUT_TRIGGER_L) ? -1 : 1)) % CARD_KIND_COUNT));
        playModsMenuSound(MENU_SFX_CURSOR);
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

// The kinds, with how many of each the profile has. L and R go through them.
static void drawKinds(void) {
    int i;

    for (i = 0; i < CARD_KIND_COUNT; i++) {
        f32 x = 320.0f + (i - CARD_KIND_COUNT / 2) * KIND_PITCH;
        char text[32];

        if (i == kind) {
            menuDraw_orangePill(x - 0.5f * KIND_PITCH + 3.0f, KINDS_Y, KIND_PITCH - 6.0f, 18.0f);
        }
        menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, cardDraw_getKindName((CARD_KIND)i)), " "), ultimateTeam_count(profile, (CARD_KIND)i));
        menuDraw_text(text, x, KINDS_Y, 10.0f, &menuValueText, MENU_TEXT_CENTER, KIND_PITCH - 18.0f);
    }
}

static void drawTitles(void) {
    char text[48];
    char* end;

    end = menuFrame_append(menuFrame_append(text, team->name), " - ");
    if (cardClub_isSeason()) {
        menuFrame_append(menuFrame_writeNumber(end, cardClub_countForTeam(teamNumber)), " cards this season");
        menuDraw_text(text, 320.0f, 0.5f * (TITLES_Y + KINDS_Y), 12.0f, &menuSelectedText, MENU_TEXT_CENTER, 560.0f);
        return;
    }
    menuFrame_append(menuFrame_writeNumber(end, ultimateTeam_countAll(profile)), " of 490 cards");
    menuDraw_text(text, 30.0f, TITLES_Y, 11.0f, &menuSelectedText, MENU_TEXT_LEFT, 300.0f);
    menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_getDust(profile)), " dust");
    menuDraw_text(text, 610.0f, TITLES_Y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 210.0f);
    drawKinds();
}

// What the card of the cursor is, and what its next kind costs
static void drawHelp(void) {
    char text[96];
    char* end;
    Card card;
    int price;

    getCard(cursor, &card);
    end = menuFrame_append(menuFrame_append(text, isFaceUp(cursor) ? characterNames[cardBox_getCharacter(card.number)] : "Not pulled yet"), " - ");
    end = menuFrame_append(end, cardDraw_getRarityName(cardBox_getRarity(card.number)));
    if (cardClub_isSeason()) {
        if (card.kind != CARD_NORMAL) {
            menuFrame_append(menuFrame_append(end, " - "), cardDraw_getKindName((CARD_KIND)card.kind));
        }
    } else if (hasCard(cursor)) {
        price = ultimateTeam_getUpgradePrice(profile, cursor, kind);
        if (question == QUESTION_GIVE_UP) {
            end = menuFrame_append(text, "Press START again to turn a copy into ");
            menuFrame_append(menuFrame_writeNumber(end, ultimateTeam_getCardDust(cursor, kind)), " dust.");
        } else if (question == QUESTION_UPGRADE) {
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Press X again to spend "), price), " dust on this card.");
        } else if (price != 0) {
            end = menuFrame_append(menuFrame_append(end, " - "), cardDraw_getKindName((CARD_KIND)(kind + 1)));
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(end, " for "), price), " dust");
        }
    }
    if (!hasCard(cursor) && isFaceUp(cursor)) {
        menuFrame_append(end, " - Not in your collection");
    } else if (!hasCard(cursor)) {
        cardDraw_writeOdds(&card, menuFrame_append(end, " - "));
    }
    menuDraw_text(warning != NULL ? warning : text, 290.0f, 396.0f, 11.0f, warning != NULL || question != QUESTION_NONE ? &menuSelectedText : &menuValueText,
                  MENU_TEXT_CENTER, 500.0f);
    end = menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Page "), cursor / PAGE_CARDS + 1), " of ");
    menuFrame_writeNumber(end, countPages());
    menuDraw_text(text, 610.0f, 396.0f, 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

// How many copies there are, and how many of them are on the team
static void drawCopies(int index, f32 x, f32 y) {
    int copies = getCopies(index);
    int onTeam = countOnTeam(index);
    char text[16];

    if (copies > 1) {
        menuDraw_pill(x + 13.0f, y - 41.0f, 26.0f, 15.0f, 0x1C2434FF);
        menuFrame_writeNumber(menuFrame_append(text, "x"), copies);
        menuDraw_text(text, x + 26.0f, y - 41.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
    if (onTeam > 0) {
        strcpy(text, "TEAM");
        if (onTeam > 1) {
            menuFrame_writeNumber(menuFrame_append(text, "TEAM "), onTeam);
        }
        menuDraw_orangePill(x - 23.0f, y + 41.0f, 46.0f, 15.0f);
        menuDraw_text(text, x, y + 41.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 40.0f);
    }
}

void cardBinderMenu_draw(int frame) {
    static const FooterItem seasonFooter[] = {
        { FOOTER_X, "Open Packs" }, { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Use" }, { FOOTER_Y, "Look" }, { FOOTER_B, "Back" },
    };
    static const FooterItem footer[] = {
        { FOOTER_A, "Use" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Upgrade" }, { FOOTER_START, "Dust" }, { FOOTER_B, "Back" },
    };
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    Card card;
    int i;

    menuFrame_drawHeader("My Cards", ICON_TEAMS);
    menuFrame_drawPageArrows();
    drawTitles();
    for (i = 0; i < PAGE_CARDS && first + i < countShown(); i++) {
        f32 x = FIRST_X + COLUMN_PITCH * (i % COLUMNS);
        f32 y = FIRST_Y + ROW_PITCH * (i / COLUMNS);
        CardPose pose;

        if (first + i == cursor) {
            screenDraw_rect(x - 36.5f, y - 50.0f, 73.0f, 100.0f, 0xFF9A20FF);
        }
        cardDraw_setPose(&pose, x, y, CARD_SIZE);
        getCard(first + i, &card);
        if (!isFaceUp(first + i)) {
            pose.turn = PI;
        }
        cardDraw_card(&card, CARD_PLACE(teamNumber, i), &pose, frame, 0);
        if (!hasCard(first + i)) {
            screenDraw_rect(x - 33.6f, y - 47.0f, 67.2f, 94.0f, 0x02040CB4);
        } else {
            drawCopies(first + i, x, y);
        }
    }
    drawHelp();
    if (cardClub_isSeason()) {
        BOOL hasNoPacks = cardClub_getPacks(teamNumber) == 0;

        menuFrame_drawFooter(&seasonFooter[hasNoPacks], ARRAY_COUNT(seasonFooter) - hasNoPacks);
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    }
    if (isLooking) {
        getCard(cursor, &card);
        cardLook_draw(&card, CARD_PLACE(teamNumber, cursor % PAGE_CARDS), profile, frame);
    }
}

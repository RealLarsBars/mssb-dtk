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
#define ROW_PITCH 95.0f
#define FIRST_X (320.0f - 0.5f * COLUMN_PITCH * (COLUMNS - 1))
#define FIRST_Y 142.0f
#define CARD_SIZE 87.0f
#define TITLES_Y 44.0f
#define KINDS_Y 63.0f
#define OPTIONS_Y 83.0f
#define OPTION_WIDTH 190.0f
#define OPTION_PITCH 200.0f
#define TAB_PITCH 99.0f

// All kinds together, then each CARD_KIND
#define TAB_ALL 0
#define TAB_OF_KIND(kind) ((kind) + 1)
#define TAB_COUNT TAB_OF_KIND(CARD_KIND_COUNT)

// What the player has to confirm
typedef enum _QUESTION { QUESTION_NONE, QUESTION_UPGRADE, QUESTION_GIVE_UP } QUESTION;

typedef enum _CARD_SORTING { SORTING_TIER, SORTING_RATING, SORTING_POSITION, SORTING_NAME, SORTING_COUNT } CARD_SORTING;

// The line above the cards. Up from the first row leads there.
typedef enum _BINDER_OPTION { OPTION_NONE, OPTION_SORTING, OPTION_OWNED } BINDER_OPTION;

static CardTeam* team;
static int teamNumber;
static int profile;
static int cursor; // the place of a card in `shown`
static int tab; // which cards are on the pages in Ultimate Team
static BOOL isLooking;
static QUESTION question; // the same button again is the yes
static const char* warning;

static BINDER_OPTION option; // at the cursor
static CARD_SORTING sorting; // both stay for the next time
static BOOL isEveryCard; // also those that the profile hasn't pulled

// The cards on the pages, in their order. The season only has those of the team.
#define MOST_SHOWN ALL_CARDS

typedef struct ShownCard {
    Card card;
    u8 rating;
    u8 tier; // CARD_BASE
    s8 position; // where it plays best
    u8 isOwned;
} ShownCard;

static ShownCard shown[MOST_SHOWN];
static int shownCount;

static int countCopies(const Card* card) {
    return cardClub_getCopies(teamNumber, card->number, (CARD_KIND)card->kind);
}

// Whether a card comes before another one, which was in front of it so far
static BOOL isBefore(const ShownCard* card, const ShownCard* other) {
    int order = 0;

    if (sorting == SORTING_TIER) {
        return card->tier != other->tier ? card->tier > other->tier : card->rating > other->rating;
    }
    if (card->isOwned != other->isOwned) {
        return card->isOwned;
    }
    if (sorting == SORTING_POSITION) {
        order = other->position - card->position;
    } else if (sorting == SORTING_NAME) {
        order = strcmp(characterNames[cardBox_getCharacter(other->card.number)], characterNames[cardBox_getCharacter(card->card.number)]);
    }
    return order != 0 ? order > 0 : card->rating > other->rating;
}

// The first one that the card names
static int findPosition(const Card* card) {
    char text[CARD_POSITIONS_LENGTH];
    char* end;
    int i;

    cardDraw_writePositions(card, text);
    for (end = text; *end != ' ' && *end != '\0'; end++) {
    }
    *end = '\0';
    for (i = 0; i < PLAYERS_PER_TEAM - 1 && strcmp(text, positionNames[i]) != 0; i++) {
    }
    return i;
}

static void addShown(int number, CARD_KIND cardKind) {
    ShownCard added;
    int i;

    added.card.number = number;
    added.card.kind = cardKind;
    added.rating = cardBox_rate(&added.card);
    added.tier = cardDraw_getBase(&added.card);
    added.position = findPosition(&added.card);
    added.isOwned = countCopies(&added.card) != 0;
    for (i = shownCount++; i > 0 && isBefore(&added, &shown[i - 1]); i--) {
        shown[i] = shown[i - 1];
    }
    shown[i] = added;
}

// The best tiers first, unless the player wants them in another order
static void listCards(void) {
    int i;
    int k;

    shownCount = 0;
    for (k = CARD_KIND_COUNT - 1; k >= 0; k--) {
        if (!cardClub_isSeason() && tab != TAB_ALL && tab != TAB_OF_KIND(k)) {
            continue;
        }
        for (i = 0; i < CARD_COUNT && shownCount < MOST_SHOWN; i++) {
            if ((!cardClub_isSeason() && isEveryCard) || cardClub_getCopies(teamNumber, i, (CARD_KIND)k) != 0) {
                addShown(i, (CARD_KIND)k);
            }
        }
    }
}

static int countPages(void) {
    return shownCount == 0 ? 1 : (shownCount + PAGE_CARDS - 1) / PAGE_CARDS; // the last one isn't full
}

static int getCopies(int index) {
    return index < shownCount ? countCopies(&shown[index].card) : 0;
}

static BOOL hasCard(int index) {
    return getCopies(index) != 0;
}

// A card that the profile only had for a game or a season keeps its stats, so there is something to look at.
static BOOL hasPlayed(int index) {
    return index < shownCount && profile != PROFILE_NONE && cardStats_find(profile, &shown[index].card) != NULL;
}

static BOOL isFaceUp(int index) {
    return hasCard(index) || hasPlayed(index);
}

// How many copies of a card are on the team
static int countOnTeam(int index) {
    const Card* card = &shown[index].card;
    int count = 0;
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        count += team->cards[i].number == card->number && team->cards[i].kind == card->kind;
    }
    return count;
}

static void loadPage(void) {
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    int i;

    for (i = 0; i < PAGE_CARDS; i++) {
        if (isFaceUp(first + i)) {
            cardPictures_loadCard(CARD_PLACE(teamNumber, i), shown[first + i].card.number);
        }
    }
}

void cardBinderMenu_open(int number) {
    teamNumber = number;
    team = &cardTeams[number];
    profile = team->profile;
    cursor = 0;
    tab = TAB_ALL;
    option = OPTION_NONE;
    isLooking = FALSE;
    question = QUESTION_NONE;
    warning = NULL;
    listCards();
    loadPage();
    playModsMenuSound(MENU_SFX_OPEN);
}

// Lists the cards of a tab, with the cursor on this one, or else on another kind of it
static void showCard(int newTab, Card card) {
    BOOL isFound = FALSE;
    int i;

    tab = newTab;
    listCards();
    cursor = 0;
    for (i = 0; i < shownCount && !isFound; i++) {
        if (shown[i].card.number == card.number) {
            cursor = i;
            isFound = shown[i].card.kind == card.kind;
        }
    }
    loadPage();
}

static void setTab(int newTab) {
    Card card = { 0, CARD_NORMAL };

    if (shownCount != 0) {
        card = shown[cursor].card;
    }
    showCard(newTab, card);
}

static void changeOption(void) {
    if (option == OPTION_SORTING) {
        sorting = (CARD_SORTING)((sorting + 1) % SORTING_COUNT);
    } else {
        isEveryCard = !isEveryCard;
    }
    listCards();
    cursor = 0; // the first ones are what the player wants to see
    loadPage();
    playModsMenuSound(MENU_SFX_CURSOR);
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
    team->cards[slot] = shown[cursor].card;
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
        ultimateTeam_giveUp(profile, shown[cursor].card.number, (CARD_KIND)shown[cursor].card.kind);
        question = QUESTION_NONE;
        warning = "One copy is dust now.";
        playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        return;
    }
    playModsMenuSound(MENU_SFX_DENIED);
}

static void upgrade(void) {
    Card card = shown[cursor].card;
    int price = ultimateTeam_getUpgradePrice(profile, card.number, (CARD_KIND)card.kind);

    if (price == 0) {
        warning = card.kind == CARD_LEGEND ? "This card can not get any better." : "You have enough copies of its next kind.";
    } else if (ultimateTeam_getDust(profile) < price) {
        warning = "Not enough dust for the next kind.";
    } else if (question != QUESTION_UPGRADE) {
        question = QUESTION_UPGRADE;
        playModsMenuSound(MENU_SFX_OPEN);
        return;
    } else {
        ultimateTeam_upgrade(profile, card.number, (CARD_KIND)card.kind);
        question = QUESTION_NONE;
        card.kind++;
        showCard(tab == TAB_ALL ? TAB_ALL : TAB_OF_KIND(card.kind), card);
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
        cursor = shownCount - 1;
    } else if (cursor >= shownCount) {
        cursor = 0;
    }
    if (cursor / PAGE_CARDS != page) {
        loadPage();
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

// The options are above the first row, so Up from them leads to the last one.
static void updateOptions(u16 pressed, u16 repeated) {
    if (pressed & INPUT_BUTTON_A) {
        changeOption();
    } else if ((repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) && !cardClub_isSeason()) {
        option = option == OPTION_SORTING ? OPTION_OWNED : OPTION_SORTING;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if ((repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) && shownCount > 0) {
        option = OPTION_NONE;
        cursor = (repeated & INPUT_BUTTON_UP) ? shownCount - 1 : 0;
        loadPage();
        playModsMenuSound(MENU_SFX_CURSOR);
    }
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
    } else if (cardClub_isSeason() && shownCount > 0 && (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R))) {
        moveCursor((pressed & INPUT_TRIGGER_L) ? -PAGE_CARDS : PAGE_CARDS);
    } else if (!cardClub_isSeason() && (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R))) {
        setTab((tab + TAB_COUNT + ((pressed & INPUT_TRIGGER_L) ? -1 : 1)) % TAB_COUNT);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (option != OPTION_NONE || shownCount == 0) {
        updateOptions(pressed, repeated);
    } else if ((pressed & INPUT_BUTTON_X) && !cardClub_isSeason() && hasCard(cursor)) {
        upgrade();
    } else if ((pressed & INPUT_BUTTON_START) && !cardClub_isSeason() && hasCard(cursor)) {
        giveUp();
    } else if ((pressed & INPUT_BUTTON_A) && hasCard(cursor)) {
        putOnTeam();
    } else if ((pressed & INPUT_BUTTON_Y) && isFaceUp(cursor)) {
        isLooking = TRUE;
        cardLook_open();
    } else if (repeated & INPUT_BUTTON_LEFT) {
        moveCursor(-1);
    } else if (repeated & INPUT_BUTTON_RIGHT) {
        moveCursor(1);
    } else if (repeated & INPUT_BUTTON_UP) {
        if (cursor < COLUMNS) {
            option = OPTION_SORTING;
            playModsMenuSound(MENU_SFX_CURSOR);
        } else {
            moveCursor(-COLUMNS);
        }
    } else if (repeated & INPUT_BUTTON_DOWN) {
        moveCursor(COLUMNS);
    }
    return FALSE;
}

// The kinds, with how many of each the profile has. L and R go through them.
static void drawTabs(void) {
    int i;

    for (i = 0; i < TAB_COUNT; i++) {
        CARD_KIND kind = (CARD_KIND)(i - TAB_OF_KIND(0));
        f32 x = 320.0f + (i - 0.5f * (TAB_COUNT - 1)) * TAB_PITCH;
        char text[32];
        char* end;

        if (i == tab) {
            menuDraw_orangePill(x - 0.5f * TAB_PITCH + 2.0f, KINDS_Y, TAB_PITCH - 4.0f, 18.0f);
        }
        end = menuFrame_append(menuFrame_append(text, i == TAB_ALL ? "All Tiers" : cardDraw_getKindName(kind)), " ");
        menuFrame_writeNumber(end, i == TAB_ALL ? ultimateTeam_countAll(profile) : ultimateTeam_count(profile, kind));
        menuDraw_text(text, x, KINDS_Y, 10.0f, &menuValueText, MENU_TEXT_CENTER, TAB_PITCH - 16.0f);
    }
}

static void drawOption(BINDER_OPTION number, const char* name, const char* value, f32 x) {
    f32 width = menuDraw_textWidth(name, 10.0f, &menuValueText);

    if (option == number) {
        menuDraw_orangePill(x - 0.5f * OPTION_WIDTH, OPTIONS_Y, OPTION_WIDTH, 17.0f);
    } else {
        menuDraw_pill(x - 0.5f * OPTION_WIDTH, OPTIONS_Y, OPTION_WIDTH, 17.0f, 0x1C2434FF);
    }
    menuDraw_text(name, x - 0.5f * OPTION_WIDTH + 14.0f, OPTIONS_Y, 10.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(value, x + 0.5f * OPTION_WIDTH - 14.0f, OPTIONS_Y, 10.0f, option == number ? &menuValueText : &menuSelectedText, MENU_TEXT_RIGHT,
                  OPTION_WIDTH - 40.0f - width);
}

static void drawOptions(void) {
    static const char* const sortings[SORTING_COUNT] = { "Tier", "Rating", "Position", "Character" };

    if (cardClub_isSeason()) {
        drawOption(OPTION_SORTING, "Sort by", sortings[sorting], 320.0f);
        return;
    }
    drawOption(OPTION_SORTING, "Sort by", sortings[sorting], 320.0f - 0.5f * OPTION_PITCH);
    drawOption(OPTION_OWNED, "Show", isEveryCard ? "All cards" : "My cards only", 320.0f + 0.5f * OPTION_PITCH);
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
    drawTabs();
}

static void drawPage(void) {
    char text[32];
    char* end = menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Page "), cursor / PAGE_CARDS + 1), " of ");

    menuFrame_writeNumber(end, countPages());
    menuDraw_text(text, 610.0f, 396.0f, 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

static const char* getOptionHelp(void) {
    static const char* const help[SORTING_COUNT] = {
        "The best tiers come first.",
        "The highest ratings come first.",
        "Pitchers come first, outfielders last.",
        "The characters go from A to Z.",
    };

    if (option == OPTION_SORTING) {
        return help[sorting];
    }
    return isEveryCard ? "Also the cards you haven't pulled yet." : "Only the cards that you have.";
}

// What the card of the cursor is, and what its next kind costs
static void drawHelp(void) {
    char text[96];
    char* end;
    Card card;
    int price;

    if (shownCount == 0) {
        menuDraw_text(tab == TAB_ALL ? "You have no cards yet." : "You have none of these yet.", 320.0f, FIRST_Y + ROW_PITCH, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        return;
    }
    if (option != OPTION_NONE) {
        menuDraw_text(getOptionHelp(), 290.0f, 396.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER, 500.0f);
        drawPage();
        return;
    }
    card = shown[cursor].card;
    end = menuFrame_append(menuFrame_append(text, isFaceUp(cursor) ? characterNames[cardBox_getCharacter(card.number)] : "Not pulled yet"), " - ");
    end = menuFrame_append(end, cardDraw_getTierName(&card));
    if (!cardClub_isSeason() && hasCard(cursor)) {
        price = ultimateTeam_getUpgradePrice(profile, card.number, (CARD_KIND)card.kind);
        if (question == QUESTION_GIVE_UP) {
            end = menuFrame_append(text, "Press START again to turn a copy into ");
            menuFrame_append(menuFrame_writeNumber(end, ultimateTeam_getCardDust(card.number, (CARD_KIND)card.kind)), " dust.");
        } else if (question == QUESTION_UPGRADE) {
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Press X again to spend "), price), " dust on this card.");
        } else if (price != 0) {
            end = menuFrame_append(menuFrame_append(end, " - "), cardDraw_getKindName((CARD_KIND)(card.kind + 1)));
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
    drawPage();
}

// How many copies there are, and how many of them are on the team
static void drawCopies(int index, f32 x, f32 y) {
    int copies = getCopies(index);
    int onTeam = countOnTeam(index);
    char text[16];

    if (copies > 1) {
        menuDraw_pill(x + 13.0f, y - 38.0f, 26.0f, 15.0f, 0x1C2434FF);
        menuFrame_writeNumber(menuFrame_append(text, "x"), copies);
        menuDraw_text(text, x + 26.0f, y - 38.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
    if (onTeam > 0) {
        strcpy(text, "TEAM");
        if (onTeam > 1) {
            menuFrame_writeNumber(menuFrame_append(text, "TEAM "), onTeam);
        }
        menuDraw_orangePill(x - 23.0f, y + 38.0f, 46.0f, 15.0f);
        menuDraw_text(text, x, y + 38.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 40.0f);
    }
}

void cardBinderMenu_draw(int frame) {
    static const FooterItem seasonFooter[] = {
        { FOOTER_X, "Open Packs" }, { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Use" }, { FOOTER_Y, "Look" }, { FOOTER_B, "Back" },
    };
    static const FooterItem footer[] = {
        { FOOTER_A, "Use" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Upgrade" }, { FOOTER_START, "Dust" }, { FOOTER_B, "Back" },
    };
    static const FooterItem optionFooter[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Change" }, { FOOTER_B, "Back" } };
    int first = cursor / PAGE_CARDS * PAGE_CARDS;
    int i;

    menuFrame_drawHeader("My Cards", ICON_TEAMS);
    menuFrame_drawPageArrows();
    drawTitles();
    drawOptions();
    for (i = 0; i < PAGE_CARDS && first + i < shownCount; i++) {
        f32 x = FIRST_X + COLUMN_PITCH * (i % COLUMNS);
        f32 y = FIRST_Y + ROW_PITCH * (i / COLUMNS);
        CardPose pose;

        if (first + i == cursor && option == OPTION_NONE) {
            screenDraw_rect(x - 34.0f, y - 46.5f, 68.0f, 93.0f, 0xFF9A20FF);
        }
        cardDraw_setPose(&pose, x, y, CARD_SIZE);
        if (!isFaceUp(first + i)) {
            pose.turn = PI;
        }
        cardDraw_card(&shown[first + i].card, CARD_PLACE(teamNumber, i), &pose, frame, 0);
        if (!hasCard(first + i)) {
            screenDraw_rect(x - 31.1f, y - 43.5f, 62.2f, 87.0f, 0x02040CB4);
        } else {
            drawCopies(first + i, x, y);
        }
    }
    drawHelp();
    if (option != OPTION_NONE || shownCount == 0) {
        menuFrame_drawFooter(optionFooter, ARRAY_COUNT(optionFooter));
    } else if (cardClub_isSeason()) {
        BOOL hasNoPacks = cardClub_getPacks(teamNumber) == 0;

        menuFrame_drawFooter(&seasonFooter[hasNoPacks], ARRAY_COUNT(seasonFooter) - hasNoPacks);
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    }
    if (isLooking) {
        cardLook_draw(&shown[cursor].card, CARD_PLACE(teamNumber, cursor % PAGE_CARDS), profile,
                      ultimateTeam_hasOtherHand(profile, shown[cursor].card.number), frame);
    }
}

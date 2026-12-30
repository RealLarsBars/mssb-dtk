#include "menus/mods_menu/card_inventory_menu.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_pictures.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/achievements_page.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/season.h"
#include "string.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

#define WINDOW_Y 48.0f
#define WINDOW_HEIGHT 190.0f
#define ITEMS_X 14.0f
#define KINDS_X 326.0f
#define WINDOW_WIDTH 300.0f
#define ROWS 5
#define ITEMS 4
#define TRADE_X 90.0f
#define TRADE_WIDTH 460.0f
#define TRADE_PITCH 32.0f
#define TRADE_HELP_Y 392.0f
#define ROW_PITCH ((WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / ROWS)
#define BAR_X (KINDS_X + 104.0f)
#define BAR_WIDTH 116.0f
#define BEST_Y 248.0f
#define BEST_HEIGHT 158.0f
#define BEST_CARDS 7
#define BEST_CARD 98.0f
#define BEST_PITCH 82.0f

static const MenuTextStyle titleText = { 0xECF0F8FF, 0x96A5BEFF, FALSE, TRUE };

static const CardTeam* team;
static BOOL isAchievements; // the other page
static Card best[BEST_CARDS]; // the highest ratings first
static int bestCount;
static int seasonPacks;

// ---- Trading duplicates for dust ----

// The normal cards by their rarity, then the better kinds
#define FIRST_KIND_TYPE 5
#define CARD_TYPES (FIRST_KIND_TYPE + CARD_KIND_COUNT - 1)

typedef struct Spares {
    int copies;
    int dust; // that they would give
} Spares;

static Spares spares[CARD_TYPES];
static BOOL isTrading; // the page is open
static BOOL isAsking; // whether to do it with the ones at the cursor
static int typeCursor;

static int getType(int number, CARD_KIND kind) {
    return kind == CARD_NORMAL ? cardBox_getRarity(number) - CARD_SINGLE : FIRST_KIND_TYPE + kind - CARD_FOIL;
}

static const char* getTypeName(int type) {
    return type < FIRST_KIND_TYPE ? cardDraw_getRarityName((CARD_RARITY)(CARD_SINGLE + type))
                                  : cardDraw_getKindName((CARD_KIND)(CARD_FOIL + type - FIRST_KIND_TYPE));
}

static void countSpares(void) {
    int number;
    int kind;

    memset(spares, 0, sizeof(spares));
    for (number = 0; number < CARD_COUNT; number++) {
        for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
            int count = ultimateTeam_countSpares(team->profile, number, (CARD_KIND)kind);
            Spares* type = &spares[getType(number, (CARD_KIND)kind)];

            type->copies += count;
            type->dust += count * ultimateTeam_getCardDust(number, (CARD_KIND)kind);
        }
    }
}

static int countAllSpares(void) {
    int count = 0;
    int i;

    for (i = 0; i < CARD_TYPES; i++) {
        count += spares[i].copies;
    }
    return count;
}

static void tradeSpares(int type) {
    int number;
    int kind;
    int left;

    for (number = 0; number < CARD_COUNT; number++) {
        for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
            if (getType(number, (CARD_KIND)kind) != type) {
                continue;
            }
            for (left = ultimateTeam_countSpares(team->profile, number, (CARD_KIND)kind); left > 0; left--) {
                ultimateTeam_giveUp(team->profile, number, (CARD_KIND)kind);
            }
        }
    }
    countSpares();
}

static void updateTrade(u16 pressed, u16 repeated) {
    if (pressed & INPUT_BUTTON_B) {
        if (isAsking) {
            isAsking = FALSE;
        } else {
            isTrading = FALSE;
        }
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if ((pressed & INPUT_BUTTON_A) && spares[typeCursor].copies == 0) {
        playModsMenuSound(MENU_SFX_DENIED);
    } else if ((pressed & INPUT_BUTTON_A) && !isAsking) {
        isAsking = TRUE;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (pressed & INPUT_BUTTON_A) {
        tradeSpares(typeCursor);
        isAsking = FALSE;
        playModsMenuSound(MENU_SFX_SCORE_UPDATE);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        typeCursor = (typeCursor + CARD_TYPES + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % CARD_TYPES;
        isAsking = FALSE;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void drawTrade(void) {
    static const FooterItem footer[] = { { FOOTER_UP_DOWN, "Move" }, { FOOTER_A, "Turn to Dust" }, { FOOTER_B, "Back" } };
    const Spares* chosen = &spares[typeCursor];
    char text[96];
    char* end;
    int i;

    menuFrame_drawHeader("Duplicates to Dust", ICON_TEAMS);
    menuDraw_window(TRADE_X, WINDOW_Y, TRADE_WIDTH, MENU_WINDOW_TOP + CARD_TYPES * TRADE_PITCH + MENU_WINDOW_BOTTOM);
    menuDraw_text(team->name, TRADE_X + 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 200.0f);
    menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_getDust(team->profile)), " dust");
    menuDraw_text(text, TRADE_X + TRADE_WIDTH - 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    for (i = 0; i < CARD_TYPES; i++) {
        f32 y = WINDOW_Y + MENU_WINDOW_TOP + (i + 0.5f) * TRADE_PITCH;

        if (i == typeCursor) {
            menuDraw_orangePill(TRADE_X + 16.0f, y, TRADE_WIDTH - 32.0f, TRADE_PITCH - 4.0f);
        }
        menuDraw_text(getTypeName(i), TRADE_X + 36.0f, y, 13.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
        if (spares[i].copies == 0) {
            menuDraw_text("None", TRADE_X + TRADE_WIDTH - 36.0f, y, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
            continue;
        }
        menuFrame_append(menuFrame_writeNumber(text, spares[i].copies), spares[i].copies == 1 ? " duplicate" : " duplicates");
        menuDraw_text(text, TRADE_X + 270.0f, y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
        menuFrame_append(menuFrame_writeNumber(text, spares[i].dust), " dust");
        menuDraw_text(text, TRADE_X + TRADE_WIDTH - 36.0f, y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    }
    if (isAsking) {
        end = menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Press A again to turn "), chosen->copies), " into ");
        menuFrame_append(menuFrame_writeNumber(end, chosen->dust), " dust.");
        menuDraw_text(text, 320.0f, TRADE_HELP_Y, 11.0f, &menuSelectedText, MENU_TEXT_CENTER, 600.0f);
    } else {
        menuDraw_text("One of each card and everybody on your team stay. START in My Cards does it for a single copy.", 320.0f, TRADE_HELP_Y, 10.0f,
                      &menuValueText, MENU_TEXT_CENTER, 600.0f);
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

static void addToBest(const Card* card, int* ratings) {
    StatTable stats;
    int rating;
    int place;

    cardDraw_getStats(card, &stats);
    rating = cardBox_rate(card, &stats);
    if (bestCount < BEST_CARDS) {
        place = bestCount++;
    } else if (rating > ratings[BEST_CARDS - 1]) {
        place = BEST_CARDS - 1;
    } else {
        return;
    }
    for (; place > 0 && rating > ratings[place - 1]; place--) {
        best[place] = best[place - 1];
        ratings[place] = ratings[place - 1];
    }
    best[place] = *card;
    ratings[place] = rating;
}

static void countSeasonPacks(void) {
    int i;

    seasonPacks = 0;
    season_load();
    for (i = 0; i < season.rules.teamCount; i++) {
        if (season.rules.hasCards && season.teams[i].owner == team->profile + 1) {
            seasonPacks += season.teams[i].newPacks;
        }
    }
}

// The best cards go where the other team has its pictures, as the page is only open without a match.
void cardInventoryMenu_open(int number) {
    int ratings[BEST_CARDS];
    int i;
    int k;

    team = &cardTeams[number];
    isAchievements = isTrading = isAsking = FALSE;
    typeCursor = 0;
    bestCount = 0;
    countSpares();
    for (i = 0; i < CARD_COUNT; i++) {
        for (k = 0; k < CARD_KIND_COUNT; k++) {
            if (ultimateTeam_has(team->profile, i, (CARD_KIND)k)) {
                Card card;

                card.number = i;
                card.kind = k;
                addToBest(&card, ratings);
            }
        }
    }
    for (i = 0; i < bestCount; i++) {
        cardPictures_loadCard(CARD_PLACE(number ^ 1, i), best[i].number);
    }
    countSeasonPacks();
    achievementsPage_open(team->profile);
    playModsMenuSound(MENU_SFX_OPEN);
}

BOOL cardInventoryMenu_update(u16 pressed, u16 repeated) {
    if (isTrading) {
        updateTrade(pressed, repeated);
        return FALSE;
    }
    if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return TRUE;
    }
    if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        isAchievements = !isAchievements;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (isAchievements) {
        achievementsPage_update(repeated);
    } else if (pressed & INPUT_BUTTON_X) {
        isTrading = TRUE;
        playModsMenuSound(MENU_SFX_OPEN);
    }
    return FALSE;
}

// ---- Drawing ----

static f32 getRowY(int row) {
    return WINDOW_Y + MENU_WINDOW_TOP + (row + 0.5f) * ROW_PITCH;
}

static void drawStripe(f32 x, int row) {
    if (row % 2 == 0) {
        screenDraw_rect(x + MENU_WINDOW_SIDE, getRowY(row) - 0.5f * ROW_PITCH, WINDOW_WIDTH - 2.0f * MENU_WINDOW_SIDE, ROW_PITCH,
                        MENU_WINDOW_STRIPE);
    }
}

static void drawItems(void) {
    static const char* const names[ITEMS] = { "Dust", "Ultimate Team packs", "Season packs", "Duplicates" };
    int numbers[ITEMS];
    char text[16];
    int i;

    numbers[0] = ultimateTeam_getDust(team->profile);
    numbers[1] = ultimateTeam_getPacks(team->profile);
    numbers[2] = seasonPacks;
    numbers[3] = countAllSpares();
    menuDraw_window(ITEMS_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(team->name, ITEMS_X + 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 240.0f);
    for (i = 0; i < ITEMS; i++) {
        drawStripe(ITEMS_X, i);
        menuDraw_text(names[i], ITEMS_X + 24.0f, getRowY(i), 11.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
        menuFrame_writeNumber(text, numbers[i]);
        menuDraw_text(text, ITEMS_X + WINDOW_WIDTH - 24.0f, getRowY(i), 12.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawKinds(void) {
    char text[16];
    int i;

    menuDraw_window(KINDS_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("Cards", KINDS_X + 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_countAll(team->profile)), " of "), ALL_CARDS);
    menuDraw_text(text, KINDS_X + WINDOW_WIDTH - 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    for (i = 0; i < CARD_KIND_COUNT; i++) {
        int count = ultimateTeam_count(team->profile, (CARD_KIND)i);
        f32 y = getRowY(i);

        drawStripe(KINDS_X, i);
        menuDraw_text(cardDraw_getKindName((CARD_KIND)i), KINDS_X + 24.0f, y, 11.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
        screenDraw_rect(BAR_X, y - 4.0f, BAR_WIDTH, 8.0f, 0x0A2250FF);
        screenDraw_rect(BAR_X, y - 4.0f, BAR_WIDTH * count / CARD_COUNT, 8.0f, cardDraw_getKindColor((CARD_KIND)i));
        menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(text, count), " of "), CARD_COUNT);
        menuDraw_text(text, KINDS_X + WINDOW_WIDTH - 24.0f, y, 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawBest(int frame) {
    int i;

    menuDraw_window(ITEMS_X, BEST_Y, KINDS_X + WINDOW_WIDTH - ITEMS_X, BEST_HEIGHT);
    menuDraw_text("Best Cards", ITEMS_X + 22.0f, BEST_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    if (bestCount == 0) {
        menuDraw_text("Your cards show up here once you open a pack.", 320.0f, BEST_Y + 84.0f, 12.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 0; i < bestCount; i++) {
        CardPose pose;

        cardDraw_setPose(&pose, 320.0f + (i - 0.5f * (bestCount - 1)) * BEST_PITCH, BEST_Y + 84.0f, BEST_CARD);
        cardDraw_card(&best[i], CARD_PLACE((team - cardTeams) ^ 1, i), &pose, frame, 0);
    }
}

void cardInventoryMenu_draw(int frame) {
    static const FooterItem achievementsFooter[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_B, "Back" } };
    static const FooterItem footer[] = { { FOOTER_X, "Duplicates to Dust" }, { FOOTER_B, "Back" } };

    if (isTrading) {
        drawTrade();
        return;
    }
    menuFrame_drawHeader(isAchievements ? "Achievements" : "Inventory", ICON_TEAMS);
    menuFrame_drawPageArrows();
    if (isAchievements) {
        achievementsPage_draw();
    } else {
        drawItems();
        drawKinds();
        drawBest(frame);
    }
    if (isAchievements) {
        menuFrame_drawFooter(achievementsFooter, ARRAY_COUNT(achievementsFooter));
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    }
}

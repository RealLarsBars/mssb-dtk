#include "menus/mods_menu/card_club_menu.h"
#include "main/mods/achievements.h"
#include "main/mods/character_names.h"
#include "main/mods/doubles.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "main/ui/spani_default.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_pictures.h"
#include "menus/mods_menu/season.h"
#include "menus/mods_menu/card_club.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "string.h"

// Pictures of UI_TAG_GLYPH_SHEETS
#define ICON_TEAMS 30
#define ICON_PLAYER_1 208 // P1, then P2 to P4
#define ICON_ARROW_UP 346

typedef enum _CLUB_ROW {
    CLUB_ROW_OWNER, // whose cards the team plays with
    CLUB_ROW_PLAY,
    CLUB_ROW_TEAM,
    CLUB_ROW_CARDS,
    CLUB_ROW_SHOP, // the season has its packs here right away
    CLUB_ROW_TRADE,
    CLUB_ROW_INVENTORY,
    CLUB_ROW_COUNT
} CLUB_ROW;

typedef enum _SHOP_ROW { SHOP_ROW_OPEN, SHOP_ROW_BUY, SHOP_ROW_COUNT } SHOP_ROW;

#define WINDOW_X 110.0f
#define WINDOW_Y 46.0f
#define WINDOW_WIDTH 420.0f
#define ROW_PITCH 27.0f
#define OWNERS_X 222.0f
#define OWNERS_WIDTH 280.0f
#define PLAYER_TAG_PITCH 30.0f
#define TEAM_Y 318.0f
#define TEAM_PITCH 66.0f
#define TEAM_CARD 90.0f
#define WRAPPER_Y 258.0f
#define WRAPPER_PITCH 130.0f
#define WRAPPER_HEIGHT 176.0f
#define HELP_Y 392.0f

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };

static CardTeam* team;
static int cursor;
static BOOL hasTeam;
static BOOL isHome;
static BOOL hasMates; // the team can take the cards of another teammate instead
static int lastNumber = -1; // the team that had the page open last
static BOOL isShop; // its page is open
static int shopCursor;
static const char* warning; // about the last button, or NULL
static char earned[160];

static BOOL isShown(CLUB_ROW row) {
    if (row == CLUB_ROW_OWNER) {
        return hasMates;
    }
    return isHome || (row != CLUB_ROW_TEAM && row != CLUB_ROW_TRADE && row != CLUB_ROW_INVENTORY);
}

void cardClubMenu_setHome(BOOL isOpenAlone) {
    isHome = isOpenAlone;
    isShop = FALSE;
    cursor = CLUB_ROW_PLAY;
    lastNumber = -1;
}

static void openShop(void) {
    static const u8 wrappers[WRAPPERS_SHOWN] = { 0, 1, 2 };

    isShop = TRUE;
    shopCursor = cardClub_getPacks(team - cardTeams) > 0 ? SHOP_ROW_OPEN : SHOP_ROW_BUY;
    cardPictures_loadWrappers(wrappers);
}

static const char* getSeasonHelp(void) {
    static char text[96];
    int packs = season.rules.gamePacks;

    if (packs == 0) {
        return "This season has no more packs than the first ones.";
    }
    menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Season packs, only for this season. You get "), packs),
                     " more after each game.");
    return text;
}

// Packs are the first thing to do.
static CLUB_ROW getFirstRow(void) {
    return cardClub_getPacks(team - cardTeams) > 0 ? CLUB_ROW_SHOP : CLUB_ROW_PLAY;
}

static void loadPictures(void) {
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        team->places[i] = CARD_PLACE(team - cardTeams, i);
    }
    cardTeamMenu_loadPictures(team);
}

static void pickBestTeam(void) {
    cardTeamMenu_pickBestOfClub(team);
    cardClub_keepTeam(team - cardTeams);
}

void cardClubMenu_open(int number) {
    s8 mates[PAD_MAX_CONTROLLERS];

    team = &cardTeams[number];
    warning = NULL;
    hasMates = !isHome && !cardClub_isSeason() && doubles_isOn() && profiles_getForTeam(number, mates) > 1;
    cardClub_start(number);
    hasTeam = cardClub_loadTeam(number);
    if (!hasTeam && cardClub_countForTeam(number) >= TEAM_CARDS) {
        pickBestTeam();
        hasTeam = TRUE;
    }
    if (hasTeam) {
        loadPictures();
    }
    if (isShop) {
        openShop(); // after a pack from there
    } else if (hasMates && (number != lastNumber || cursor == CLUB_ROW_OWNER)) {
        cursor = CLUB_ROW_OWNER;
    } else if (!isHome || !hasTeam) {
        cursor = getFirstRow();
    }
    lastNumber = number;
    if (!cardClub_isSeason() && ultimateTeam_getEarnedDust(team->profile) != 0) {
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(earned, "Your last game earned "),
                                               ultimateTeam_getEarnedDust(team->profile)), ultimateTeam_isPackEarned() ? " bonus dust." : " dust.");
        warning = earned;
    }
}

BOOL cardClubMenu_hasTeam(void) {
    return hasTeam;
}

const char* cardClubMenu_getNews(void) {
    char* end = earned;
    int count = 0;
    int i;

    earned[0] = '\0';
    if (ultimateTeam_isPackEarned()) {
        end = menuFrame_append(end, "Everyone earned an Ultimate Team pack.");
    }
    for (i = 0; i < PROFILE_COUNT; i++) {
        if (ultimateTeam_getEarnedDust(i) == 0) {
            continue;
        }
        end = menuFrame_append(end, count++ != 0 ? ", " : ultimateTeam_isPackEarned() ? " Bonus dust for " : "Ultimate Team dust for ");
        end = menuFrame_writeNumber(menuFrame_append(menuFrame_append(end, profiles_getName(i)), " "), ultimateTeam_getEarnedDust(i));
    }
    return earned;
}

static void deny(const char* reason) {
    warning = reason;
    playModsMenuSound(MENU_SFX_DENIED);
}

static CLUB_ACTION openPack(void) {
    if (cardClub_getPacks(team - cardTeams) > 0) {
        return CLUB_ACTION_OPEN_PACK;
    }
    deny(cardClub_isSeason() ? getSeasonHelp()
                             : "No packs are waiting. Finish a 9 inning game against another person to earn one.");
    return CLUB_ACTION_NONE;
}

static CLUB_ACTION chooseRow(void) {
    switch (cursor) {
    case CLUB_ROW_OWNER:
        cursor = getFirstRow();
        playModsMenuSound(MENU_SFX_CURSOR);
        return CLUB_ACTION_NONE;
    case CLUB_ROW_SHOP:
        if (cardClub_isSeason()) {
            return openPack();
        }
        openShop();
        playModsMenuSound(MENU_SFX_OPEN);
        return CLUB_ACTION_NONE;
    case CLUB_ROW_INVENTORY:
        return CLUB_ACTION_INVENTORY;
    }
    if (!hasTeam) {
        deny(cardClub_isSeason() ? "Open your packs first. You need 15 cards for a team."
                                 : "Open your packs in the Pack Shop first. You need 15 cards for a team.");
        return CLUB_ACTION_NONE;
    }
    return cursor == CLUB_ROW_PLAY    ? CLUB_ACTION_PLAY
           : cursor == CLUB_ROW_TEAM  ? CLUB_ACTION_TEAM
           : cursor == CLUB_ROW_TRADE ? CLUB_ACTION_TRADE
                                      : CLUB_ACTION_CARDS;
}

static CLUB_ACTION updateShop(u16 pressed, u16 repeated) {
    if (pressed & INPUT_BUTTON_B) {
        isShop = FALSE;
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if ((pressed & INPUT_BUTTON_A) && shopCursor == SHOP_ROW_OPEN) {
        return openPack();
    } else if (pressed & INPUT_BUTTON_A) {
        if (ultimateTeam_buyPack(team->profile)) {
            shopCursor = SHOP_ROW_OPEN;
            playModsMenuSound(MENU_SFX_CONFIRM);
        } else {
            deny("Not enough dust. Turn duplicates into dust in the Inventory.");
        }
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        shopCursor ^= 1;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return CLUB_ACTION_NONE;
}

CLUB_ACTION cardClubMenu_update(u16 pressed, u16 repeated) {
    if (pressed != 0) {
        warning = NULL;
    }
    if (isShop) {
        return updateShop(pressed, repeated);
    }
    if (pressed & INPUT_BUTTON_B) {
        return CLUB_ACTION_BACK;
    }
    if ((isHome || hasMates) && (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R))) {
        return (pressed & INPUT_TRIGGER_L) ? CLUB_ACTION_LAST_PROFILE : CLUB_ACTION_NEXT_PROFILE;
    }
    if (cursor == CLUB_ROW_OWNER && (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT))) {
        return (repeated & INPUT_BUTTON_LEFT) ? CLUB_ACTION_LAST_PROFILE : CLUB_ACTION_NEXT_PROFILE;
    }
    if (pressed & INPUT_BUTTON_START) {
        cursor = CLUB_ROW_PLAY;
        return chooseRow();
    }
    if (pressed & INPUT_BUTTON_A) {
        return chooseRow();
    }
    if ((pressed & INPUT_BUTTON_X) && hasTeam) {
        pickBestTeam();
        loadPictures();
        warning = "Your strongest nine of all your cards.";
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        do {
            cursor = (cursor + CLUB_ROW_COUNT + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % CLUB_ROW_COUNT;
        } while (!isShown((CLUB_ROW)cursor));
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return CLUB_ACTION_NONE;
}

// ---- Drawing ----

static void writePacks(char* text) {
    menuFrame_append(menuFrame_writeNumber(text, cardClub_getPacks(team - cardTeams)), " to open");
}

static void writeValue(CLUB_ROW row, char* text) {
    text[0] = '\0';
    switch (row) {
    case CLUB_ROW_SHOP:
        writePacks(text);
        break;
    case CLUB_ROW_CARDS:
        if (cardClub_isSeason()) {
            menuFrame_append(menuFrame_writeNumber(text, cardClub_countForTeam(team - cardTeams)), " cards");
        } else {
            menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_countAll(team->profile)), " of 490");
        }
        break;
    case CLUB_ROW_INVENTORY:
        menuFrame_append(menuFrame_writeNumber(text, achievements_count(team->profile)), " of 16");
        break;
    }
}

// Before a match, the controllers that the page belongs to. Returns where the name goes.
static f32 drawPlayers(f32 x, f32 y) {
    int number = team - cardTeams;
    int count = isHome || cardClub_isSeason() ? 0 : doubles_isOn() ? doubles_getPlayerCount(number) : 1;
    int i;

    for (i = 0; i < count; i++) {
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, ICON_PLAYER_1 + (doubles_isOn() ? doubles_getPort(number, i) : number), x + 10.0f, y,
                        17.0f, 0, COLOR_WHITE);
        x += PLAYER_TAG_PITCH;
    }
    return x;
}

static void drawWindow(int rows) {
    char text[32];
    f32 nameX;

    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, MENU_WINDOW_TOP + rows * ROW_PITCH + MENU_WINDOW_BOTTOM);
    nameX = drawPlayers(WINDOW_X + 22.0f, WINDOW_Y + 15.0f);
    menuFrame_append(menuFrame_append(text, team->name), cardClub_isSeason() ? "" : "'S TEAM");
    menuDraw_text(text, nameX, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, WINDOW_X + 290.0f - nameX);
    if (!cardClub_isSeason()) {
        menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_getDust(team->profile)), " dust");
        menuDraw_text(text, WINDOW_X + WINDOW_WIDTH - 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawRow(int place, const char* name, const char* value, BOOL isSelected) {
    f32 y = WINDOW_Y + MENU_WINDOW_TOP + (place + 0.5f) * ROW_PITCH;

    if (isSelected) {
        menuDraw_orangePill(WINDOW_X + 16.0f, y, WINDOW_WIDTH - 32.0f, ROW_PITCH - 5.0f);
    }
    menuDraw_text(name, WINDOW_X + 36.0f, y, 13.0f, &menuValueText, MENU_TEXT_LEFT, 270.0f);
    menuDraw_text(value, WINDOW_X + WINDOW_WIDTH - 36.0f, y, 12.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

// Every teammate's name, with the one whose cards are in use marked
static void drawOwners(int place) {
    f32 y = WINDOW_Y + MENU_WINDOW_TOP + (place + 0.5f) * ROW_PITCH;
    s8 mates[PAD_MAX_CONTROLLERS];
    int count = profiles_getForTeam(team - cardTeams, mates);
    f32 width = OWNERS_WIDTH / count;
    int i;

    menuDraw_pill(OWNERS_X, y, OWNERS_WIDTH, ROW_PITCH - 5.0f, 0x10588EFF);
    for (i = 0; i < count; i++) {
        BOOL isChosen = mates[i] == team->profile;

        if (isChosen) {
            menuDraw_orangePill(OWNERS_X + i * width + 1.0f, y, width - 2.0f, ROW_PITCH - 7.0f);
        }
        menuDraw_text(profiles_getName(mates[i]), OWNERS_X + (i + 0.5f) * width, y, 10.0f, &menuValueText, MENU_TEXT_CENTER,
                      width - 12.0f);
    }
    if (cursor == CLUB_ROW_OWNER) {
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, ICON_ARROW_UP, OWNERS_X - 9.0f, y, 14.0f, 3, COLOR_WHITE);
        screenDraw_icon(UI_TAG_GLYPH_SHEETS, ICON_ARROW_UP, OWNERS_X + OWNERS_WIDTH + 9.0f, y, 14.0f, 1, COLOR_WHITE);
    }
}

static void drawRows(void) {
    static const char* const names[CLUB_ROW_COUNT] = { "Team", "Play", "Edit Team", "My Cards", "Pack Shop", "Trade Cards", "Inventory and Achievements" };
    char text[32];
    int place = 0;
    int i;

    drawWindow((isHome ? CLUB_ROW_COUNT - 1 : CLUB_ROW_COUNT - 4) + hasMates);
    for (i = 0; i < CLUB_ROW_COUNT; i++) {
        if (isShown((CLUB_ROW)i)) {
            if (i == CLUB_ROW_OWNER) {
                drawRow(place, names[i], "", FALSE);
                drawOwners(place++);
                continue;
            }
            writeValue((CLUB_ROW)i, text);
            drawRow(place++, cardClub_isSeason() && i == CLUB_ROW_SHOP ? "Season Packs" : names[i], text, i == cursor);
        }
    }
}

static void drawTeam(int frame) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        int card = team->order[i];
        f32 x = 320.0f + (i - PLAYERS_PER_TEAM / 2) * TEAM_PITCH;
        CardPose pose;

        cardDraw_setPose(&pose, x, TEAM_Y, TEAM_CARD);
        cardDraw_card(&team->cards[card], team->places[card], &pose, frame, 0);
        menuDraw_orangePill(x - 19.0f, TEAM_Y + 42.0f, 38.0f, 15.0f);
        menuDraw_text(positionNames[cardTeamMenu_getPosition(team, card)], x, TEAM_Y + 42.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER,
                      0.0f);
    }
}

static void drawHelp(const char* text) {
    menuDraw_text(warning != NULL ? warning : text, 320.0f, HELP_Y, 10.0f, warning != NULL ? &menuSelectedText : &helpText,
                  MENU_TEXT_CENTER, 600.0f);
}

static void drawShop(void) {
    static const FooterItem footer[] = { { FOOTER_A, "Choose" }, { FOOTER_B, "Back" } };
    char text[32];
    int i;

    menuFrame_drawHeader("Pack Shop", ICON_TEAMS);
    drawWindow(SHOP_ROW_COUNT);
    writePacks(text);
    drawRow(SHOP_ROW_OPEN, "Open a Pack", text, shopCursor == SHOP_ROW_OPEN);
    menuFrame_append(menuFrame_writeNumber(text, ULTIMATE_PACK_PRICE), " dust");
    drawRow(SHOP_ROW_BUY, "Buy a Pack", text, shopCursor == SHOP_ROW_BUY);
    for (i = 0; i < WRAPPERS_SHOWN; i++) {
        CardPose pose;

        if (cardPictures_isReady() && cardPictures_getWrapper(i) != NULL) {
            cardDraw_setPose(&pose, 320.0f + (i - WRAPPERS_SHOWN / 2) * WRAPPER_PITCH, WRAPPER_Y, WRAPPER_HEIGHT);
            cardDraw_wrapper(i, &pose, 0.0f, "");
        }
    }
    drawHelp(shopCursor == SHOP_ROW_OPEN && ultimateTeam_getTopPacks(team->profile) != 0
                 ? "Your season reward is first, a pack with a card rated 88 or higher."
             : shopCursor == SHOP_ROW_OPEN ? "Packs from every mode wait here. 9 innings against a person earn one."
                                         : "Beating people, home runs and shutouts earn dust. So do duplicates, in the Inventory.");
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

void cardClubMenu_draw(int frame) {
    static const FooterItem footer[] = { { FOOTER_A, "Choose" }, { FOOTER_B, "Back" }, { FOOTER_X, "Best Team" } };
    static const char* const help[CLUB_ROW_COUNT] = {
        "Choose whose Ultimate Team your side plays with. Left and right change it.",
        "Set up your nine and your batting order, then play.",
        "Put your cards on the field and set the batting order.",
        "Look at your cards, put them on your team or upgrade them.",
        "Open the packs that you earned, or buy more with dust.",
        "Swap cards with another profile.",
        "Everything you own, and your achievements.",
    };
    const char* text = help[cursor];

    if (isShop) {
        drawShop();
        return;
    }
    if (cardClub_isSeason() && cursor == CLUB_ROW_SHOP) {
        text = getSeasonHelp();
    } else if (cardClub_isSeason() && cursor == CLUB_ROW_CARDS) {
        text = "Look at your cards of this season and put them on your team.";
    } else if (isHome && cursor == CLUB_ROW_PLAY) {
        text = "Play with this team. Pick the players and the series first.";
    }
    menuFrame_drawHeader(cardClub_isSeason() ? "Season Cards" : "Ultimate Team", ICON_TEAMS);
    if (hasMates && cursor == CLUB_ROW_PLAY) {
        text = "Your side plays with this team. Go up to play with a teammate's.";
    }
    if (isHome || hasMates) {
        menuFrame_drawPageArrows();
    }
    drawRows();
    if (hasTeam) {
        drawTeam(frame);
    }
    drawHelp(text);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer) - !hasTeam);
}

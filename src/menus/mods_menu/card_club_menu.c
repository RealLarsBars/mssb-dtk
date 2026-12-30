#include "menus/mods_menu/card_club_menu.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/team_management/roster_data.h"
#include "main/ui/spani_default.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_pictures.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "string.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

typedef enum _CLUB_ROW { CLUB_ROW_PLAY, CLUB_ROW_OPEN, CLUB_ROW_BUY, CLUB_ROW_CARDS, CLUB_ROW_COUNT } CLUB_ROW;

#define WINDOW_X 110.0f
#define WINDOW_Y 58.0f
#define WINDOW_WIDTH 420.0f
#define ROW_PITCH 36.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP + 0.5f * ROW_PITCH)
#define TEAM_Y 318.0f
#define TEAM_PITCH 66.0f
#define TEAM_CARD 90.0f
#define HELP_Y 392.0f

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };

static CardTeam* team;
static int cursor;
static BOOL hasTeam;
static const char* warning; // about the last button, or NULL
static char earned[40];

static void loadPictures(void) {
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        team->places[i] = CARD_PLACE(team - cardTeams, i);
        cardPictures_loadCard(team->places[i], team->cards[i].number);
    }
}

static void pickBestTeam(void) {
    cardTeamMenu_pickBestOfClub(team);
    ultimateTeam_keepTeam(team->profile, team);
}

void cardClubMenu_open(int number) {
    team = &cardTeams[number];
    warning = NULL;
    ultimateTeam_start(team->profile);
    hasTeam = ultimateTeam_loadTeam(team->profile, team);
    if (!hasTeam && ultimateTeam_countForTeam(team->profile) >= TEAM_CARDS) {
        pickBestTeam();
        hasTeam = TRUE;
    }
    if (hasTeam) {
        loadPictures();
    }
    cursor = ultimateTeam_getPacks(team->profile) > 0 ? CLUB_ROW_OPEN : CLUB_ROW_PLAY;
    if (ultimateTeam_getEarnedDust() != 0) {
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(earned, "Your last game earned "), ultimateTeam_getEarnedDust()), " dust.");
        warning = earned;
    }
}

static void deny(const char* reason) {
    warning = reason;
    playModsMenuSound(MENU_SFX_DENIED);
}

static CLUB_ACTION chooseRow(void) {
    switch (cursor) {
    case CLUB_ROW_PLAY:
        if (hasTeam) {
            return CLUB_ACTION_PLAY;
        }
        deny("Open your packs first. You need 15 cards for a team.");
        break;
    case CLUB_ROW_OPEN:
        if (ultimateTeam_getPacks(team->profile) > 0) {
            return CLUB_ACTION_OPEN_PACK;
        }
        deny("No packs are waiting. Finish a 9 inning game against another person to earn one.");
        break;
    case CLUB_ROW_BUY:
        if (ultimateTeam_buyPack(team->profile)) {
            cursor = CLUB_ROW_OPEN;
            playModsMenuSound(MENU_SFX_CONFIRM);
        } else {
            deny("Not enough dust. Turn spare copies into dust in My Cards.");
        }
        break;
    case CLUB_ROW_CARDS:
        if (hasTeam) {
            return CLUB_ACTION_CARDS;
        }
        deny("Open your packs first.");
        break;
    }
    return CLUB_ACTION_NONE;
}

CLUB_ACTION cardClubMenu_update(u16 pressed, u16 repeated) {
    CLUB_ACTION action = CLUB_ACTION_NONE;

    if (pressed != 0) {
        warning = NULL;
    }
    if (pressed & INPUT_BUTTON_B) {
        action = CLUB_ACTION_BACK;
    } else if (pressed & INPUT_BUTTON_START) {
        cursor = CLUB_ROW_PLAY;
        action = chooseRow();
    } else if (pressed & INPUT_BUTTON_A) {
        action = chooseRow();
    } else if ((pressed & INPUT_BUTTON_X) && hasTeam) {
        pickBestTeam();
        loadPictures();
        warning = "Your strongest nine of all your cards.";
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        cursor = (cursor + CLUB_ROW_COUNT + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % CLUB_ROW_COUNT;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return action;
}

// ---- Drawing ----

static void writeValue(CLUB_ROW row, char* text) {
    text[0] = '\0';
    switch (row) {
    case CLUB_ROW_OPEN:
        menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_getPacks(team->profile)), " waiting");
        break;
    case CLUB_ROW_BUY:
        menuFrame_append(menuFrame_writeNumber(text, ULTIMATE_PACK_PRICE), " dust");
        break;
    case CLUB_ROW_CARDS:
        menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_countAll(team->profile)), " of 490");
        break;
    }
}

static void drawRows(void) {
    static const char* const names[CLUB_ROW_COUNT] = { "Play", "Open a Pack", "Buy a Pack", "My Cards" };
    char text[32];
    int i;

    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, MENU_WINDOW_TOP + CLUB_ROW_COUNT * ROW_PITCH + MENU_WINDOW_BOTTOM);
    menuDraw_text(team->name, WINDOW_X + 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 200.0f);
    menuFrame_append(menuFrame_writeNumber(text, ultimateTeam_getDust(team->profile)), " dust");
    menuDraw_text(text, WINDOW_X + WINDOW_WIDTH - 22.0f, WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    for (i = 0; i < CLUB_ROW_COUNT; i++) {
        f32 y = ROWS_Y + i * ROW_PITCH;

        if (i == cursor) {
            menuDraw_orangePill(WINDOW_X + 16.0f, y, WINDOW_WIDTH - 32.0f, ROW_PITCH - 6.0f);
        }
        menuDraw_text(names[i], WINDOW_X + 36.0f, y, 13.0f, &menuValueText, MENU_TEXT_LEFT, 0.0f);
        writeValue((CLUB_ROW)i, text);
        menuDraw_text(text, WINDOW_X + WINDOW_WIDTH - 36.0f, y, 12.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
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

void cardClubMenu_draw(int frame) {
    static const FooterItem footer[] = { { FOOTER_A, "Choose" }, { FOOTER_B, "Back" }, { FOOTER_X, "Best team" } };
    static const char* const help[CLUB_ROW_COUNT] = {
        "Set up your nine and your batting order, then play.",
        "9 inning games against another person earn a pack, shorter ones dust.",
        "Dust buys packs. Turn spare copies into dust in My Cards.",
        "Look at your cards, put them on your team or upgrade them.",
    };

    menuFrame_drawHeader("Ultimate Team", ICON_TEAMS);
    drawRows();
    if (hasTeam) {
        drawTeam(frame);
    }
    menuDraw_text(warning != NULL ? warning : help[cursor], 320.0f, HELP_Y, 10.0f, warning != NULL ? &menuSelectedText : &helpText,
                  MENU_TEXT_CENTER, 600.0f);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer) - !hasTeam);
}

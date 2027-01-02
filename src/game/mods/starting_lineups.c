#include "game/mods/starting_lineups.h"
#include "game/camera/camera.h"
#include "game/camera/camera_script.h"
#include "game/hud/hud_scoreboard.h"
#include "game/hud/match_hud_state.h"
#include "game/match_setup/game_logic_types.h"
#include "game/match_setup/match_loading.h"
#include "game/match_setup/scene_skip.h"
#include "game/mods/match_cards.h"
#include "game/mods/match_mods.h"
#include "game/replay/replay_inputs.h"
#include "main/team_management/character_tables.h"
#include "main/mods/card_draw.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/new_parks.h"
#include "main/mods/profiles.h"
#include "main/mods/stadium_names.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "string.h"

#define SLIDE_FRAMES 14
#define SLIDE_DISTANCE 330.0f

#define PICTURE_FACES 153
#define PICTURE_VS 171 // of the HUD's text

#define LOGO_Y 48.0f
#define LOGO_SCALE 0.8f
#define LOGO_CENTER_X 77.0f // from its top left corner, which is where the game places it
#define LOGO_CENTER_Y 28.0f
#define VS_HEIGHT 44.0f
#define PANEL_Y 94.0f
#define PANEL_WIDTH 300.0f
#define PANEL_HEIGHT 336.0f
#define ROW_HEIGHT ((PANEL_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / PLAYERS_PER_TEAM)
#define FACE_SIZE 27.0f
#define NUMBER_X 27.0f
#define FACE_X 55.0f
#define NAME_X 77.0f
#define NAME_WIDTH 118.0f
#define POSITION_X 213.0f
#define LONE_POSITION_X 262.0f // when nobody has an average yet
#define AVERAGE_X 281.0f
#define TEXT_SIZE 10.5f
#define SMALL_TEXT_SIZE 8.5f
#define RECORD_Y 82.0f
#define TOUR_TEXT_Y 424.0f
#define TOUR_TEXT_LEFT 34.0f
#define TOUR_TEXT_RIGHT 606.0f
#define TOUR_NAME_SIZE 20.0f
#define RECORD_WIDTH 150.0f
#define CHOSEN_COLOR 0xFF9A2E70
#define CARDS_HINT_Y 438.0f

static const MenuTextStyle headerText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle numberText = { 0xFFE9A0FF, 0xF2A02CFF, FALSE, TRUE };
static const MenuTextStyle nameText = { 0xFFFFFFFF, 0xE4EAF2FF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0xC8D2DEFF, 0xB0BCCCFF, FALSE, TRUE };

#define CARDS_LEAST_FRAMES 30 // so that the button that ends the tour doesn't end the cards too
#define CARDS_MOST_FRAMES 1200
#define TOUR_BUTTONS (INPUT_BUTTON_START | INPUT_BUTTON_B | INPUT_BUTTON_A)

static int shownFrames;
static int cardFrames;
static E(u8, BOOL) isTour; // the flight over the park, before the cards come in
static E(u8, BOOL) isLoaded;
static E(u8, BOOL) isAverageShown;

BOOL startingLineups_isUsed(void) {
    return mods_isMatch() && g_d_GameSettings.GameModeSelected != GAME_TYPE_DEMO;
}

static int getCharacter(int side, int slot) {
    int player = g_GameLogic.battingOrderAndPositionMapping[side][slot][0];
    int character = player >= 0 && player < PLAYERS_PER_TEAM
                        ? inMemRoster[side ^ g_GameLogic.team0IsHome][player].stats.CharID
                        : -1;

    return character < NUM_CHOOSABLE_CHARACTERS ? character : -1;
}

// The profile of a side's player, or PROFILE_NONE
static int getProfile(int side) {
    int team = side ^ g_GameLogic.team0IsHome;

    return g_GameLogic.teamIsCPU[team] ? PROFILE_NONE : profiles_getShownForTeam(g_GameLogic.teamPort[team]);
}

// The one in the title: in Doubles, a team plays with the Ultimate Team that it chose, which isn't always the first player's.
static int getTitleProfile(int side) {
    int team = side ^ g_GameLogic.team0IsHome;
    int port = g_GameLogic.teamPort[team];
    s8 mates[PAD_MAX_CONTROLLERS];
    int i;

    if (cardBox_isUltimate() && !g_GameLogic.teamIsCPU[team] && port >= 0 && port < TEAMS_PER_GAME) {
        for (i = profiles_getForTeam(port, mates) - 1; i >= 0; i--) {
            if (mates[i] == cardTeams[port].profile) {
                return mates[i];
            }
        }
    }
    return getProfile(side);
}

// The profile's stats of a character, or NULL
static const CareerStats* getCareer(int side, int character) {
    int profile = getProfile(side);

    return profile != PROFILE_NONE && character >= 0 ? &profiles[profile].stats[character] : NULL;
}

static BOOL hasAverages(void) {
    int side;
    int slot;

    for (side = 0; side < TEAMS_PER_GAME; side++) {
        for (slot = 1; slot <= PLAYERS_PER_TEAM; slot++) {
            const CareerStats* career = getCareer(side, getCharacter(side, slot));

            if (career != NULL && careerStats_getAverage(career) >= 0) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static const Card* getCard(int side, int slot) {
    int player = g_GameLogic.battingOrderAndPositionMapping[side][slot][0];

    return player >= 0 && player < PLAYERS_PER_TEAM ? cardBox_getPlayer(side ^ g_GameLogic.team0IsHome, player) : NULL;
}

// The kind of the card under the name, and its rating on the right
static void drawCard(const Card* card, f32 x, f32 y) {
    MenuTextStyle style = numberText;
    char text[8];

    if (card->kind != CARD_NORMAL) {
        style.top = style.bottom = cardDraw_getKindColor((CARD_KIND)card->kind);
        menuDraw_text(cardDraw_getKindName((CARD_KIND)card->kind), x + NAME_X, y + 7.0f, SMALL_TEXT_SIZE, &style, MENU_TEXT_LEFT, 0.0f);
    }
    menuFrame_writeNumber(text, cardBox_rate(card));
    menuDraw_text(text, x + AVERAGE_X, y, TEXT_SIZE + 1.0f, card->kind != CARD_NORMAL ? &style : &nameText, MENU_TEXT_RIGHT, 0.0f);
}

static void drawPlayer(int side, int slot, f32 x, f32 y) {
    int character = getCharacter(side, slot);
    int position = g_GameLogic.battingOrderAndPositionMapping[side][slot][1];
    const Card* card = getCard(side, slot);
    const CareerStats* career = card == NULL ? getCareer(side, character) : NULL;
    int earnedRunAverage =
        position == FIELDING_POSITION_PITCHER && career != NULL ? careerStats_getEarnedRunAverage(career) : -1;
    BOOL hasLine = earnedRunAverage >= 0 || (card != NULL && card->kind != CARD_NORMAL);
    f32 nameY = hasLine ? y - 6.0f : y;
    char text[16];

    if (character < 0) {
        return;
    }
    text[0] = '0' + slot;
    text[1] = '\0';
    menuDraw_text(text, x + NUMBER_X, y, TEXT_SIZE + 1.0f, &numberText, MENU_TEXT_CENTER, 0.0f);
    screenDraw_icon(UI_TAG_GLYPH_SHEETS, PICTURE_FACES + character, x + FACE_X, y, FACE_SIZE, 0, COLOR_WHITE);
    menuDraw_text(characterNames[character], x + NAME_X, nameY, TEXT_SIZE, &nameText, MENU_TEXT_LEFT, NAME_WIDTH);
    if (earnedRunAverage >= 0) {
        strcpy(text, "ERA ");
        careerStats_writeHundredths(earnedRunAverage, text + strlen(text));
        menuDraw_text(text, x + NAME_X, y + 7.0f, SMALL_TEXT_SIZE, &quietText, MENU_TEXT_LEFT, 0.0f);
    }
    if (position >= 0 && position < PLAYERS_PER_TEAM) {
        menuDraw_text(positionNames[position], x + (isAverageShown || card != NULL ? POSITION_X : LONE_POSITION_X), y, TEXT_SIZE,
                      &numberText, MENU_TEXT_CENTER, 0.0f);
    }
    if (card != NULL) {
        drawCard(card, x, y);
    }
    if (career != NULL && careerStats_getAverage(career) >= 0) {
        careerStats_writeAverage(careerStats_getAverage(career), text);
        menuDraw_text(text, x + AVERAGE_X, y, TEXT_SIZE, &quietText, MENU_TEXT_RIGHT, 0.0f);
    }
}

void startingLineups_drawLogo(int side, f32 centerX, f32 centerY, f32 scale) {
    const LogoInfoStruct* logo = &g_GameLogic.logo[side];

    screenDraw_element(side == 0 ? MATCH_UI_TAG_LOGO_TEAM_0 : MATCH_UI_TAG_LOGO_TEAM_1,
                       teamLogoElements[logo->captain][0], logo->variationID, centerX - LOGO_CENTER_X * scale,
                       centerY - LOGO_CENTER_Y * scale, scale, scale, COLOR_WHITE);
}

void startingLineups_drawSide(int side, f32 x, f32 y, int chosen) {
    f32 titleY = y + 15.0f;
    int profile = getTitleProfile(side);
    char title[32];
    int slot;

    strcpy(title, side == 0 ? "Visitors" : "Home Team");
    if (profile != PROFILE_NONE) {
        strcat(title, " - ");
        strcat(title, profiles_getName(profile));
    }
    menuDraw_window(x, y, PANEL_WIDTH, PANEL_HEIGHT);
    menuDraw_text(title, x + NUMBER_X - 5.0f, titleY, 11.0f, &headerText, MENU_TEXT_LEFT, 0.0f);
    if (matchCards_isUsed() || isAverageShown) {
        menuDraw_text(matchCards_isUsed() ? "OVR" : "AVG", x + AVERAGE_X, titleY, 10.0f, &headerText, MENU_TEXT_RIGHT, 0.0f);
    }
    y += MENU_WINDOW_TOP;
    for (slot = 1; slot <= PLAYERS_PER_TEAM; slot++, y += ROW_HEIGHT) {
        if (slot & 1) {
            screenDraw_rect(x + MENU_WINDOW_SIDE, y, PANEL_WIDTH - 2.0f * MENU_WINDOW_SIDE, ROW_HEIGHT,
                            MENU_WINDOW_STRIPE);
        }
        if (slot == chosen) {
            screenDraw_rect(x + MENU_WINDOW_SIDE, y, PANEL_WIDTH - 2.0f * MENU_WINDOW_SIDE, ROW_HEIGHT, CHOSEN_COLOR);
        }
        drawPlayer(side, slot, x, y + 0.5f * ROW_HEIGHT);
    }
}

static char* writeNumber(char* text, int number) {
    if (number >= 10) {
        text = writeNumber(text, number / 10);
    }
    *text++ = '0' + number % 10;
    *text = '\0';
    return text;
}

// All games between the two profiles, like "ALEX leads 3-2". Nothing before the first one.
static void drawHeadToHead(void) {
    int visitor = getProfile(0);
    int home = getProfile(1);
    const ProfileRecord* record;
    int most;
    int fewest;
    char text[48];
    char* end;

    if (visitor == PROFILE_NONE || home == PROFILE_NONE) {
        return;
    }
    record = &profiles[visitor].records[home];
    most = record->wins > record->losses ? record->wins : record->losses;
    fewest = record->wins + record->losses - most;
    if (most == 0) {
        return;
    }
    if (most == fewest) {
        strcpy(text, "All games ");
    } else {
        strcpy(text, profiles_getName(record->wins > record->losses ? visitor : home));
        strcat(text, " leads ");
    }
    end = writeNumber(text + strlen(text), most);
    *end++ = '-';
    writeNumber(end, fewest);
    menuDraw_text(text, 320.0f, RECORD_Y, TEXT_SIZE, &nameText, MENU_TEXT_CENTER, RECORD_WIDTH);
}

static void drawTour(void) {
    screenDraw_begin(MENU_DRAW_LAYER);
    menuDraw_text(stadiumNames_get(newParks_getStadium()), TOUR_TEXT_LEFT, TOUR_TEXT_Y, TOUR_NAME_SIZE, &nameText,
                  MENU_TEXT_LEFT, 0.0f);
    menuDraw_text("A: Skip Tour", TOUR_TEXT_RIGHT, TOUR_TEXT_Y, TEXT_SIZE, &nameText, MENU_TEXT_RIGHT, 0.0f);
}

static void drawLineups(void) {
    f32 away;

    // The same end as the logos: when the match goes on to its first batter.
    if (g_MatchHudState[MATCH_HUD_REMOVE_ALL] != 0 || g_GameLogic.gameStatus != GAME_STATUS_GAME_START_MOVIE ||
        g_GameLogic.gameStatusStep > 9) {
        removeCurrentDrawingItem();
        return;
    }
    if (sceneTransition.covered != 0 && shownFrames == 0) {
        return;
    }
    // startingLineups_updateTour does this once the players are loaded.
    if (isTour && !isLoaded && checkForButtonPressToSkip(SKIP_INPUT_PRESSED, TOUR_BUTTONS) != 0) {
        isTour = FALSE;
    }
    if (isTour) {
        drawTour();
        return;
    }
    if (shownFrames < SLIDE_FRAMES) {
        shownFrames++;
    }
    away = 1.0f - (f32)shownFrames / SLIDE_FRAMES;
    away = SLIDE_DISTANCE * away * away;
    screenDraw_begin(MENU_DRAW_LAYER);
    if (!matchCards_isCovering()) {
        startingLineups_drawLogo(0, LINEUP_LEFT_X - away + 0.5f * PANEL_WIDTH, LOGO_Y, LOGO_SCALE);
        startingLineups_drawLogo(1, LINEUP_RIGHT_X + away + 0.5f * PANEL_WIDTH, LOGO_Y, LOGO_SCALE);
        startingLineups_drawSide(0, LINEUP_LEFT_X - away, PANEL_Y, 0);
        startingLineups_drawSide(1, LINEUP_RIGHT_X + away, PANEL_Y, 0);
    }
    if (shownFrames >= SLIDE_FRAMES) {
        screenDraw_icon(MATCH_UI_TAG_TEXT, PICTURE_VS, 320.0f, LOGO_Y, VS_HEIGHT, 0, COLOR_WHITE);
        drawHeadToHead();
        if (matchCards_isUsed()) {
            menuDraw_text("Y: Look at Cards     A: Play Ball", 320.0f, CARDS_HINT_Y, TEXT_SIZE, &nameText, MENU_TEXT_CENTER, 0.0f);
        }
    }
    matchCards_draw();
}

static u16 readButtons(int inputKind) {
    static const u16 buttons[] = { INPUT_BUTTON_A,    INPUT_BUTTON_B,    INPUT_BUTTON_Y,   INPUT_BUTTON_UP,
                                   INPUT_BUTTON_DOWN, INPUT_BUTTON_LEFT, INPUT_BUTTON_RIGHT };
    u16 result = 0;
    int i;

    for (i = 0; i < ARRAY_COUNT(buttons); i++) {
        if (checkForButtonPressToSkip(inputKind, buttons[i])) {
            result |= buttons[i];
        }
    }
    return result;
}

// Called each frame once the players are loaded. TRUE when the match can begin.
BOOL startingLineups_updateTour(void) {
    BOOL isPressed = checkForButtonPressToSkip(SKIP_INPUT_PRESSED, TOUR_BUTTONS) != 0;

    isLoaded = TRUE;
    if (isTour) {
        if (sceneTransition.covered == 0 && (isPressed || camScript_isFinished())) {
            isTour = FALSE;
            cardFrames = 0;
        }
        return FALSE;
    }
    if (camScript_isFinished()) { // fly on behind the cards
        camera_switchScene(CAM_SCENE_GAME_START_MARIO_STADIUM + g_d_GameSettings.StadiumID);
    }
    if (matchCards_update(readButtons(SKIP_INPUT_PRESSED), readButtons(SKIP_INPUT_REPEAT), shownFrames >= SLIDE_FRAMES)) {
        return FALSE;
    }
    cardFrames++;
    return (isPressed && cardFrames >= CARDS_LEAST_FRAMES) || cardFrames >= CARDS_MOST_FRAMES;
}

void startingLineups_show(void) {
    isTour = g_d_GameSettings.p2_CPU_match_code != P2_CPU_CODE_CPU_VS_CPU;
    isLoaded = FALSE;
    cardFrames = 0;
    shownFrames = 0;
    isAverageShown = hasAverages();
    menuDraw_init();
    insertSceneTask(drawLineups, SCREEN_DRAW_PRIORITY);
}

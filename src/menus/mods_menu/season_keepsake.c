#include "menus/mods_menu/season_keepsake.h"
#include "main/mods/card_draw.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "menus/mods_menu/card_club.h"
#include "menus/mods_menu/card_grid.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/season.h"
#include "menus/mods_menu/tournament_menu.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

#define GRID_TEAM 0 // whose places in card_pictures.h the grid has
#define WINDOW_WIDTH 420.0f
#define WINDOW_X (320.0f - 0.5f * WINDOW_WIDTH)
#define WINDOW_Y 160.0f
#define WINDOW_HEIGHT 118.0f
#define SHADE 0x000000A0
#define MESSAGE_FRAMES 90

static int team; // in season.teams
static BOOL isAsking;
static int messageFrames; // while the page tells what was kept
static char message[96];

static BOOL hasOwner(int number) {
    return season.teams[number].owner != 0 && profiles_isMade(season.teams[number].owner - 1);
}

static BOOL canPick(int number) {
    return hasOwner(number) && !season.teams[number].hasKeepsake && cardClub_countSeasonCards(number) != 0;
}

// From a team on, or TOURNAMENT_NOBODY
static int findPicker(int first) {
    int people = 0;
    int i;

    for (i = 0; i < season.rules.teamCount; i++) {
        people += hasOwner(i);
    }
    if (!season.rules.hasCards || season_getPhase() != SEASON_PHASE_OVER || people < 2) {
        return TOURNAMENT_NOBODY;
    }
    for (i = 0; i < season.rules.teamCount; i++) {
        int number = (first + i) % season.rules.teamCount;

        if (canPick(number)) {
            return number;
        }
    }
    return TOURNAMENT_NOBODY;
}

BOOL seasonKeepsake_areWaiting(void) {
    return findPicker(0) != TOURNAMENT_NOBODY;
}

int seasonKeepsake_getNext(void) {
    return findPicker(0);
}

static int getProfile(void) {
    return season.teams[team].owner - 1;
}

static void showTeam(int number) {
    Card card;
    int i;

    team = number;
    isAsking = FALSE;
    cardGrid_start(GRID_TEAM, getProfile());
    for (i = 0; i < cardClub_countSeasonCards(team); i++) {
        cardClub_readSeasonCard(team, i, &card);
        cardGrid_add(&card, 1, FALSE);
    }
    cardGrid_sort();
    cardGrid_open();
}

void seasonKeepsake_open(void) {
    messageFrames = 0;
    showTeam(findPicker(0));
}

static char* writeCard(char* text, const Card* card) {
    return menuFrame_append(menuFrame_append(menuFrame_append(text, cardDraw_getTierName(card)), " "),
                            characterNames[cardBox_getCharacter(card->number)]);
}

static BOOL hasRoom(const Card* card) {
    return ultimateTeam_getCopies(getProfile(), card->number, (CARD_KIND)card->kind) < MOST_COPIES;
}

static void keep(const Card* card) {
    CARD_KIND kind = (CARD_KIND)card->kind;

    ultimateTeam_setCopies(getProfile(), card->number, kind, ultimateTeam_getCopies(getProfile(), card->number, kind) + 1);
    season.teams[team].hasKeepsake = TRUE;
    season_keep();
    menuFrame_append(writeCard(message, card), " is in your Ultimate Team now.");
    messageFrames = MESSAGE_FRAMES;
    playModsMenuSound(MENU_SFX_SCORE_UPDATE);
}

static void updateQuestion(u16 pressed) {
    if (pressed & INPUT_BUTTON_A) {
        isAsking = FALSE;
        keep(cardGrid_getChosen());
    } else if (pressed & INPUT_BUTTON_B) {
        isAsking = FALSE;
        playModsMenuSound(MENU_SFX_CANCEL);
    }
}

BOOL seasonKeepsake_update(u16 pressed, u16 repeated) {
    if (messageFrames != 0) {
        messageFrames = (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B)) ? 0 : messageFrames - 1;
        if (messageFrames == 0) {
            int next = findPicker(team);

            if (next == TOURNAMENT_NOBODY) {
                return TRUE;
            }
            showTeam(next);
        }
        return FALSE;
    }
    if (isAsking) {
        updateQuestion(pressed);
        return FALSE;
    }
    if ((pressed & INPUT_BUTTON_X) && !cardGrid_isLooking() && findPicker(team + 1) != team) {
        showTeam(findPicker(team + 1));
        playModsMenuSound(MENU_SFX_CURSOR);
        return FALSE;
    }
    switch (cardGrid_update(pressed, repeated)) {
    case CARD_GRID_ACTION_CHOOSE:
        if (hasRoom(cardGrid_getChosen())) {
            isAsking = TRUE;
            playModsMenuSound(MENU_SFX_OPEN);
        } else {
            playModsMenuSound(MENU_SFX_DENIED);
        }
        break;
    case CARD_GRID_ACTION_BACK:
        playModsMenuSound(MENU_SFX_CANCEL);
        return TRUE;
    }
    return FALSE;
}

// ---- Drawing ----

static void drawWindow(void) {
    char text[96];

    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, SHADE);
    menuDraw_window(WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(season.teams[team].name, WINDOW_X + 22.0f, WINDOW_Y + 15.0f, 11.0f, &menuValueText, MENU_TEXT_LEFT, 200.0f);
    if (messageFrames != 0) {
        menuDraw_text(message, 320.0f, WINDOW_Y + 68.0f, 12.0f, &menuValueText, MENU_TEXT_CENTER, WINDOW_WIDTH - 40.0f);
        return;
    }
    menuFrame_append(writeCard(menuFrame_append(text, "Keep "), cardGrid_getChosen()), " for good");
    menuDraw_text(text, 320.0f, WINDOW_Y + 56.0f, 13.0f, &menuSelectedText, MENU_TEXT_CENTER, WINDOW_WIDTH - 40.0f);
    menuDraw_text("You can keep one card from this season.", 320.0f, WINDOW_Y + 82.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER,
                  WINDOW_WIDTH - 40.0f);
}

void seasonKeepsake_draw(int frame) {
    static const FooterItem footer[] = {
        { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Keep" }, { FOOTER_Y, "Look" }, { FOOTER_B, "Back" }, { FOOTER_X, "Next Team" },
    };
    static const FooterItem questionFooter[] = { { FOOTER_A, "Keep" }, { FOOTER_B, "Back" } };
    static const FooterItem messageFooter[] = { { FOOTER_A, "OK" } };
    BOOL isFull = !hasRoom(cardGrid_getChosen());

    menuFrame_drawHeader("Keep One Card", ICON_TEAMS);
    menuDraw_text(season.teams[team].name, 30.0f, 43.0f, 11.0f, &menuSelectedText, MENU_TEXT_LEFT, 180.0f);
    menuDraw_text(isFull ? "You have 7 copies of this one already." : "It goes to your Ultimate Team.", 610.0f, 43.0f, 11.0f,
                  isFull ? &menuSelectedText : &menuValueText, MENU_TEXT_RIGHT, 330.0f);
    cardGrid_draw(frame);
    if (messageFrames != 0) {
        drawWindow();
        menuFrame_drawFooter(messageFooter, ARRAY_COUNT(messageFooter));
    } else if (isAsking) {
        drawWindow();
        menuFrame_drawFooter(questionFooter, ARRAY_COUNT(questionFooter));
    } else {
        menuFrame_drawFooter(footer, ARRAY_COUNT(footer) - (findPicker(team + 1) == team));
        cardGrid_drawLook(frame);
    }
}

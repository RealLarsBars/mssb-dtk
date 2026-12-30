#include "menus/mods_menu/season_import.h"
#include "main/mods/menu_frame.h"
#include "main/mods/recent_games.h"
#include "main/system/input_types.h"
#include "menus/mods_menu/card_merge_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/season.h"
#include "string.h"

#define MOST_GAMES (2 * RECENT_GAMES)
#define FIRST_ROW_Y 52.0f
#define PITCH 23.0f

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static RecentGame games[MOST_GAMES] ATTRIBUTE_ALIGN(32);
static int gameCount;
static int ownCount; // of this save file. The others are from Slot B
static BOOL hasSlotB;
static int cursor;
static BOOL isAsking;  // who is who
static BOOL isSwapped; // the first team of the game is the second one of the season's game
static SETTLE closing; // what the window does once the card is free

static const char* getTeamName(int matchTeam) {
    return season.teams[season_getMatchTeam(matchTeam)].name;
}

// A copy of a card has the same games.
static void addGame(const RecentGame* game) {
    int i;

    for (i = 0; i < gameCount; i++) {
        if (games[i].id == game->id) {
            return;
        }
    }
    if (game->id != 0) {
        games[gameCount++] = *game;
    }
}

void seasonImport_open(void) {
    static RecentGame game ATTRIBUTE_ALIGN(32);
    int i;

    gameCount = cursor = 0;
    for (i = 0; i < RECENT_GAMES; i++) {
        recentGames_take(&game, i);
        addGame(&game);
    }
    ownCount = gameCount;
    hasSlotB = isAsking = FALSE;
    closing = SETTLE_NOTHING;
    cardMerge_start();
}

static void readSlotB(void) {
    const u8* padding = cardMerge_getTheirPadding();
    int i;

    if (padding == NULL) { // no card, or it was taken out
        gameCount = ownCount;
        if (cursor >= gameCount) {
            cursor = 0;
            isAsking = FALSE;
        }
    } else if (!hasSlotB && recentGames_isWhole(padding)) {
        for (i = 0; i < RECENT_GAMES; i++) {
            addGame(recentGames_get(padding, i));
        }
    }
    hasSlotB = padding != NULL;
}

void seasonImport_readRuns(u8* runs) {
    runs[0] = games[cursor].runs[isSwapped];
    runs[1] = games[cursor].runs[!isSwapped];
}

void seasonImport_finish(void) {
    season_importGame(&games[cursor], isSwapped);
}

// ---- Input ----

static void ask(void) {
    const RecentGame* game = &games[cursor];

    isAsking = TRUE;
    isSwapped = strcmp(game->names[1], getTeamName(0)) == 0 || strcmp(game->names[0], getTeamName(1)) == 0;
}

SETTLE seasonImport_update(u16 pressed, u16 repeated) {
    if (closing != SETTLE_NOTHING) {
        return cardMerge_finish() ? closing : SETTLE_NOTHING;
    }
    cardMerge_watch();
    readSlotB();
    if (pressed & INPUT_BUTTON_B) {
        if (isAsking) {
            isAsking = FALSE;
        } else {
            closing = SETTLE_PLAY;
        }
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (gameCount == 0) {
        return SETTLE_NOTHING;
    } else if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        if (isAsking) {
            closing = SETTLE_ENDED;
            playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        } else {
            ask();
            playModsMenuSound(MENU_SFX_OPEN);
        }
    } else if (isAsking && (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT | INPUT_BUTTON_UP | INPUT_BUTTON_DOWN))) {
        isSwapped = !isSwapped;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        cursor = (cursor + gameCount + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % gameCount;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return SETTLE_NOTHING;
}

// ---- Drawing ----

static char* writeSide(char* text, const RecentGame* game, int team) {
    return menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, game->names[team]), " "), game->runs[team]);
}

static void drawGames(f32 x, f32 y, f32 width) {
    int i;

    if (gameCount == 0) {
        menuDraw_text("No games yet", x + 0.5f * width, y + 120.0f, 12.0f, &quietText, MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 0; i < gameCount; i++) {
        f32 rowY = y + FIRST_ROW_Y + i * PITCH;
        BOOL isUsed = season_isImported(games[i].id);
        const char* tag = isUsed ? "COUNTED" : i < ownCount ? "SLOT A" : "SLOT B";
        char text[48];

        if (i == cursor) {
            menuDraw_orangePill(x + 16.0f, rowY, width - 32.0f, PITCH - 2.0f);
        }
        writeSide(menuFrame_append(writeSide(text, &games[i], 0), " - "), &games[i], 1);
        menuDraw_text(text, x + 32.0f, rowY, 11.0f, isUsed && i != cursor ? &quietText : &menuValueText, MENU_TEXT_LEFT, 230.0f);
        menuDraw_text(tag, x + width - 32.0f, rowY, 8.5f, i == cursor ? &menuValueText : &quietText, MENU_TEXT_RIGHT, 0.0f);
    }
}

// The teams of the game on the left, and whose they are in the season on the right
static void drawQuestion(f32 x, f32 y, f32 width) {
    int i;

    menuDraw_text("Who is who", x + 0.5f * width, y + 62.0f, 12.0f, &menuSelectedText, MENU_TEXT_CENTER, 0.0f);
    for (i = 0; i < TEAMS_PER_GAME; i++) {
        f32 rowY = y + 112.0f + i * 44.0f;
        char text[24];

        writeSide(text, &games[cursor], i);
        menuDraw_text(text, x + 34.0f, rowY, 13.0f, &menuValueText, MENU_TEXT_LEFT, 128.0f);
        menuDraw_text("is", x + 0.5f * width, rowY, 9.5f, &quietText, MENU_TEXT_CENTER, 0.0f);
        menuDraw_orangePill(x + width - 164.0f, rowY, 140.0f, 26.0f);
        menuDraw_text(getTeamName(i ^ isSwapped), x + width - 94.0f, rowY, 13.0f, &menuValueText, MENU_TEXT_CENTER, 124.0f);
    }
}

static const char* getCardNote(void) {
    if (hasSlotB || isAsking) {
        return "";
    }
    if (cardMerge_getProblemTitle() != NULL) {
        return cardMerge_getProblemTitle();
    }
    return "Reading Slot B";
}

void seasonImport_draw(f32 x, f32 y, f32 width) {
    static const FooterItem listFooter[] = { { FOOTER_UP_DOWN, "Game" }, { FOOTER_A, "Choose" }, { FOOTER_B, "Back" } };
    static const FooterItem questionFooter[] = { { FOOTER_ARROWS, "Swap" }, { FOOTER_A, "Import" }, { FOOTER_B, "Back" } };

    if (isAsking) {
        drawQuestion(x, y, width);
        menuFrame_drawHelpLines(season_isImported(games[cursor].id) ? "This game counts in the season already.\nYou can still use it again."
                                                                    : "The result and the stats of everybody count in the season.",
                                "");
        menuFrame_drawFooter(questionFooter, ARRAY_COUNT(questionFooter));
    } else {
        drawGames(x, y, width);
        menuFrame_drawHelpLines("The last 4 games between people of each memory card\nthat were played outside of a season.", getCardNote());
        menuFrame_drawFooter(listFooter, ARRAY_COUNT(listFooter));
    }
}

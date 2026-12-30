#include "menus/mods_menu/season_packs.h"
#include "main/mods/menu_frame.h"
#include "main/system/input_types.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/season.h"
#include "menus/mods_menu/tournament_menu.h"

#define WINDOW_WIDTH 340.0f
#define WINDOW_X (320.0f - 0.5f * WINDOW_WIDTH)
#define CENTER_Y 214.0f
#define PITCH 25.0f
#define SHADE 0x000000A0

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static u8 teams[SEASON_MOST_TEAMS]; // those with packs
static int teamCount;
static int cursor;
static BOOL isOpen;

static BOOL hasPacks(int team) {
    return season.rules.hasCards && season.teams[team].player == TOURNAMENT_PLAYER_HUMAN && season.teams[team].newPacks != 0;
}

BOOL seasonPacks_areWaiting(void) {
    int i;

    for (i = 0; i < season.rules.teamCount; i++) {
        if (hasPacks(i)) {
            return TRUE;
        }
    }
    return FALSE;
}

static void findTeams(void) {
    int next = season_getPhase() == SEASON_PHASE_OVER ? TOURNAMENT_NOBODY : season_getMatchTeam(0);
    int i;

    teamCount = cursor = 0;
    for (i = 0; i < season.rules.teamCount; i++) {
        if (hasPacks(i)) {
            if (i == next) {
                cursor = teamCount;
            }
            teams[teamCount++] = i;
        }
    }
}

int seasonPacks_open(void) {
    findTeams();
    if (teamCount == 1) {
        return teams[0];
    }
    isOpen = teamCount != 0;
    return TOURNAMENT_NOBODY;
}

void seasonPacks_reopen(int lastTeam) {
    findTeams();
    isOpen = teamCount > 1 || (teamCount == 1 && teams[0] != lastTeam);
}

BOOL seasonPacks_isOpen(void) {
    return isOpen;
}

int seasonPacks_update(u16 pressed, u16 repeated) {
    if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        isOpen = FALSE;
        return teams[cursor];
    }
    if (pressed & (INPUT_BUTTON_B | INPUT_BUTTON_X)) {
        isOpen = FALSE;
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        cursor = (cursor + teamCount + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % teamCount;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return TOURNAMENT_NOBODY;
}

void seasonPacks_draw(void) {
    static const FooterItem footer[] = { { FOOTER_UP_DOWN, "Team" }, { FOOTER_A, "Open Packs" }, { FOOTER_B, "Back" } };
    f32 height = MENU_WINDOW_TOP + teamCount * PITCH + MENU_WINDOW_BOTTOM;
    f32 top = CENTER_Y - 0.5f * height;
    int i;

    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, SHADE);
    menuDraw_window(WINDOW_X, top, WINDOW_WIDTH, height);
    menuDraw_text("Season Packs", WINDOW_X + 22.0f, top + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < teamCount; i++) {
        const SeasonTeam* team = &season.teams[teams[i]];
        f32 y = top + MENU_WINDOW_TOP + (i + 0.5f) * PITCH;
        char text[16];

        if (i == cursor) {
            menuDraw_orangePill(WINDOW_X + 14.0f, y, WINDOW_WIDTH - 28.0f, PITCH - 3.0f);
        }
        menuDraw_text(team->name, WINDOW_X + 32.0f, y, 12.0f, &menuValueText, MENU_TEXT_LEFT, 180.0f);
        menuFrame_append(menuFrame_writeNumber(text, team->newPacks), team->newPacks == 1 ? " pack" : " packs");
        menuDraw_text(text, WINDOW_X + WINDOW_WIDTH - 32.0f, y, 11.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

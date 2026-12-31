#include "menus/mods_menu/card_club_menu.h"
#include "menus/mods_menu/season_menu.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/season.h"
#include "main/mods/stadium_names.h"
#include "main/mods/ultimate_team.h"
#include "main/team_management/character_tables.h"
#include "main/system/controller.h"
#include "main/team_management/roster_data.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/placement_rewards.h"
#include "menus/mods_menu/season_awards.h"
#include "menus/mods_menu/season_clinch.h"
#include "menus/mods_menu/season_history.h"
#include "menus/mods_menu/season_keepsake.h"
#include "menus/mods_menu/season_leaders.h"
#include "menus/mods_menu/season_packs.h"
#include "menus/mods_menu/season_schedule.h"
#include "menus/mods_menu/season_settle.h"
#include "menus/mods_menu/season_setup.h"
#include "menus/mods_menu/team_owners.h"
#include "menus/mods_menu/tournament_menu.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
};

typedef enum _STEP { STEP_ENTER, STEP_OPEN, STEP_SETUP, STEP_SEASON, STEP_LEAVE } STEP;

typedef enum _PAGE { PAGE_TABLE, PAGE_SCHEDULE, PAGE_PLAYOFFS, PAGE_RESULTS, PAGE_LEADERS, PAGE_AWARDS, PAGE_TEAM, PAGE_HISTORY, PAGE_COUNT } PAGE;

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static STEP step;
static BOOL isClosing; // tells the drawing tasks to end
static BOOL isStartingGame;
static BOOL isOpeningCards; // the game starts from the pages with the teams' cards
static int packTeam = TOURNAMENT_NOBODY; // whose packs the players went to open, or who trades
static BOOL isTrading;
static BOOL isKeeping; // or picks a card to keep
static BOOL isSetupShown;
static BOOL isChangingRules; // of this season, in the setup
static int page;
static int shownTeam; // on the pages for one team
static int playerPage; // of a team's players
static const char* note;
static BOOL isWarned; // that a new season ends the chance to keep a card

// ---- The end of the season ----

static Placement placements[SEASON_MOST_TEAMS]; // by place

static int countChampionGames(void) {
    u8 places[SEASON_MOST_TEAMS];
    int team;
    int games;
    int i;

    season_getPlaces(places);
    team = places[0];
    games = season.rules.rounds * (season_getGroupSize(&season.rules, season_getGroup(&season.rules, team)) - 1);
    for (i = 0; i < season_getPlayoffGames(); i++) {
        games += season_getPlayoffTeam(i, 0) == team || season_getPlayoffTeam(i, 1) == team;
    }
    return (games * season_getPlayedShare() + 99) / 100; // nobody earns packs by simulating a season
}

static void endSeason(void) {
    u8 places[SEASON_MOST_TEAMS];
    int i;

    season_getPlaces(places);
    for (i = 0; i < season.rules.teamCount; i++) {
        placements[i].owner = season.teams[places[i]].owner;
        placements[i].place = i;
        placements[i].bonus = LEADER_PACKS * seasonLeaders_countWon(places[i]);
    }
    if (!season.isRewarded) {
        season.isRewarded = TRUE;
        placementRewards_give(placements, season.rules.teamCount, TRUE, countChampionGames());
        season_keep();
    }
    seasonHistory_add();
}

// ---- Input ----

static BOOL isHuman(int team) {
    return season.teams[team].player == TOURNAMENT_PLAYER_HUMAN;
}

static BOOL hasNextGame(void) {
    return season_getPhase() != SEASON_PHASE_OVER;
}

static void leave(BOOL isStarting) {
    isStartingGame = isStarting && !season.rules.hasCards;
    isOpeningCards = isStarting && season.rules.hasCards;
    step = STEP_LEAVE;
    playModsMenuSound(isStarting ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    changeScene(isStartingGame ? SCENE_TRANSITION_TO_MATCH : SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

static void openPacks(int team) {
    if (team == TOURNAMENT_NOBODY) {
        return;
    }
    packTeam = team;
    isTrading = isKeeping = FALSE;
    isStartingGame = isOpeningCards = FALSE;
    step = STEP_LEAVE;
    playModsMenuSound(MENU_SFX_CONFIRM);
    changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

static void openTrades(void) {
    if (season_canTrade()) {
        openPacks(season_getMatchTeam(0));
        isTrading = TRUE;
    } else {
        note = "The trade deadline has passed.";
        playModsMenuSound(MENU_SFX_DENIED);
    }
}

static void openKeepsakes(void) {
    openPacks(seasonKeepsake_getNext());
    isKeeping = TRUE;
}

static void showSetup(BOOL isChange) {
    isChangingRules = isChange;
    if (isChange) {
        seasonSetup_openChange();
    } else {
        seasonSetup_open();
    }
    isSetupShown = TRUE;
    step = STEP_SETUP;
}

static void showSeason(void) {
    page = PAGE_TABLE;
    note = "";
    isWarned = FALSE;
    seasonLeaders_open();
    seasonClinch_open();
    if (hasNextGame()) {
        shownTeam = season_getMatchTeam(0);
    } else {
        endSeason();
        shownTeam = 0;
    }
    seasonHistory_open();
    isSetupShown = FALSE;
    step = STEP_SEASON;
}

// The page that was open before the packs
static void returnFromPacks(int lastPage, int lastTeam) {
    page = lastPage;
    shownTeam = lastTeam;
    seasonSchedule_open();
    if (!isTrading && !isKeeping) {
        seasonPacks_reopen(packTeam);
    }
    packTeam = TOURNAMENT_NOBODY;
}

static void updateSetup(u16 pressed, u16 repeated) {
    switch (seasonSetup_update(pressed, repeated)) {
        case SETUP_RESULT_BACK:
            if (season_getPhase() != SEASON_PHASE_NONE) {
                showSeason();
                playModsMenuSound(MENU_SFX_CANCEL);
            } else {
                leave(FALSE);
            }
            break;
        case SETUP_RESULT_BEGIN:
            if (!isChangingRules) {
                seasonSetup_createSeason();
            }
            showSeason();
            if (isChangingRules) {
                note = "The new rules count from the next game on.";
            }
            playModsMenuSound(MENU_SFX_CONFIRM);
            break;
    }
}

static BOOL hasTrades(void) {
    int people = 0;
    int i;

    for (i = 0; i < season.rules.teamCount; i++) {
        people += isHuman(i);
    }
    return people > 1 && season_getTrades(&season.rules) != SEASON_TRADES_NONE;
}

static BOOL hasPage(int which) {
    return which == PAGE_PLAYOFFS  ? season.rules.playoffs != SEASON_PLAYOFFS_NONE
           : which == PAGE_HISTORY ? seasonHistory_count() != 0
                                   : TRUE;
}

static void openGame(void) {
    if (page == PAGE_SCHEDULE && seasonSchedule_getProblem() != NULL) {
        note = seasonSchedule_getProblem();
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    seasonSettle_open();
    playModsMenuSound(MENU_SFX_OPEN);
}

static void play(void) {
    if (isHuman(season_getMatchTeam(1)) && g_PadInput[1].err == PAD_ERR_NO_CONTROLLER) {
        note = "Plug in controller 2 to play this game.";
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    leave(TRUE);
}

static void updateSettle(u16 pressed, u16 repeated) {
    switch (seasonSettle_update(pressed, repeated)) {
        case SETTLE_PLAY:
            play();
            break;
        case SETTLE_ENDED:
            showSeason();
            note = seasonSettle_getResult();
            break;
        case SETTLE_CHANGE_RULES:
            showSetup(TRUE);
            playModsMenuSound(MENU_SFX_OPEN);
            break;
    }
}

static void move(int direction) {
    if (page == PAGE_RESULTS || page == PAGE_TEAM) {
        shownTeam = (shownTeam + season.rules.teamCount + direction) % season.rules.teamCount;
        playerPage = 0;
    } else if (page == PAGE_SCHEDULE) {
        seasonSchedule_move(direction);
    } else if (page == PAGE_HISTORY) {
        seasonHistory_move(direction);
    } else if (page != PAGE_TABLE || !hasNextGame() || !season_moveChoice(direction)) {
        return;
    } else {
        shownTeam = season_getMatchTeam(0);
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

// The new season takes the place of this one, so nobody should forget their card.
static void startOver(void) {
    if (seasonKeepsake_areWaiting() && !isWarned) {
        isWarned = TRUE;
        note = "Somebody can still keep a card. Press Y again for a new season.";
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    showSetup(FALSE); // the old one stays until the new one begins
    playModsMenuSound(MENU_SFX_OPEN);
}

static void updateSeason(u16 pressed, u16 repeated) {
    if (pressed != 0) {
        note = "";
    }
    if (seasonPacks_isOpen()) {
        openPacks(seasonPacks_update(pressed, repeated));
    } else if (seasonSettle_isOpen()) {
        updateSettle(pressed, repeated);
    } else if (pressed & INPUT_BUTTON_B) {
        leave(FALSE);
    } else if ((pressed & INPUT_BUTTON_X) && seasonPacks_areWaiting()) {
        openPacks(seasonPacks_open());
        if (seasonPacks_isOpen()) {
            playModsMenuSound(MENU_SFX_OPEN);
        }
    } else if (pressed & INPUT_BUTTON_Y) {
        startOver();
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        do {
            page = (page + PAGE_COUNT + ((pressed & INPUT_TRIGGER_L) ? -1 : 1)) % PAGE_COUNT;
        } while (!hasPage(page));
        playerPage = 0;
        seasonSchedule_open();
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        move((repeated & INPUT_BUTTON_UP) ? -1 : 1);
    } else if ((repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) && page == PAGE_TEAM) {
        int pages = seasonLeaders_countPages(shownTeam);

        playerPage = (playerPage + pages + ((repeated & INPUT_BUTTON_LEFT) ? -1 : 1)) % pages;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if ((repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) && page == PAGE_SCHEDULE) {
        seasonSchedule_moveDay((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (!hasNextGame()) {
        if ((pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) && seasonKeepsake_areWaiting()) {
            openKeepsakes();
        }
    } else if ((pressed & INPUT_BUTTON_START) && hasTrades()) {
        openTrades();
    } else if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        openGame();
    }
}

// Everybody can work the screens.
static void updateInput(void) {
    u16 pressed = 0;
    u16 repeated = 0;
    int port;

    for (port = 0; port < PAD_MAX_CONTROLLERS; port++) {
        pressed |= g_PadInput[port].trg;
        repeated |= g_PadInput[port].rep;
    }
    if (step == STEP_SETUP) {
        updateSetup(pressed, repeated);
    } else {
        updateSeason(pressed, repeated);
    }
}

// ---- Drawing ----

#define WINDOW_Y 44.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define TITLE_SIZE 11.0f
#define TEXT_SIZE 10.5f
#define SMALL_SIZE 8.5f
#define FACE_SIZE 25.0f
#define CHOSEN_COLOR 0xF2A02C60 // behind the teams of the chosen game

#define LEFT_X 14.0f
#define LEFT_WIDTH 336.0f
#define RIGHT_X 358.0f
#define RIGHT_WIDTH 268.0f
#define RIGHT_CENTER (RIGHT_X + 0.5f * RIGHT_WIDTH)
#define FULL_WIDTH 612.0f

static void drawFace(int character, f32 x, f32 y, f32 size) {
    screenDraw_icon(GLYPHS, PICTURE_FACES + character, x, y, size, 0, COLOR_WHITE);
}

static const char* getTeamName(int team) {
    return season.teams[team].name;
}

// Only teams without cards have a captain for the whole season.
static int getTeamFace(int team) {
    return SAVED_TEAM_CAPTAIN(&season.teams[team].u.fixed);
}

static char* writeRecord(char* end, const SeasonRecord* record) {
    return menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(end, record->wins), "-"), record->losses);
}

static void drawStripe(int i, f32 x, f32 y, f32 width, f32 height) {
    if (i % 2 == 0) {
        screenDraw_rect(x + MENU_WINDOW_SIDE, y - 0.5f * height, width - 2.0f * MENU_WINDOW_SIDE, height,
                        MENU_WINDOW_STRIPE);
    }
}

static void drawNumber(int number, f32 x, f32 y, f32 size, const MenuTextStyle* style) {
    char text[8];

    menuFrame_writeNumber(text, number);
    menuDraw_text(text, x, y, size, style, MENU_TEXT_CENTER, 0.0f);
}

static void drawWindow(const char* title, f32 x, f32 width) {
    menuDraw_window(x, WINDOW_Y, width, WINDOW_HEIGHT);
    menuDraw_text(title, x + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 200.0f);
}

// ---- The standings ----

#define MOST_TABLE_PITCH 32.0f

// Whether a team would reach the playoffs now
static BOOL isQualified(int team) {
    u8 seeds[SEASON_MOST_TEAMS];
    int i;

    season_getSeeds(seeds);
    for (i = 0; i < season.rules.playoffTeams; i++) {
        if (seeds[i] == team) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL isInChosenGame(int team) {
    return hasNextGame() && (team == season_getMatchTeam(0) || team == season_getMatchTeam(1));
}

static void drawTeamRow(int team, int place, f32 y, f32 pitch) {
    const MenuTextStyle* style = isHuman(team) ? &menuValueText : &quietText;
    f32 size = pitch < 20.0f ? 9.0f : TEXT_SIZE;
    f32 nameX = LEFT_X + 58.0f;
    SeasonRecord record;
    int runs;
    char text[8];

    if (isInChosenGame(team)) {
        screenDraw_rect(LEFT_X + MENU_WINDOW_SIDE, y - 0.5f * pitch, LEFT_WIDTH - 2.0f * MENU_WINDOW_SIDE, pitch,
                        CHOSEN_COLOR);
    }
    drawNumber(place + 1, LEFT_X + 27.0f, y, size, isQualified(team) ? &menuSelectedText : &quietText);
    if (!season.rules.hasCards) {
        drawFace(getTeamFace(team), LEFT_X + 68.0f, y, pitch < FACE_SIZE ? pitch : FACE_SIZE);
        nameX = LEFT_X + 86.0f;
    }
    menuDraw_text(seasonClinch_getLetter(seasonClinch_get(team)), LEFT_X + 45.0f, y, size,
                  seasonClinch_get(team) == CLINCH_OUT ? &quietText : &menuSelectedText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(getTeamName(team), nameX, y, size, style, MENU_TEXT_LEFT, LEFT_X + 206.0f - nameX);
    season_getRecord(team, &record);
    drawNumber(record.wins, LEFT_X + 222.0f, y, size, &menuValueText);
    drawNumber(record.losses, LEFT_X + 254.0f, y, size, &menuValueText);
    runs = record.runsFor - record.runsAgainst;
    text[0] = '-';
    menuFrame_writeNumber(runs < 0 ? &text[1] : text, runs < 0 ? -runs : runs);
    menuDraw_text(text, LEFT_X + 297.0f, y, size, &quietText, MENU_TEXT_CENTER, 0.0f);
}

static void drawTable(void) {
    int groups = season.rules.groups;
    f32 pitch = ROWS_HEIGHT / (season.rules.teamCount + (groups > 1 ? groups : 0));
    f32 y;
    int group;
    int i;

    if (pitch > MOST_TABLE_PITCH) {
        pitch = MOST_TABLE_PITCH;
    }
    y = ROWS_Y + 0.5f * pitch;
    drawWindow("Standings", LEFT_X, LEFT_WIDTH);
    menuDraw_text("W", LEFT_X + 222.0f, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("L", LEFT_X + 254.0f, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text("RUNS", LEFT_X + 297.0f, TITLE_Y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    for (group = 0; group < groups; group++) {
        u8 order[SEASON_MOST_TEAMS];

        if (groups > 1) {
            char text[8] = "GROUP A";

            text[6] += group;
            menuDraw_text(text, LEFT_X + 22.0f, y, SMALL_SIZE, &titleText, MENU_TEXT_LEFT, 0.0f);
            y += pitch;
        }
        season_getGroupOrder(group, order);
        for (i = 0; i < season_getGroupSize(&season.rules, group); i++) {
            drawStripe(i, LEFT_X, y, LEFT_WIDTH, pitch);
            drawTeamRow(order[i], i, y, pitch);
            y += pitch;
        }
    }
}

// ---- The chosen game ----

static void writeGameName(char* text) {
    if (season_getPhase() == SEASON_PHASE_PLAYOFFS) {
        strcpy(text, "Playoff Game A");
        text[13] += season.game;
    } else {
        menuFrame_writeNumber(menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Day "), season.day + 1), " of "),
                              season_getDays(&season.rules));
    }
}

static void drawSide(int matchTeam, f32 x) {
    static const char* const levels[] = { "Weak CPU", "Normal CPU", "Strong CPU" };
    int number = season_getMatchTeam(matchTeam);
    const SeasonTeam* team = &season.teams[number];
    f32 y = WINDOW_Y + (season.rules.hasCards ? 100.0f : 154.0f);
    SeasonRecord record;
    char text[24];

    if (!season.rules.hasCards) {
        drawFace(getTeamFace(number), x, WINDOW_Y + 112.0f, 60.0f);
    }
    season_getRecord(number, &record);
    writeRecord(text, &record);
    menuDraw_text(getTeamName(number), x, y, 12.0f, &menuValueText, MENU_TEXT_CENTER, 104.0f);
    menuDraw_text(text, x, y + 19.0f, TEXT_SIZE, &menuSelectedText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(season_isAtHome(matchTeam) ? "HOME" : "AWAY", x, y + 37.0f, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    if (!isHuman(number)) {
        menuDraw_text(levels[team->player - TOURNAMENT_PLAYER_CPU_WEAK], x, y + 54.0f, SMALL_SIZE, &quietText,
                      MENU_TEXT_CENTER, 0.0f);
    } else if (season.rules.hasCards && team->newPacks != 0) {
        menuFrame_append(menuFrame_writeNumber(text, team->newPacks), team->newPacks == 1 ? " new pack" : " new packs");
        menuDraw_text(text, x, y + 58.0f, TEXT_SIZE, &menuSelectedText, MENU_TEXT_CENTER, 116.0f);
    }
}

// How a round of the playoffs stands when it takes more than one win
static void drawRound(void) {
    char text[32];

    if (season_getPhase() != SEASON_PHASE_PLAYOFFS || season_getWinsNeeded(season.game) == 1) {
        return;
    }
    menuFrame_writeNumber(
        menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "Wins  "), season_getPlayoffWins(season.game, season.firstSide)), " - "),
        season_getPlayoffWins(season.game, season.firstSide ^ 1));
    menuDraw_text(text, RIGHT_CENTER, WINDOW_Y + 56.0f, TEXT_SIZE, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

static void drawNextGame(void) {
    char text[24];

    writeGameName(text);
    drawWindow(text, RIGHT_X, RIGHT_WIDTH);
    drawRound();
    drawSide(0, RIGHT_CENTER - 62.0f);
    drawSide(1, RIGHT_CENTER + 62.0f);
    menuDraw_text("VS", RIGHT_CENTER, WINDOW_Y + (season.rules.hasCards ? 100.0f : 112.0f), 12.0f, &titleText,
                  MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(stadiumNames_get(season_getMatchStadium()), RIGHT_CENTER, WINDOW_Y + 240.0f, 12.0f, &menuSelectedText,
                  MENU_TEXT_CENTER, 220.0f);
    menuDraw_text("Up and down for the other games", RIGHT_CENTER, WINDOW_Y + 268.0f, SMALL_SIZE, &quietText,
                  MENU_TEXT_CENTER, 0.0f);
}

// Everybody's place, and what the profiles got for it
static void drawPlaces(void) {
    BOOL hasRewards = placementRewards_arePossible(placements, season.rules.teamCount);
    int games = countChampionGames();
    f32 pitch = (ROWS_HEIGHT - 72.0f) / season.rules.teamCount;
    u8 places[SEASON_MOST_TEAMS];
    f32 y = ROWS_Y + 26.0f;
    int i;

    if (pitch > 26.0f) {
        pitch = 26.0f;
    }
    season_getPlaces(places);
    drawWindow("Champion", RIGHT_X, RIGHT_WIDTH);
    if (season.rules.hasCards) {
        menuDraw_text(getTeamName(places[0]), RIGHT_CENTER, y, 18.0f, &menuSelectedText, MENU_TEXT_CENTER, 220.0f);
    } else {
        drawFace(getTeamFace(places[0]), RIGHT_X + 56.0f, y, 52.0f);
        menuDraw_text(getTeamName(places[0]), RIGHT_X + 92.0f, y, 15.0f, &menuSelectedText, MENU_TEXT_LEFT, 150.0f);
    }
    y = ROWS_Y + 66.0f;
    for (i = 0; i < season.rules.teamCount; i++, y += pitch) {
        char text[32];

        drawStripe(i, RIGHT_X, y, RIGHT_WIDTH, pitch);
        drawNumber(i + 1, RIGHT_X + 27.0f, y, 9.5f, &quietText);
        menuDraw_text(getTeamName(places[i]), RIGHT_X + 44.0f, y, 9.5f, isHuman(places[i]) ? &menuValueText : &quietText,
                      MENU_TEXT_LEFT, 94.0f);
        if (hasRewards && placements[i].owner != 0) {
            placementRewards_write(TRUE, games, &placements[i], text);
            menuDraw_text(text, RIGHT_X + RIGHT_WIDTH - 22.0f, y, 9.0f, &menuSelectedText, MENU_TEXT_RIGHT, 108.0f);
        }
    }
}

// ---- The playoffs ----

#define BOX_HEIGHT 40.0f
#define BOX_COLOR 0x10588EFF
#define BOX_GAP 8.0f
#define MOST_BOX_WIDTH 170.0f

static BOOL isSourceGame(int source) {
    return source >= SEASON_WINNER_OF;
}

// How many rounds a game has to wait for
static int getDepth(int game) {
    int depth = 0;
    int side;

    for (side = 0; side < 2; side++) {
        int source = season_getPlayoffSource(game, side);

        if (isSourceGame(source)) {
            int earlier = getDepth(source % SEASON_WINNER_OF) + 1;

            depth = earlier > depth ? earlier : depth;
        }
    }
    return depth;
}

static void drawPlayoffSide(int game, int side, f32 x, f32 y, f32 width) {
    int winner = season.isInPlayoffs ? season_getPlayoffWinner(game) : TOURNAMENT_NOBODY;
    BOOL isKnown = season.isInPlayoffs && season_getPlayoffTeam(game, side) != TOURNAMENT_NOBODY;
    BOOL hasScore = season.isInPlayoffs && season_countPlayoffGames(game) != 0;
    const MenuTextStyle* style = !isKnown || winner == !side ? &quietText : &menuValueText;
    char text[24];

    seasonSchedule_writePlayoffSide(game, side, text);
    menuDraw_text(text, x + 9.0f, y, 9.0f, style, MENU_TEXT_LEFT, width - (hasScore ? 34.0f : 16.0f));
    if (hasScore) {
        drawNumber(season_getWinsNeeded(game) > 1 ? season_getPlayoffWins(game, side) : season.playoffs[game].runs[side], x + width - 14.0f, y, 9.5f,
                   winner == side ? &menuSelectedText : style);
    }
}

static void drawPlayoffGame(int game, f32 x, f32 y, f32 width) {
    char letter[2] = "A";

    letter[0] += game;
    if (season_getPhase() == SEASON_PHASE_PLAYOFFS && season.game == game) {
        screenDraw_rect(x - 2.0f, y - 0.5f * BOX_HEIGHT - 2.0f, width + 4.0f, BOX_HEIGHT + 4.0f, 0xFF9A20FF);
    }
    screenDraw_rect(x, y - 0.5f * BOX_HEIGHT, width, BOX_HEIGHT, BOX_COLOR);
    menuDraw_text(letter, x + 0.5f * width, y - 0.5f * BOX_HEIGHT - 9.0f, 9.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    drawPlayoffSide(game, 1, x, y - 9.0f, width);
    drawPlayoffSide(game, 0, x, y + 9.0f, width);
}

// A column for each round. The letters tell where the teams of a game come from.
static void drawPlayoffs(void) {
    int games = season_getPlayoffGames();
    int columns = 0;
    int column;
    f32 pitch;
    f32 width;
    char text[40];
    int i;

    for (i = 0; i < games; i++) {
        if (getDepth(i) >= columns) {
            columns = getDepth(i) + 1;
        }
    }
    pitch = (FULL_WIDTH - 2.0f * MENU_WINDOW_SIDE - 8.0f) / columns;
    width = pitch - BOX_GAP > MOST_BOX_WIDTH ? MOST_BOX_WIDTH : pitch - BOX_GAP;
    seasonSetup_writePlayoffs(&season.rules, text);
    menuDraw_window(LEFT_X, WINDOW_Y, FULL_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(text, LEFT_X + 22.0f, TITLE_Y, TITLE_SIZE, &titleText, MENU_TEXT_LEFT, 300.0f);
    for (column = 0; column < columns; column++) {
        f32 x = LEFT_X + 0.5f * FULL_WIDTH + (column - 0.5f * (columns - 1)) * pitch - 0.5f * width;
        int count = 0;
        int k = 0;

        for (i = 0; i < games; i++) {
            count += getDepth(i) == column;
        }
        for (i = 0; i < games; i++) {
            if (getDepth(i) == column) {
                drawPlayoffGame(i, x, ROWS_Y + 6.0f + ROWS_HEIGHT * (k++ + 0.5f) / count, width);
            }
        }
    }
}

// ---- The games of a team ----

#define RESULT_ROWS 11

static void drawResult(int day, int opponent, BOOL isAtHome, const SeasonGame* game, f32 x, f32 y) {
    BOOL isPlayed = game->runs[0] != SEASON_NOT_PLAYED;
    int own = isAtHome;
    char text[16];

    drawNumber(day + 1, x + 11.0f, y, 9.5f, &quietText);
    menuDraw_text(isAtHome ? "vs" : "at", x + 36.0f, y, SMALL_SIZE, &quietText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(getTeamName(opponent), x + 51.0f, y, 9.5f, isPlayed ? &menuValueText : &quietText, MENU_TEXT_LEFT, 84.0f);
    if (isPlayed) {
        BOOL hasWon = game->runs[own] > game->runs[own ^ 1];

        menuFrame_writeNumber(
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, hasWon ? "W " : "L "), game->runs[own]), "-"),
            game->runs[own ^ 1]);
        menuDraw_text(text, x + 186.0f, y, 9.5f, hasWon ? &menuSelectedText : &quietText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawResults(void) {
    f32 pitch = ROWS_HEIGHT / RESULT_ROWS;
    int days = season_getDays(&season.rules);
    int columns = (days + RESULT_ROWS - 1) / RESULT_ROWS;
    int rows = (days + columns - 1) / columns; // the same in each column
    f32 firstX = LEFT_X + 0.5f * FULL_WIDTH - 98.0f * columns;
    int day;
    int game;

    drawWindow(getTeamName(shownTeam), LEFT_X, FULL_WIDTH);
    for (day = 0; day < RESULT_ROWS; day++) {
        drawStripe(day, LEFT_X, ROWS_Y + (day + 0.5f) * pitch, FULL_WIDTH, pitch);
    }
    for (day = 0; day < days; day++) {
        f32 x = firstX + day / rows * 196.0f;
        f32 y = ROWS_Y + (day % rows + 0.5f) * pitch;
        BOOL isPlaying = FALSE;

        for (game = 0; game < SEASON_MOST_GAMES_PER_DAY; game++) {
            int away = season_getTeam(day, game, 0);
            int home = season_getTeam(day, game, 1);

            if (away != TOURNAMENT_NOBODY && home != TOURNAMENT_NOBODY && (away == shownTeam || home == shownTeam)) {
                isPlaying = TRUE;
                drawResult(day, home == shownTeam ? away : home, home == shownTeam, &season.games[day][game], x, y);
            }
        }
        if (!isPlaying) {
            drawNumber(day + 1, x + 12.0f, y, 9.5f, &quietText);
            menuDraw_text("rests", x + 44.0f, y, 9.5f, &quietText, MENU_TEXT_LEFT, 0.0f);
        }
    }
}

static void writeControllers(char* text) {
    text = menuFrame_append(menuFrame_append(text, getTeamName(season_getMatchTeam(0))), " uses controller 1");
    if (isHuman(season_getMatchTeam(1))) {
        text = menuFrame_append(menuFrame_append(text, " and "), getTeamName(season_getMatchTeam(1)));
        text = menuFrame_append(text, " controller 2");
    }
    menuFrame_append(text, ".");
}

static void drawSeasonHelp(void) {
    static char text[160];
    const char* help = text;

    text[0] = '\0';
    if (page == PAGE_SCHEDULE) {
        help = season_canTrade() ? "Every game has its own stadium, and the second team bats last.\nThe orange line is the trade deadline."
                                 : "Every game has its own stadium, and the second team bats last.\nThe letters are the games of the playoffs.";
    } else if (page == PAGE_PLAYOFFS) {
        help = season.isInPlayoffs ? "The letters tell where the next teams come from."
                                   : "The best teams of the season play here.\nThe letters tell where the next teams come from.";
    } else if (page == PAGE_RESULTS) {
        help = "The games before the playoffs, with this team's runs first.\nUp and down show the other teams.";
    } else if (page == PAGE_TEAM) {
        help = "Everybody who has played for this team before the playoffs.\nUp and down show the other teams, left and right more players.";
    } else if (page == PAGE_AWARDS) {
        help = "Hits, home runs, runs, steals and pitching all count.\nThe finals MVP comes from the champion's team.";
    } else if (page == PAGE_HISTORY) {
        help = "The seasons that are over. Up and down show the others.";
    } else if (page == PAGE_LEADERS) {
        help = "At the end, each leader earns their team an Ultimate Team pack.\nAverages need 2 at bats or 1 inning for each game of the team.";
    } else if (seasonKeepsake_areWaiting()) {
        help = placementRewards_hasTopPack(countChampionGames())
                   ? "Everybody can keep one card from this season, and gets\na pack with a card rated 88 or higher in Ultimate Team."
                   : "Everybody can keep one card from this season in Ultimate Team.\nPacks are for the place and one for each category led.";
    } else if (!hasNextGame()) {
        help = !placementRewards_arePossible(placements, season.rules.teamCount) ? "The season is over."
               : placementRewards_hasTopPack(countChampionGames())
                   ? "Everybody also gets a pack with a card rated 88 or higher.\nAll packs are in everybody's Ultimate Team Pack Shop."
                   : "Packs are for the place and one for each category led.\nThey are in everybody's Ultimate Team Pack Shop.";
    } else {
        writeControllers(text);
        strcat(text, "\n");
        if (!seasonClinch_writeHelp(&text[strlen(text)]) && season_getPhase() == SEASON_PHASE_GAMES && season.rules.playoffs != SEASON_PLAYOFFS_NONE) {
            strcat(text, "Teams with an orange number would reach the playoffs now.");
        }
    }
    menuFrame_drawHelpLines(help, note);
}

static FooterItem* addButton(FooterItem* item, FOOTER_ICON icon, const char* name) {
    item->icon = icon;
    item->text = name;
    return item + 1;
}

static void drawFooter(void) {
    FooterItem items[6];
    FooterItem* end = items;

    if (hasNextGame()) {
        BOOL hasRoom = !seasonPacks_areWaiting() && !season_canTrade();

        if ((page == PAGE_TABLE || page == PAGE_SCHEDULE) && !(seasonPacks_areWaiting() && season_canTrade())) {
            end = addButton(end, FOOTER_UP_DOWN, "Game");
        }
        if (page == PAGE_SCHEDULE && hasRoom) {
            end = addButton(end, FOOTER_ARROWS, "Day");
        }
        end = addButton(end, FOOTER_A, "Play");
    } else if (seasonKeepsake_areWaiting()) {
        end = addButton(end, FOOTER_A, "Keep a Card");
    }
    if (seasonPacks_areWaiting()) {
        end = addButton(end, FOOTER_X, season_canTrade() ? "Packs" : "Open Packs");
    }
    if (season_canTrade()) {
        end = addButton(end, FOOTER_START, "Trade");
    }
    end = addButton(end, FOOTER_Y, "New Season");
    end = addButton(end, FOOTER_B, "Back");
    menuFrame_drawFooter(items, end - items);
}

static void drawSeason(void) {
    menuFrame_drawHeader("Season", ICON_TEAMS);
    menuFrame_drawPageArrows();
    switch (page) {
        case PAGE_TABLE:
            drawTable();
            if (hasNextGame()) {
                drawNextGame();
            } else {
                drawPlaces();
            }
            break;
        case PAGE_SCHEDULE:
            seasonSchedule_draw();
            break;
        case PAGE_PLAYOFFS:
            drawPlayoffs();
            break;
        case PAGE_RESULTS:
            drawResults();
            break;
        case PAGE_LEADERS:
            seasonLeaders_draw();
            break;
        case PAGE_AWARDS:
            seasonAwards_draw();
            break;
        case PAGE_HISTORY:
            seasonHistory_draw();
            break;
        case PAGE_TEAM:
            seasonLeaders_drawTeam(shownTeam, playerPage);
            break;
    }
    if (seasonSettle_isOpen()) {
        seasonSettle_draw();
        return;
    }
    drawSeasonHelp();
    if (seasonPacks_isOpen()) {
        seasonPacks_draw();
    } else {
        drawFooter();
    }
}

static void drawTask(void) {
    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (isSetupShown) {
        seasonSetup_draw();
    } else {
        drawSeason();
    }
}

static void updateBackgroundTask(void) {
    if (isClosing) {
        removeGraphicsElementFromScene(currentDrawingItem);
        removeCurrentDrawingItem();
    }
}

static void openBackgroundTask(void) {
    addGraphicsElementToScene(currentDrawingItem, menuFrame_background);
    currentDrawingItem->func = updateBackgroundTask;
}

// ---- The screen ----

static void getOwner(int matchTeam, TeamOwner* owner) {
    const SeasonTeam* team = &season.teams[season_getMatchTeam(matchTeam)];

    owner->player = team->player;
    owner->profile = team->owner;
}

static void pickProfiles(void) {
    TeamOwner owners[TEAMS_PER_GAME];

    getOwner(0, &owners[0]);
    getOwner(1, &owners[1]);
    teamOwners_pickProfiles(&owners[0], &owners[1]);
}

static void startGame(void) {
    TournamentTeam teams[TEAMS_PER_GAME];
    int i;

    for (i = 0; i < TEAMS_PER_GAME; i++) {
        const SeasonTeam* team = &season.teams[season_getMatchTeam(i)];

        teams[i].player = team->player;
        teams[i].team = team->u.fixed;
        teams[i].kinds = 0;
    }
    season_useRules();
    tournamentScreen_prepareMatch(&teams[0], &teams[1], FALSE, season_getMatchStadium());
    g_d_GameSettings.home_AwaySetting = season_isAtHome(0);
    season_startMatch();
    tournament_startGame();
}

void seasonScreen(void) {
    switch (step) {
        case STEP_ENTER:
            if (sceneTransition.covered) {
                step = STEP_OPEN;
            }
            break;
        case STEP_OPEN:
            isClosing = isStartingGame = isOpeningCards = FALSE;
            season_load();
            if (season_getPhase() == SEASON_PHASE_NONE) {
                showSetup(FALSE);
            } else {
                int lastPage = page;
                int lastTeam = shownTeam;

                showSeason();
                if (packTeam != TOURNAMENT_NOBODY) {
                    returnFromPacks(lastPage, lastTeam);
                }
                if (ultimateTeam_takeNews()) {
                    note = cardClubMenu_getNews();
                }
            }
            menuDraw_init();
            insertSceneTask(openBackgroundTask, 0x3000);
            insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
            changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
            break;
        case STEP_SETUP:
        case STEP_SEASON:
            if (sceneTransition.state == SCENE_TRANSITION_NONE) {
                updateInput();
            }
            break;
        case STEP_LEAVE:
            if (sceneTransition.covered) {
                if (isStartingGame || isOpeningCards) {
                    pickProfiles();
                }
                if (isStartingGame) {
                    startGame();
                }
                isClosing = TRUE;
                step = STEP_ENTER;
                if (packTeam != TOURNAMENT_NOBODY) {
                    if (isTrading) {
                        cardPacksScreen_openSeasonTrades(packTeam);
                    } else if (isKeeping) {
                        cardPacksScreen_openSeasonKeepsakes(packTeam);
                    } else {
                        cardPacksScreen_openSeasonPacks(packTeam);
                    }
                    changeScreenVariables(MENU_SCREEN_CARD_PACKS);
                } else if (isOpeningCards) {
                    cardPacksScreen_openForSeason();
                    changeScreenVariables(MENU_SCREEN_CARD_PACKS);
                } else {
                    changeScreenVariables(MENU_SCREEN_MAIN_MENU);
                }
            }
            break;
    }
}

BOOL seasonScreen_takeResult(void) {
    BOOL result = isStartingGame;

    isStartingGame = FALSE;
    return result;
}

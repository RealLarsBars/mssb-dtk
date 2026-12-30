#include "menus/mods_menu/tournament_menu.h"
#include "main/frontend/game_settings_init.h"
#include "main/frontend/game_settings_screen.h"
#include "main/frontend/mb_subfunc.h"
#include "main/frontend/start_game.h"
#include "main/mods/ultimate_team.h"
#include "main/mods/card_box.h"
#include "main/mods/character_names.h"
#include "main/mods/duplicates.h"
#include "main/mods/new_parks.h"
#include "main/mods/saved_teams.h"
#include "main/mods/stadium_names.h"
#include "main/mods/tournament.h"
#include "main/system/controller.h"
#include "main/system/input_types.h"
#include "main/system/scene_task_list.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "main/ui/scene_transition.h"
#include "main/ui/spani_default.h"
#include "menus/character_select/character_select.h"
#include "main/mods/menu_frame.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/card_club_menu.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/placement_rewards.h"
#include "menus/mods_menu/rematch_teams.h"
#include "menus/mods_menu/saved_teams_menu.h"
#include "menus/mods_menu/team_owners.h"
#include "menus/system/menu_screen.h"
#include "menus/system/yd_step.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
    ICON_ARROW_UP = 346,
};

typedef enum _TOURNAMENT_STEP {
    TOURNAMENT_STEP_ENTER,
    TOURNAMENT_STEP_OPEN,
    TOURNAMENT_STEP_SETUP,
    TOURNAMENT_STEP_BRACKET,
    TOURNAMENT_STEP_LEAVE,
} TOURNAMENT_STEP;

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

static TOURNAMENT_STEP step;
static BOOL isBracketShown; // or else the teams are being picked
static BOOL isClosing;      // tells the drawing tasks to end
static BOOL isStartingGame;
static BOOL isOpeningPacks;
static BOOL wasOpeningPacks;
static BOOL isReturning;
static int row;
static int nextGame;
static const char* note; // below the help, in orange
static int stadium = STADIUM_RANDOM;
static Placement placements[TOURNAMENT_MOST_TEAMS]; // of each team, once it is over

// ---- The teams to pick from: every captain with random teammates, then the saved teams ----

#define CHOICE_COUNT (NUM_CAPTAINS + SAVED_TEAM_COUNT)

// Kept for the next tournament.
static TeamOwner owners[TOURNAMENT_MOST_TEAMS];
static u8 choices[TOURNAMENT_MOST_TEAMS];
static BOOL hasSetups;

static const SavedTeam* getSavedTeam(int choice) {
    return choice < NUM_CAPTAINS ? NULL : &savedTeams[choice - NUM_CAPTAINS];
}

static int getCaptain(int choice) {
    return choice < NUM_CAPTAINS ? captainIDOrderedOnCapSS[choice] : savedTeams_getCaptain(choice - NUM_CAPTAINS);
}

static const char* getChoiceName(int choice) {
    return choice < NUM_CAPTAINS ? characterNames[getCaptain(choice)] : getSavedTeam(choice)->name;
}

static BOOL isFree(int choice, int teamCount) {
    int i;

    if (choice >= NUM_CAPTAINS && !savedTeams_isSaved(choice - NUM_CAPTAINS)) {
        return FALSE;
    }
    for (i = 0; i < teamCount; i++) {
        if (i != row && choices[i] == choice) {
            return FALSE;
        }
    }
    return TRUE;
}

// With card packs, each of the first two controllers has a team at most.
#define MOST_CARD_PLAYERS 2

static int countHumans(void) {
    return teamOwners_countPeople(owners, tournament_getWantedTeams());
}

static void changePlayer(void) {
    do {
        teamOwners_change(owners, tournament_getWantedTeams(), row, 1);
    } while (tournament_areCardPacksWanted() && countHumans() > MOST_CARD_PLAYERS);
}

// Not everything may be possible any more after another choice of teams, or without a profile.
static void initSetups(void) {
    int teamCount = tournament_getWantedTeams();
    int i;

    if (!hasSetups) {
        hasSetups = TRUE;
        teamOwners_init(owners, TOURNAMENT_MOST_TEAMS);
        for (i = 0; i < TOURNAMENT_MOST_TEAMS; i++) {
            choices[i] = i;
        }
    }
    for (row = 0; row < TOURNAMENT_MOST_TEAMS; row++) {
        if (owners[row].profile != 0 && !profiles_isMade(owners[row].profile - 1)) {
            owners[row].profile = 0;
        }
    }
    for (row = teamCount - 1; row > 0; row--) {
        if (owners[row].player == TOURNAMENT_PLAYER_HUMAN && tournament_areCardPacksWanted() && countHumans() > MOST_CARD_PLAYERS) {
            owners[row].player = TOURNAMENT_PLAYER_CPU_NORMAL;
            owners[row].profile = 0;
        }
    }
}

static void changeTeam(int direction) {
    int teamCount = tournament_getWantedTeams();

    do {
        choices[row] = (choices[row] + CHOICE_COUNT + direction) % CHOICE_COUNT;
    } while (!isFree(choices[row], teamCount));
}

// Every captain's teammates are drafted now, two teams at a time as the game does.
static void createTournament(void) {
    int teamCount = tournament_getWantedTeams();
    int i;
    int side;

    for (i = 0; i < teamCount; i += 2) {
        for (side = 0; side < TEAMS_PER_GAME; side++) {
            Static_Stats_Tables.captainSelectedID[side] = getCaptain(choices[i + side]);
        }
        matchTeams_draft();
        for (side = 0; side < TEAMS_PER_GAME; side++) {
            int choice = choices[i + side];
            TournamentTeam* team = &tournament.teams[i + side];

            memset(team, 0, sizeof(*team));
            team->player = owners[i + side].player;
            team->owner = owners[i + side].profile;
            if (getSavedTeam(choice) != NULL) {
                team->team = *getSavedTeam(choice);
            } else {
                savedTeams_copyFromLineup(&team->team, side, getChoiceName(choice));
            }
        }
    }
    tournament_start(teamCount);
}

// The players have picked their nine cards.
static void createCardTournament(void) {
    int teamCount = tournament_getWantedTeams();
    int player = 0;
    int i;

    for (i = 0; i < teamCount; i++) {
        TournamentTeam* team = &tournament.teams[i];

        memset(team, 0, sizeof(*team));
        team->player = owners[i].player;
        team->owner = owners[i].profile;
        if (team->player == TOURNAMENT_PLAYER_HUMAN) {
            cardPacks_getTeam(player++, &team->team, &team->kinds);
        } else {
            cardPacks_makeCpuTeam(i + 1, &team->team, &team->kinds);
        }
    }
    tournament_start(teamCount);
}

// ---- Starting a game ----

static BOOL isHumanGame(int team) {
    return tournament.teams[tournament_getMatchTeam(team)].player == TOURNAMENT_PLAYER_HUMAN;
}

// What captain select, stadium select and the game setup screen leave for a match
void tournamentScreen_prepareMatch(const TournamentTeam* first, const TournamentTeam* second, BOOL hasCards, int park) {
    static const u8 cpuLevels[TOURNAMENT_PLAYER_COUNT] = { 0, 3, 2, 1 }; // InningSettings.aiDifficulty
    BOOL isTwoPlayers = second->player == TOURNAMENT_PLAYER_HUMAN;

    if (hasCards) {
        cardBox_startGame();
    } else {
        cardBox_stopGame();
    }
    matchTeams_use(&first->team, &second->team);
    if (hasCards) {
        cardPacks_addBonuses(0, &first->team, first->kinds);
        cardPacks_addBonuses(1, &second->team, second->kinds);
        setCaptainLocInRoster();
    }
    g_d_GameSettings.p2_CPU_match_code = isTwoPlayers ? P2_CPU_CODE_2_PLAYER_GAME : P2_CPU_CODE_1_PLAYER_GAME;
    Static_Stats_Tables.playerNumberByPort[0] = 0;
    if (isTwoPlayers) {
        Static_Stats_Tables.playerNumberByPort[1] = 1;
    } else {
        inningSetting.aiDifficulty = cpuLevels[second->player];
    }
    setPortOfEachPlayer();
    if (park == STADIUM_RANDOM) {
        selectRandomStadium();
    } else {
        newParks_choose(park);
    }
    // The rules of the Mods menu
    Static_Stats_Tables.gameSettingsInitialized = FALSE;
    initGameSettingsScreenState();
    gameSettings.step = GAME_SETTINGS_STEP_STADIUM_SELECT; // that screen isn't open
    applyGameSettings();
    g_d_GameSettings.home_AwaySetting = randRangeInclusive(0, 1);
}

// ---- Input ----

static void getOwner(const TournamentTeam* team, TeamOwner* owner) {
    owner->player = team->player;
    owner->profile = team->owner;
}

// The controllers get the profiles of the first two people, who open the packs.
static void pickForPacks(void) {
    TeamOwner found[TEAMS_PER_GAME];
    int count = 0;
    int i;

    for (i = 0; i < tournament_getWantedTeams() && count < MOST_CARD_PLAYERS; i++) {
        if (owners[i].player == TOURNAMENT_PLAYER_HUMAN) {
            found[count++] = owners[i];
        }
    }
    if (count == 1) {
        found[1].player = TOURNAMENT_PLAYER_CPU_NORMAL;
    }
    teamOwners_pickProfiles(&found[0], &found[1]);
}

static void pickForGame(void) {
    TeamOwner first;
    TeamOwner second;

    getOwner(&tournament.teams[tournament_getMatchTeam(0)], &first);
    getOwner(&tournament.teams[tournament_getMatchTeam(1)], &second);
    teamOwners_pickProfiles(&first, &second);
}

static void leave(BOOL isStarting) {
    isStartingGame = isStarting;
    step = TOURNAMENT_STEP_LEAVE;
    playModsMenuSound(isStarting ? MENU_SFX_CONFIRM : MENU_SFX_CANCEL);
    changeScene(isStarting ? SCENE_TRANSITION_TO_MATCH : SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
}

static void showSetup(void) {
    initSetups();
    row = 0;
    note = "";
    isBracketShown = FALSE;
    step = TOURNAMENT_STEP_SETUP;
}

// The champion, who lost the final, and everybody else by the round that they reached
static int getPlace(int team) {
    int place = 0;
    int game;

    for (game = tournament_getGameCount() - 1; game >= 0; game--) {
        int winner = tournament.games[game].winner;

        if (winner != TOURNAMENT_NOBODY && tournament_getTeam(game, winner ^ 1) == team) {
            return tournament_getGameCount() - game;
        }
    }
    return place;
}

static int countChampionGames(void) {
    return tournament.teamCount == TOURNAMENT_MOST_TEAMS ? 3 : 2;
}

static void endTournament(void) {
    int i;

    for (i = 0; i < tournament.teamCount; i++) {
        placements[i].owner = tournament.teams[i].owner;
        placements[i].place = getPlace(i);
        placements[i].bonus = 0;
    }
    if (!tournament.isRewarded) {
        tournament.isRewarded = TRUE;
        placementRewards_give(placements, tournament.teamCount, FALSE, countChampionGames());
        tournament_noteChange();
    }
}

static void showBracket(void) {
    nextGame = tournament_getNextGame();
    if (nextGame == TOURNAMENT_NOBODY) {
        endTournament();
    }
    note = "";
    isBracketShown = TRUE;
    step = TOURNAMENT_STEP_BRACKET;
}

static void updateSetup(u16 pressed, u16 repeated) {
    int teamCount = tournament_getWantedTeams();

    if (pressed & INPUT_BUTTON_B) {
        if (tournament_isOpen()) {
            showBracket();
            playModsMenuSound(MENU_SFX_CANCEL);
        } else {
            leave(FALSE);
        }
    } else if (pressed & INPUT_BUTTON_START) {
        if (tournament_areCardPacksWanted() && countHumans() != 0) {
            isOpeningPacks = TRUE;
            step = TOURNAMENT_STEP_LEAVE;
            playModsMenuSound(MENU_SFX_CONFIRM);
            changeScene(SCENE_TRANSITION_FADE_OUT, MENU_SCENE_DURATION);
            return;
        }
        if (tournament_areCardPacksWanted()) {
            createCardTournament();
        } else {
            createTournament();
        }
        showBracket();
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if (pressed & INPUT_BUTTON_A) {
        changePlayer();
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        row = (row + teamCount + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % teamCount;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if ((repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) && !tournament_areCardPacksWanted()) {
        changeTeam((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateBracket(u16 pressed, u16 repeated) {
    if (pressed & INPUT_BUTTON_B) {
        leave(FALSE);
    } else if (pressed & INPUT_BUTTON_Y) {
        showSetup(); // the old one stays until the new one begins
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (nextGame == TOURNAMENT_NOBODY) {
        return;
    } else if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_START)) {
        if (isHumanGame(1) && g_PadInput[1].err == PAD_ERR_NO_CONTROLLER) {
            note = "Plug in controller 2 to play this game.";
            playModsMenuSound(MENU_SFX_DENIED);
            return;
        }
        leave(TRUE);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        stadium = stadiumNames_getNext(stadium, (repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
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
    if (step == TOURNAMENT_STEP_SETUP) {
        updateSetup(pressed, repeated);
    } else {
        updateBracket(pressed, repeated);
    }
}

// ---- Drawing the teams ----

#define SETUP_X 14.0f
#define SETUP_Y 44.0f
#define SETUP_WIDTH 256.0f
#define SETUP_HEIGHT 300.0f
#define SETUP_ROW ((SETUP_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / TOURNAMENT_MOST_TEAMS)
#define PLAYER_X 57.0f
#define FACE_X 112.0f
#define NAME_X 130.0f
#define NAME_WIDTH 108.0f
#define FACE_SIZE 25.0f
#define TEXT_SIZE 10.0f

static void drawFace(int character, f32 x, f32 y, f32 size, u32 rgba) {
    screenDraw_icon(GLYPHS, PICTURE_FACES + character, x, y, size, 0, rgba);
}

static void drawChosenTeam(void) {
    const SavedTeam* team = getSavedTeam(choices[row]);

    if (team != NULL) {
        savedTeamsMenu_drawTeam(team);
        return;
    }
    savedTeamsMenu_drawWindow(getChoiceName(choices[row]));
    drawFace(getCaptain(choices[row]), 453.0f, 160.0f, 96.0f, COLOR_WHITE);
    menuDraw_text(mods_isCaptainOptional() ? "9 random players" : "Captain with 8 random teammates", 453.0f, 236.0f, 11.0f,
                  &menuValueText, MENU_TEXT_CENTER, 300.0f);
    menuDraw_text("They are drafted when you start.", 453.0f, 256.0f, 11.0f, &quietText, MENU_TEXT_CENTER, 300.0f);
}

static void drawCards(void) {
    savedTeamsMenu_drawWindow("Card Packs");
    menuDraw_text("Open 3 packs of 5 cards", 453.0f, 150.0f, 12.0f, &menuValueText, MENU_TEXT_CENTER, 300.0f);
    menuDraw_text("and pick your best nine.", 453.0f, 170.0f, 12.0f, &menuValueText, MENU_TEXT_CENTER, 300.0f);
    menuDraw_text("You keep that team until", 453.0f, 210.0f, 11.0f, &quietText, MENU_TEXT_CENTER, 300.0f);
    menuDraw_text("the tournament is over.", 453.0f, 228.0f, 11.0f, &quietText, MENU_TEXT_CENTER, 300.0f);
}

static void drawSetup(void) {
    static const FooterItem cardsFooter[] = {
        { FOOTER_UP_DOWN, "Team" }, { FOOTER_A, "Who Plays" }, { FOOTER_START, "Begin" }, { FOOTER_B, "Back" },
    };
    static const FooterItem footer[] = {
        { FOOTER_ARROWS, "Team" }, { FOOTER_A, "Who Plays" }, { FOOTER_START, "Begin" }, { FOOTER_B, "Back" },
    };
    int teamCount = tournament_getWantedTeams();
    BOOL isCards = tournament_areCardPacksWanted();
    f32 pitch = SETUP_ROW * TOURNAMENT_MOST_TEAMS / teamCount;
    int i;

    menuFrame_drawHeader("Tournament", ICON_TEAMS);
    menuDraw_window(SETUP_X, SETUP_Y, SETUP_WIDTH, SETUP_HEIGHT);
    menuDraw_text(teamCount == 4 ? "4 Teams" : "8 Teams", SETUP_X + 22.0f, SETUP_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < teamCount; i++) {
        f32 y = SETUP_Y + MENU_WINDOW_TOP + (i + 0.5f) * pitch;

        // The first two play each other, then the next two, and so on.
        if (i % 4 < 2) {
            screenDraw_rect(SETUP_X + MENU_WINDOW_SIDE, y - 0.5f * pitch, SETUP_WIDTH - 2.0f * MENU_WINDOW_SIDE, pitch, MENU_WINDOW_STRIPE);
        }
        if (i == row) {
            menuDraw_orangePill(SETUP_X + MENU_WINDOW_SIDE + 3.0f, y, SETUP_WIDTH - 2.0f * MENU_WINDOW_SIDE - 6.0f, 28.0f);
        }
        menuDraw_text(teamOwners_getName(owners, i), SETUP_X + PLAYER_X, y, 8.0f,
                      i == row || owners[i].player == TOURNAMENT_PLAYER_HUMAN ? &menuValueText : &quietText, MENU_TEXT_CENTER, 78.0f);
        if (isCards) {
            menuDraw_text(owners[i].player == TOURNAMENT_PLAYER_HUMAN ? "Opens 3 packs" : "Random cards", SETUP_X + FACE_X, y, TEXT_SIZE,
                          &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
            continue;
        }
        drawFace(getCaptain(choices[i]), SETUP_X + FACE_X, y, FACE_SIZE, COLOR_WHITE);
        menuDraw_text(getChoiceName(choices[i]), SETUP_X + NAME_X, y, TEXT_SIZE, &menuValueText, MENU_TEXT_LEFT, NAME_WIDTH);
    }
    if (isCards) {
        drawCards();
        menuFrame_drawFooter(cardsFooter, ARRAY_COUNT(cardsFooter));
        menuFrame_drawHelpLines("One or two people can play, each with their own team.\nTeams with the same shade play each other first.", note);
        return;
    }
    drawChosenTeam();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelpLines("Left and right pick a captain or one of your saved teams.\nTeams with the same shade play each other first.", note);
}

// ---- Drawing the bracket ----

#define BRACKET_CENTER_Y 172.0f
#define BRACKET_HEIGHT 220.0f
#define BOX_HEIGHT 32.0f
#define BOX_COLOR 0x10588EFF
#define LOSER_COLOR 0x0A2250C0
#define EMPTY_COLOR 0x0A2250A0
#define LOSER_SHADE 0x787878FF
#define LINE_COLOR 0x9DB6CCFF
#define WIDE_BOX 126.0f

// A box of the upper or lower team of a game
typedef struct BracketBox {
    f32 x;
    f32 y; // its middle
    f32 width;
} BracketBox;

static BOOL isFinal(int game) {
    return game == tournament_getGameCount() - 1;
}

// The left half of the bracket holds the upper teams of the final, the right half the lower ones.
static void getBox(int game, int side, BracketBox* box) {
    int firstRoundGames = tournament.teamCount / 2;
    int gamesOnSide;
    int place;

    if (isFinal(game)) {
        box->width = 60.0f;
        box->x = side == 0 ? 252.0f : 328.0f;
        box->y = BRACKET_CENTER_Y;
        return;
    }
    if (game < firstRoundGames) {
        gamesOnSide = firstRoundGames / 2;
        box->width = WIDE_BOX;
        box->x = 20.0f;
    } else {
        gamesOnSide = 1;
        game -= firstRoundGames;
        box->width = 60.0f;
        box->x = 170.0f;
    }
    place = 2 * (game % gamesOnSide) + side;
    if (game >= gamesOnSide) {
        box->x = 640.0f - box->x - box->width;
    }
    box->y = BRACKET_CENTER_Y + BRACKET_HEIGHT * ((place + 0.5f) / (2 * gamesOnSide) - 0.5f);
    // Two teams that meet are closer to each other.
    if (gamesOnSide == 2) {
        box->y += side == 0 ? 8.0f : -8.0f;
    }
}

static void drawLine(f32 x0, f32 y0, f32 x1, f32 y1) {
    f32 left = x0 < x1 ? x0 : x1;
    f32 top = y0 < y1 ? y0 : y1;

    screenDraw_rect(left - 1.0f, top - 1.0f, __fabs(x1 - x0) + 2.0f, __fabs(y1 - y0) + 2.0f, LINE_COLOR);
}

// From both teams of a game to the box of its winner
static void drawLines(int game) {
    int firstRoundGames = tournament.teamCount / 2;
    BracketBox to;
    int side;

    if (isFinal(game)) {
        return;
    }
    getBox(firstRoundGames + game / 2, game % 2, &to);
    for (side = 0; side < 2; side++) {
        BracketBox from;
        BOOL isOnLeft;
        f32 start;
        f32 end;
        f32 middle;

        getBox(game, side, &from);
        isOnLeft = from.x < to.x;
        start = isOnLeft ? from.x + from.width : from.x;
        end = isOnLeft ? to.x : to.x + to.width;
        middle = isOnLeft ? start + 10.0f : start - 10.0f;
        drawLine(start, from.y, middle, from.y);
        drawLine(middle, from.y, middle, to.y);
        drawLine(middle, to.y, end, to.y);
    }
}

static void writeNumber(int number, char* text) {
    if (number >= 10) {
        *text++ = '0' + number / 10 % 10;
    }
    *text++ = '0' + number % 10;
    *text = '\0';
}

static void drawBox(int game, int side) {
    const TournamentGame* result = &tournament.games[game];
    int index = tournament_getTeam(game, side);
    BOOL isPlayed = result->winner != TOURNAMENT_NOBODY;
    BOOL isLoser = isPlayed && result->winner != side;
    BOOL isWide;
    const TournamentTeam* team;
    TeamOwner owner;
    BracketBox box;
    char score[4];

    getBox(game, side, &box);
    if (game == nextGame) {
        menuDraw_orangePill(box.x, box.y, box.width, BOX_HEIGHT);
    } else {
        menuDraw_pill(box.x, box.y, box.width, BOX_HEIGHT, index == TOURNAMENT_NOBODY ? EMPTY_COLOR : isLoser ? LOSER_COLOR : BOX_COLOR);
    }
    if (index == TOURNAMENT_NOBODY) {
        return;
    }
    team = &tournament.teams[index];
    isWide = box.width == WIDE_BOX;
    drawFace(SAVED_TEAM_CAPTAIN(&team->team), box.x + (isPlayed || isWide ? 19.0f : 0.5f * box.width), box.y, FACE_SIZE,
             isLoser ? LOSER_SHADE : COLOR_WHITE);
    if (isWide) {
        f32 textWidth = isPlayed ? 60.0f : 82.0f;

        menuDraw_text(team->team.name, box.x + 35.0f, box.y - 5.5f, 8.5f, isLoser ? &quietText : &menuValueText, MENU_TEXT_LEFT, textWidth);
        getOwner(team, &owner);
        menuDraw_text(teamOwners_getName(&owner, 0), box.x + 35.0f, box.y + 7.0f, 6.0f, isLoser || game != nextGame ? &quietText : &menuValueText,
                      MENU_TEXT_LEFT, textWidth);
    }
    if (isPlayed) {
        writeNumber(result->score[side], score);
        menuDraw_text(score, box.x + box.width - 14.0f, box.y, 12.0f, isLoser ? &quietText : &menuValueText, MENU_TEXT_CENTER, 20.0f);
    }
}

static const char* getRoundName(void) {
    if (nextGame == TOURNAMENT_NOBODY) {
        return "Champion";
    }
    if (isFinal(nextGame)) {
        return "Final";
    }
    return tournament.teamCount == TOURNAMENT_MOST_TEAMS && nextGame < TOURNAMENT_MOST_TEAMS / 2 ? "Quarterfinals" : "Semifinals";
}

static void drawChampion(void) {
    const SavedTeam* team = &tournament.teams[tournament_getChampion()].team;

    drawFace(SAVED_TEAM_CAPTAIN(team), 320.0f, 94.0f, 74.0f, COLOR_WHITE);
    menuDraw_text(team->name, 320.0f, 140.0f, 12.0f, &menuSelectedText, MENU_TEXT_CENTER, 140.0f);
}

static void drawRewards(void) {
    char text[160];
    char* end = text;
    int shown = 0;
    int place;
    int i;

    if (!placementRewards_arePossible(placements, tournament.teamCount)) {
        menuFrame_drawHelpLines("The tournament is over.", "");
        return;
    }
    // There is room for the best two people.
    for (place = 0; place < TOURNAMENT_MOST_TEAMS; place++) {
        for (i = 0; i < tournament.teamCount && shown < 2; i++) {
            if (placements[i].place == place && placements[i].owner != 0) {
                shown++;
                end = menuFrame_append(menuFrame_append(end, profiles_getName(placements[i].owner - 1)), " wins ");
                placementRewards_write(FALSE, countChampionGames(), &placements[i], end);
                end = menuFrame_append(end + strlen(end), ". ");
            }
        }
    }
    menuFrame_append(end, "\nEverybody's packs are in their Ultimate Team Pack Shop.");
    menuFrame_drawHelpLines(text, "");
}

static void addPlayer(int team, char* text) {
    strcat(text, tournament.teams[tournament_getMatchTeam(team)].team.name);
    strcat(text, isHumanGame(team) ? (team == 0 ? " uses controller 1" : " uses controller 2") : " is a CPU team");
}

static void drawNextGame(void) {
    char text[2 * (SAVED_TEAM_NAME_LENGTH + 24)];

    menuDraw_pill(190.0f, 322.0f, 260.0f, 28.0f, BOX_COLOR);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, 175.0f, 322.0f, 17.0f, 3, COLOR_WHITE);
    screenDraw_icon(GLYPHS, ICON_ARROW_UP, 465.0f, 322.0f, 17.0f, 1, COLOR_WHITE);
    menuDraw_text(stadiumNames_get(stadium), 320.0f, 322.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER, 230.0f);
    text[0] = '\0';
    addPlayer(0, text);
    strcat(text, ".\n");
    addPlayer(1, text);
    strcat(text, ".");
    menuFrame_drawHelpLines(text, note);
}

static void drawBracket(void) {
    static const FooterItem nextFooter[] = {
        { FOOTER_ARROWS, "Stadium" }, { FOOTER_A, "Play" }, { FOOTER_Y, "New Tournament" }, { FOOTER_B, "Back" },
    };
    static const FooterItem overFooter[] = { { FOOTER_Y, "New Tournament" }, { FOOTER_B, "Back" } };
    int game;

    menuFrame_drawHeader(getRoundName(), ICON_TEAMS);
    for (game = 0; game < tournament_getGameCount(); game++) {
        drawLines(game);
    }
    for (game = 0; game < tournament_getGameCount(); game++) {
        drawBox(game, 0);
        drawBox(game, 1);
    }
    if (nextGame != TOURNAMENT_NOBODY) {
        drawNextGame();
        menuFrame_drawFooter(nextFooter, ARRAY_COUNT(nextFooter));
    } else {
        drawChampion();
        drawRewards();
        menuFrame_drawFooter(overFooter, ARRAY_COUNT(overFooter));
    }
}

static void drawTask(void) {
    if (isClosing) {
        removeCurrentDrawingItem();
        return;
    }
    screenDraw_begin(MENU_DRAW_LAYER);
    if (isBracketShown) {
        drawBracket();
    } else {
        drawSetup();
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

void tournamentScreen(void) {
    BOOL hasTeams;

    switch (step) {
    case TOURNAMENT_STEP_ENTER:
        if (sceneTransition.covered) {
            step = TOURNAMENT_STEP_OPEN;
        }
        break;
    case TOURNAMENT_STEP_OPEN:
        isClosing = isStartingGame = isOpeningPacks = FALSE;
        hasTeams = wasOpeningPacks && cardPacksScreen_hasTournamentTeams();
        if (hasTeams) {
            createCardTournament();
        }
        if (tournament_isOpen() && (hasTeams || !wasOpeningPacks)) {
            showBracket();
            if (ultimateTeam_takeNews()) {
                note = cardClubMenu_getNews();
            }
        } else {
            showSetup();
        }
        menuDraw_init();
        insertSceneTask(openBackgroundTask, 0x3000);
        insertSceneTask(drawTask, SCREEN_DRAW_PRIORITY);
        changeScene(SCENE_TRANSITION_FADE_IN, MENU_SCENE_DURATION);
        break;
    case TOURNAMENT_STEP_SETUP:
    case TOURNAMENT_STEP_BRACKET:
        if (sceneTransition.state == SCENE_TRANSITION_NONE) {
            updateInput();
        }
        break;
    case TOURNAMENT_STEP_LEAVE:
        if (sceneTransition.covered) {
            if (isStartingGame) {
                pickForGame();
                tournamentScreen_prepareMatch(&tournament.teams[tournament_getMatchTeam(0)],
                                              &tournament.teams[tournament_getMatchTeam(1)], tournament.hasCardPacks, stadium);
                tournament_startGame();
            }
            isClosing = TRUE;
            step = TOURNAMENT_STEP_ENTER;
            wasOpeningPacks = isOpeningPacks;
            if (isOpeningPacks) {
                pickForPacks();
                cardPacksScreen_openForTournament(countHumans());
                changeScreenVariables(MENU_SCREEN_CARD_PACKS);
            } else {
                changeScreenVariables(MENU_SCREEN_MAIN_MENU);
            }
        }
        break;
    }
}

BOOL tournamentScreen_takeResult(void) {
    BOOL result = isStartingGame;

    isStartingGame = FALSE;
    return result;
}

void tournamentScreen_return(void) {
    isReturning = TRUE;
}

BOOL tournamentScreen_isReturning(void) {
    BOOL result = isReturning;

    isReturning = FALSE;
    return result;
}

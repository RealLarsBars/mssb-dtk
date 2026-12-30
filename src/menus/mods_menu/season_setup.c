#include "menus/mods_menu/season_setup.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/saved_teams.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/team_management/orderchange.h"
#include "main/team_management/roster_data.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/mods_menu.h"
#include "menus/mods_menu/rematch_teams.h"
#include "menus/mods_menu/team_owners.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
};

typedef enum _PAGE { PAGE_FORMAT, PAGE_CARDS, PAGE_PLAYERS, PAGE_COUNT } PAGE;

typedef enum _ROW {
    ROW_TEAMS,
    ROW_GROUPS,
    ROW_ROUNDS,
    ROW_PLAYOFFS,
    ROW_PLAYOFF_TEAMS,
    ROW_SERIES,
    FORMAT_ROWS,
    ROW_SOURCE = FORMAT_ROWS, // where the teams come from
    ROW_FIRST_PACKS,
    ROW_NEW_PACKS,
    ROW_TRADES,
    ROW_COUNT
} ROW;

#define FEWEST_TEAMS 2
#define MOST_ROUNDS MENU_MOST_CHOICES
#define FEWEST_FIRST_PACKS (SEASON_TEAM_CARDS / SEASON_PACK_CARDS)
#define CAPTAIN_CHOICES (NUM_CAPTAINS + SAVED_TEAM_COUNT) // a captain with random teammates, or after them a saved team

static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };
static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };

#define MOST_GAME_PACKS 5

// Kept for the next season
static SeasonRules rules = { 4, 1, 2, SEASON_PLAYOFFS_KNOCKOUT, 4, 1, TRUE, FEWEST_FIRST_PACKS, 1, 0, SEASON_TRADES_LATE + 1 };
static TeamOwner owners[SEASON_MOST_TEAMS];
static u8 captains[SEASON_MOST_TEAMS];
static BOOL hasTeams;

static int page;
static int row;
static int team; // the row of the players' page
static const char* note;

// ---- The rules ----

static int countMostGroups(void) {
    int most = rules.teamCount / SEASON_FEWEST_IN_GROUP;

    return most < 1 ? 1 : most > SEASON_MOST_GROUPS ? SEASON_MOST_GROUPS : most;
}

static int countMostRounds(void) {
    SeasonRules one = rules;
    int most;

    one.rounds = 1;
    most = SEASON_MOST_DAYS / season_getDays(&one);
    return most > MOST_ROUNDS ? MOST_ROUNDS : most;
}

// How many sizes of these playoffs the season has enough teams for
static int countPlayoffSizes(int playoffs) {
    int count;
    const u8* sizes = season_getPlayoffSizes(playoffs, &count);

    while (count > 0 && sizes[count - 1] > rules.teamCount) {
        count--;
    }
    return count;
}

static BOOL arePlayoffsPossible(int playoffs) {
    return playoffs == SEASON_PLAYOFFS_NONE || countPlayoffSizes(playoffs) != 0;
}

// The place of the size among those of the playoffs. If it isn't one, it becomes the next smaller one.
static int fixPlayoffSize(void) {
    int count;
    const u8* sizes = season_getPlayoffSizes(rules.playoffs, &count);
    int place = countPlayoffSizes(rules.playoffs) - 1;

    if (place < 0) {
        return 0;
    }
    while (place > 0 && sizes[place] > rules.playoffTeams) {
        place--;
    }
    rules.playoffTeams = sizes[place];
    return place;
}

// After another number of teams, not everything may be possible any more.
static void fixRules(void) {
    if (rules.groups > countMostGroups()) {
        rules.groups = countMostGroups();
    }
    if (rules.rounds > countMostRounds()) {
        rules.rounds = countMostRounds();
    }
    if (!arePlayoffsPossible(rules.playoffs)) {
        rules.playoffs = SEASON_PLAYOFFS_KNOCKOUT;
    }
    fixPlayoffSize();
}

static BOOL isRowUsed(int which) {
    switch (which) {
        case ROW_PLAYOFF_TEAMS:
        case ROW_SERIES:
            return rules.playoffs != SEASON_PLAYOFFS_NONE;
        case ROW_FIRST_PACKS:
        case ROW_NEW_PACKS:
        case ROW_TRADES:
            return rules.hasCards;
        default:
            return TRUE;
    }
}

static BOOL move(int value, int first, int count, int direction, u8* changed) {
    value += direction;
    if (value < first || value >= first + count) {
        return FALSE;
    }
    *changed = value;
    return TRUE;
}

static BOOL changeRow(int direction) {
    u8 value;
    int count;

    switch (row) {
        case ROW_TEAMS:
            return move(rules.teamCount, FEWEST_TEAMS, SEASON_MOST_TEAMS - FEWEST_TEAMS + 1, direction,
                        &rules.teamCount);
        case ROW_GROUPS:
            return move(rules.groups, 1, countMostGroups(), direction, &rules.groups);
        case ROW_ROUNDS:
            return move(rules.rounds, 1, countMostRounds(), direction, &rules.rounds);
        case ROW_PLAYOFFS:
            for (count = rules.playoffs + direction; count >= 0 && count < SEASON_PLAYOFFS_COUNT; count += direction) {
                if (arePlayoffsPossible(count)) {
                    rules.playoffs = count;
                    return TRUE;
                }
            }
            return FALSE;
        case ROW_PLAYOFF_TEAMS:
            if (!move(fixPlayoffSize(), 0, countPlayoffSizes(rules.playoffs), direction, &value)) {
                return FALSE;
            }
            rules.playoffTeams = season_getPlayoffSizes(rules.playoffs, &count)[value];
            return TRUE;
        case ROW_SERIES:
            return move(rules.winsNeeded, 1, 4, direction, &rules.winsNeeded);
        case ROW_SOURCE:
            return move(!rules.hasCards, 0, 2, direction, &value) && ((rules.hasCards = !value), TRUE);
        case ROW_FIRST_PACKS:
            return move(rules.firstPacks, FEWEST_FIRST_PACKS, 4, direction, &rules.firstPacks);
        case ROW_TRADES:
            return move(rules.trades, SEASON_TRADES_NONE + 1, SEASON_TRADES_COUNT, direction, &rules.trades);
        default:
            return move(rules.gamePacks, 0, MOST_GAME_PACKS + 1, direction, &rules.gamePacks);
    }
}

// ---- The teams ----

static int getCaptain(int choice) {
    return choice < NUM_CAPTAINS ? captainIDOrderedOnCapSS[choice] : savedTeams_getCaptain(choice - NUM_CAPTAINS);
}

static const char* getCaptainName(int choice) {
    return choice < NUM_CAPTAINS ? characterNames[getCaptain(choice)] : savedTeams[choice - NUM_CAPTAINS].name;
}

static BOOL isFree(int choice) {
    int i;

    if (choice >= NUM_CAPTAINS && !savedTeams_isSaved(choice - NUM_CAPTAINS)) {
        return FALSE;
    }
    for (i = 0; i < rules.teamCount; i++) {
        if (i != team && captains[i] == choice) {
            return FALSE;
        }
    }
    return TRUE;
}

static void changeCaptain(int direction) {
    do {
        captains[team] = (captains[team] + CAPTAIN_CHOICES + direction) % CAPTAIN_CHOICES;
    } while (!isFree(captains[team]));
}

// So that nobody chooses their group
static void shuffleTeams(void) {
    int i;

    for (i = rules.teamCount - 1; i > 0; i--) {
        int other = randRangeInclusive(0, i);
        TeamOwner owner = owners[i];
        u8 captain = captains[i];

        owners[i] = owners[other];
        captains[i] = captains[other];
        owners[other] = owner;
        captains[other] = captain;
    }
}

// Two teams at a time get their players, as the game does it.
static void draftTeams(void) {
    int i;
    int side;

    for (i = 0; i < rules.teamCount; i += TEAMS_PER_GAME) {
        for (side = 0; side < TEAMS_PER_GAME; side++) {
            Static_Stats_Tables.captainSelectedID[side] = getCaptain(captains[i + side]);
        }
        matchTeams_draft();
        for (side = 0; side < TEAMS_PER_GAME && i + side < rules.teamCount; side++) {
            int choice = captains[i + side];
            SavedTeam* saved = &season.teams[i + side].u.fixed;

            if (choice >= NUM_CAPTAINS) {
                *saved = savedTeams[choice - NUM_CAPTAINS];
            } else {
                savedTeams_copyFromLineup(saved, side, characterNames[getCaptain(choice)]);
            }
        }
    }
}

static void writeTeamName(int number, char* name) {
    const TeamOwner* owner = &owners[number];

    if (owner->profile != 0) {
        strcpy(name, profiles_getName(owner->profile - 1));
    } else if (owner->player != TOURNAMENT_PLAYER_HUMAN && !rules.hasCards) {
        strcpy(name, getCaptainName(captains[number]));
    } else {
        menuFrame_writeNumber(menuFrame_append(name, owner->player == TOURNAMENT_PLAYER_HUMAN ? "GUEST " : "CPU "),
                              number + 1);
    }
}

void seasonSetup_createSeason(void) {
    int i;

    memset(&season, 0, sizeof(season));
    season.rules = rules;
    if (rules.playoffs == SEASON_PLAYOFFS_NONE) {
        season.rules.playoffTeams = 0;
    }
    if (!rules.hasCards) {
        draftTeams();
    }
    for (i = 0; i < rules.teamCount; i++) {
        season.teams[i].player = owners[i].player;
        season.teams[i].owner = owners[i].profile;
        writeTeamName(i, season.teams[i].name);
    }
    season_start();
}

// ---- Input ----

static int getFirstRow(void) {
    return page == PAGE_CARDS ? FORMAT_ROWS : 0;
}

static int countRows(void) {
    return page == PAGE_CARDS ? ROW_COUNT - FORMAT_ROWS : FORMAT_ROWS;
}

static void openPage(int next) {
    page = next;
    row = getFirstRow();
    team = 0;
}

void seasonSetup_open(void) {
    int i;

    if (!hasTeams) {
        hasTeams = TRUE;
        for (i = 0; i < SEASON_MOST_TEAMS; i++) {
            captains[i] = i;
        }
        teamOwners_init(owners, SEASON_MOST_TEAMS);
        rules.teamCount = teamOwners_countPeople(owners, SEASON_MOST_TEAMS);
        if (rules.teamCount < FEWEST_TEAMS) {
            rules.teamCount = 4;
        }
    }
    // A profile or a saved team may be gone since.
    for (i = 0; i < SEASON_MOST_TEAMS; i++) {
        if (owners[i].profile != 0 && !profiles_isMade(owners[i].profile - 1)) {
            owners[i].profile = 0;
        }
        if (captains[i] >= NUM_CAPTAINS && !savedTeams_isSaved(captains[i] - NUM_CAPTAINS)) {
            team = i;
            changeCaptain(1);
        }
    }
    fixRules();
    note = "";
    openPage(PAGE_FORMAT);
}

static void moveRow(int direction) {
    if (page == PAGE_PLAYERS) {
        team = (team + rules.teamCount + direction) % rules.teamCount;
        return;
    }
    do {
        row = getFirstRow() + (row - getFirstRow() + countRows() + direction) % countRows();
    } while (!isRowUsed(row));
}

static void change(int direction) {
    if (page == PAGE_PLAYERS && rules.hasCards) {
        teamOwners_change(owners, rules.teamCount, team, direction);
    } else if (page == PAGE_PLAYERS) {
        changeCaptain(direction);
    } else if (changeRow(direction)) {
        fixRules();
    } else {
        return;
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

// A profile that only fits a later team would play twice.
static void removeRepeats(void) {
    int i;
    int k;

    for (i = 0; i < rules.teamCount; i++) {
        for (k = 0; k < i; k++) {
            if (owners[i].profile != 0 && owners[k].profile == owners[i].profile) {
                teamOwners_change(owners, rules.teamCount, i, 1);
            }
            if (captains[i] == captains[k]) {
                team = i;
                changeCaptain(1);
            }
        }
    }
    team = 0;
}

SETUP_RESULT seasonSetup_update(u16 pressed, u16 repeated) {
    if (pressed != 0) {
        note = "";
    }
    if (pressed & INPUT_BUTTON_B) {
        if (page == PAGE_FORMAT) {
            return SETUP_RESULT_BACK;
        }
        openPage(page - 1);
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if ((pressed & INPUT_BUTTON_START) || ((pressed & INPUT_BUTTON_A) && page != PAGE_PLAYERS)) {
        if (page != PAGE_PLAYERS) {
            openPage(page + 1);
            if (page == PAGE_PLAYERS) {
                removeRepeats();
            }
            playModsMenuSound(MENU_SFX_CONFIRM);
        } else if (teamOwners_countPeople(owners, rules.teamCount) == 0) {
            note = "At least one person has to play.";
            playModsMenuSound(MENU_SFX_DENIED);
        } else {
            return SETUP_RESULT_BEGIN;
        }
    } else if (pressed & INPUT_BUTTON_A) {
        teamOwners_change(owners, rules.teamCount, team, 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if ((pressed & INPUT_BUTTON_X) && page == PAGE_PLAYERS) {
        shuffleTeams();
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        moveRow((repeated & INPUT_BUTTON_UP) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        change((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
    }
    return SETUP_RESULT_NONE;
}

// ---- Drawing the rules ----

#define ROW_PITCH 38.0f
#define FIRST_ROW_Y (MENU_PANEL_Y + 34.0f)

static const char* const playoffNames[SEASON_PLAYOFFS_COUNT] = { "NONE", "KNOCKOUT", "LADDER", "DOUBLE" };
static const char* const numbers[] = { "1", "2", "3", "4", "5", "6", "7" };

static void drawRow(int which, const char* name, f32 y) {
    menuFrame_drawRow(name, y, which == getFirstRow(), row == which);
}

static void drawFormat(void) {
    static const char* const series[] = { "1 GAME", "BEST OF 3", "BEST OF 5", "BEST OF 7" };
    const char* names[SEASON_PLAYOFFS_COUNT];
    char sizeTexts[MENU_MOST_CHOICES][4];
    const char* sizeNames[MENU_MOST_CHOICES];
    const u8* sizes;
    f32 y = FIRST_ROW_Y;
    int chosen = 0;
    int count = 0;
    int i;
    char text[8];

    menuFrame_drawPanel(FORMAT_ROWS * ROW_PITCH + 22.0f);
    drawRow(ROW_TEAMS, "Teams", y);
    menuFrame_writeNumber(text, rules.teamCount);
    menuFrame_drawSlider(y, (rules.teamCount - FEWEST_TEAMS) / (f32)(SEASON_MOST_TEAMS - FEWEST_TEAMS),
                         (rules.teamCount - FEWEST_TEAMS) / (f32)(SEASON_MOST_TEAMS - FEWEST_TEAMS), text, TRUE);
    y += ROW_PITCH;
    drawRow(ROW_GROUPS, "Groups", y);
    menuFrame_drawChoices(y, numbers, countMostGroups(), rules.groups - 1, FALSE);
    y += ROW_PITCH;
    drawRow(ROW_ROUNDS, "Round Robins", y);
    menuFrame_drawChoices(y, numbers, countMostRounds(), rules.rounds - 1, FALSE);
    y += ROW_PITCH;
    drawRow(ROW_PLAYOFFS, "Playoffs", y);
    for (i = 0; i < SEASON_PLAYOFFS_COUNT; i++) {
        if (arePlayoffsPossible(i)) {
            if (i == rules.playoffs) {
                chosen = count;
            }
            names[count++] = playoffNames[i];
        }
    }
    menuFrame_drawChoices(y, names, count, chosen, FALSE);
    if (rules.playoffs == SEASON_PLAYOFFS_NONE) {
        return;
    }
    y += ROW_PITCH;
    drawRow(ROW_PLAYOFF_TEAMS, "Playoff Teams", y);
    sizes = season_getPlayoffSizes(rules.playoffs, &count);
    count = countPlayoffSizes(rules.playoffs);
    for (i = 0; i < count; i++) {
        menuFrame_writeNumber(sizeTexts[i], sizes[i]);
        sizeNames[i] = sizeTexts[i];
    }
    menuFrame_drawChoices(y, sizeNames, count, fixPlayoffSize(), FALSE);
    y += ROW_PITCH;
    drawRow(ROW_SERIES, "Playoff Series", y);
    menuFrame_drawChoices(y, series, ARRAY_COUNT(series), rules.winsNeeded - 1, FALSE);
}

static void drawCards(void) {
    static const char* const sources[] = { "CARD PACKS", "PICK CAPTAINS" };
    static const char* const firstPacks[] = { "3 PACKS", "4 PACKS", "5 PACKS", "6 PACKS" };
    static const char* const newPacks[] = { "NONE", "1", "2", "3", "4", "5" };
    static const char* const trades[SEASON_TRADES_COUNT] = { "NO TRADES", "HALFWAY", "LATE", "PLAYOFFS" };
    f32 y = FIRST_ROW_Y;

    menuFrame_drawPanel((ROW_COUNT - FORMAT_ROWS) * ROW_PITCH + 22.0f);
    drawRow(ROW_SOURCE, "Teams From", y);
    menuFrame_drawChoices(y, sources, ARRAY_COUNT(sources), !rules.hasCards, FALSE);
    if (!rules.hasCards) {
        return;
    }
    y += ROW_PITCH;
    drawRow(ROW_FIRST_PACKS, "First Packs", y);
    menuFrame_drawChoices(y, firstPacks, ARRAY_COUNT(firstPacks), rules.firstPacks - FEWEST_FIRST_PACKS, FALSE);
    y += ROW_PITCH;
    drawRow(ROW_NEW_PACKS, "Packs a Game", y);
    menuFrame_drawChoices(y, newPacks, ARRAY_COUNT(newPacks), rules.gamePacks, TRUE);
    y += ROW_PITCH;
    drawRow(ROW_TRADES, "Trade Deadline", y);
    menuFrame_drawChoices(y, trades, ARRAY_COUNT(trades), season_getTrades(&rules), FALSE);
}

// ---- The help ----

// Like "4 packs", with an s unless it is one
static char* writeCount(char* end, int count, const char* what) {
    end = menuFrame_append(menuFrame_append(menuFrame_writeNumber(end, count), " "), what);
    return count == 1 ? end : menuFrame_append(end, "s");
}

static int getGamesOfTeam(int group) {
    return rules.rounds * (season_getGroupSize(&rules, group) - 1);
}

static int countGames(void) {
    int games = 0;
    int i;

    for (i = 0; i < rules.groups; i++) {
        games += season_getGroupSize(&rules, i) * getGamesOfTeam(i) / 2;
    }
    return games;
}

char* seasonSetup_writePlayoffs(const SeasonRules* of, char* end) {
    static const char* const names[SEASON_PLAYOFFS_COUNT] = { "No playoffs", "Knockout", "Ladder", "Double elimination" };

    end = menuFrame_append(end, names[of->playoffs]);
    if (of->playoffs != SEASON_PLAYOFFS_NONE) {
        end = writeCount(menuFrame_append(end, " of "), of->playoffTeams, "team");
    }
    return end;
}

static void writeGroupsHelp(char* end) {
    int most = season_getGroupSize(&rules, 0);
    int fewest = season_getGroupSize(&rules, rules.groups - 1);

    if (rules.groups == 1) {
        menuFrame_append(end, "All teams are in one table and play each other.");
        return;
    }
    end = menuFrame_append(menuFrame_writeNumber(menuFrame_append(end, "Groups of "), fewest), "");
    if (most != fewest) {
        end = menuFrame_writeNumber(menuFrame_append(end, " and "), most);
    }
    menuFrame_append(end, " teams, who only play each other.\nThe best of each group reach the playoffs first.");
}

static void drawRuleHelp(void) {
    static const char* const titles[ROW_COUNT] = {
        "Teams", "Groups", "Round Robins", "Playoffs", "Playoff Teams", "Playoff Series", "Teams From", "First Packs",
        "Packs a Game", "Trade Deadline",
    };
    static const char* const playoffHelp[SEASON_PLAYOFFS_COUNT] = {
        "The team with the best record wins the season.",
        "Losing one round knocks a team out.\nThe best team plays the last one that got in.",
        "The two lowest teams play first. Each winner plays\nthe next better team, up to the best one.",
        "A team is only out after losing two rounds.\nThe losers have a bracket of their own.",
    };
    char text[128];
    char* end = text;

    text[0] = '\0';
    switch (row) {
        case ROW_TEAMS:
            strcpy(text, "Everybody has a team. You can pick who plays\non the last page, also CPU teams.");
            break;
        case ROW_GROUPS:
            writeGroupsHelp(text);
            break;
        case ROW_ROUNDS:
            end = writeCount(menuFrame_append(end, rules.groups == 1 ? "Everyone plays everyone " : "Everyone in a group meets "),
                             rules.rounds, "time");
            end = writeCount(menuFrame_append(end, ".\nThat is "), getGamesOfTeam(0), "game");
            end = menuFrame_append(end, season_getGroupSize(&rules, 0) != season_getGroupSize(&rules, rules.groups - 1)
                                            ? " at most for each team, "
                                            : " for each team, ");
            menuFrame_append(menuFrame_writeNumber(end, countGames()), " in all.");
            break;
        case ROW_PLAYOFFS:
            strcpy(text, playoffHelp[rules.playoffs]);
            break;
        case ROW_PLAYOFF_TEAMS:
            menuFrame_append(writeCount(menuFrame_append(end, "The best "), rules.playoffTeams, "team"),
                             " of the season reach the playoffs.");
            break;
        case ROW_SERIES:
            menuFrame_append(writeCount(menuFrame_append(end, "It takes "), rules.winsNeeded, "win"),
                             " to win a round of the playoffs.");
            break;
        case ROW_SOURCE:
            strcpy(text, rules.hasCards ? "Everyone opens packs and builds a team for each game.\nAt the end, everybody can keep one card in Ultimate Team."
                                        : "Everyone has a captain with random teammates, or a saved\nteam, and keeps it for the whole season.");
            break;
        case ROW_FIRST_PACKS:
            menuFrame_append(writeCount(end, rules.firstPacks * SEASON_PACK_CARDS, "card"),
                             " for everyone before their first game.");
            break;
        case ROW_NEW_PACKS:
            if (rules.gamePacks == 0) {
                strcpy(text, "Everyone plays with the cards of their first packs.");
            } else {
                menuFrame_append(writeCount(menuFrame_append(end, "Both teams open "), rules.gamePacks, "new pack"),
                                 " after each game,\nwin or lose. The playoffs have no new packs.");
            }
            break;
        case ROW_TRADES:
            switch (season_getTrades(&rules)) {
                case SEASON_TRADES_NONE:
                    strcpy(text, "Nobody can trade cards in this season.");
                    break;
                case SEASON_TRADES_PLAYOFFS:
                    strcpy(text, "Two people can trade cards until the playoffs start.");
                    break;
                default:
                    end = menuFrame_writeNumber(menuFrame_append(end, "Two people can trade cards until the deadline.\nIt is after day "), season_getTradeDays(&rules));
                    menuFrame_append(menuFrame_writeNumber(menuFrame_append(end, " of "), season_getDays(&rules)), ".");
                    break;
            }
            break;
    }
    menuFrame_drawHelp(titles[row], text, note);
}

// ---- Drawing the players ----

#define WINDOW_Y 44.0f
#define WINDOW_HEIGHT 300.0f
#define ROWS_Y (WINDOW_Y + MENU_WINDOW_TOP)
#define ROWS_HEIGHT (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM)
#define TITLE_Y (WINDOW_Y + 15.0f)
#define MOST_PITCH 32.0f
#define LEFT_X 14.0f
#define LEFT_WIDTH 336.0f
#define RIGHT_X 358.0f
#define RIGHT_WIDTH 268.0f
#define RIGHT_CENTER (RIGHT_X + 0.5f * RIGHT_WIDTH)

static void drawPlayers(void) {
    f32 pitch = ROWS_HEIGHT / rules.teamCount;
    f32 size;
    int i;

    if (pitch > MOST_PITCH) {
        pitch = MOST_PITCH;
    }
    size = pitch < 26.0f ? 10.0f : 11.0f;
    menuDraw_window(LEFT_X, WINDOW_Y, LEFT_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(rules.groups > 1 ? "Group and Player" : "Players", LEFT_X + 22.0f, TITLE_Y, 11.0f, &titleText,
                  MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < rules.teamCount; i++) {
        f32 y = ROWS_Y + (i + 0.5f) * pitch;
        int group = season_getGroup(&rules, i);
        char text[4];

        // Teams of the same group have the same shade.
        if ((rules.groups > 1 ? group : i) % 2 == 0) {
            screenDraw_rect(LEFT_X + MENU_WINDOW_SIDE, y - 0.5f * pitch, LEFT_WIDTH - 2.0f * MENU_WINDOW_SIDE, pitch,
                            MENU_WINDOW_STRIPE);
        }
        if (i == team) {
            menuDraw_orangePill(LEFT_X + MENU_WINDOW_SIDE + 3.0f, y, LEFT_WIDTH - 2.0f * MENU_WINDOW_SIDE - 6.0f,
                                pitch - 1.0f);
        }
        if (rules.groups > 1) {
            text[0] = 'A' + group;
            text[1] = '\0';
        } else {
            menuFrame_writeNumber(text, i + 1);
        }
        menuDraw_text(text, LEFT_X + 30.0f, y, size, &titleText, MENU_TEXT_CENTER, 0.0f);
        menuDraw_text(teamOwners_getName(owners, i), LEFT_X + 52.0f, y, size,
                      owners[i].player == TOURNAMENT_PLAYER_HUMAN || i == team ? &menuValueText : &quietText,
                      MENU_TEXT_LEFT, rules.hasCards ? 260.0f : 124.0f);
        if (!rules.hasCards) {
            screenDraw_icon(GLYPHS, PICTURE_FACES + getCaptain(captains[i]), LEFT_X + 196.0f, y, pitch - 4.0f, 0, COLOR_WHITE);
            menuDraw_text(getCaptainName(captains[i]), LEFT_X + 214.0f, y, size, &menuValueText, MENU_TEXT_LEFT, 102.0f);
        }
    }
}

static f32 drawFact(const char* title, const char* text, f32 y) {
    menuDraw_text(title, RIGHT_CENTER, y, 9.0f, &quietText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(text, RIGHT_CENTER, y + 18.0f, 11.5f, &menuValueText, MENU_TEXT_CENTER, RIGHT_WIDTH - 36.0f);
    return y + 46.0f;
}

// The rules once more, before it begins
static void drawSummary(void) {
    f32 y = WINDOW_Y + 52.0f;
    char text[64];
    char* end;

    menuDraw_window(RIGHT_X, WINDOW_Y, RIGHT_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("This Season", RIGHT_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    end = writeCount(text, rules.teamCount, "team");
    if (rules.groups > 1) {
        writeCount(menuFrame_append(end, " in "), rules.groups, "group");
    }
    y = drawFact("PLAYERS", text, y);
    writeCount(text, countGames(), "game");
    y = drawFact("REGULAR SEASON", text, y);
    end = seasonSetup_writePlayoffs(&rules, text);
    y = drawFact("PLAYOFFS", text, y);
    if (rules.playoffs != SEASON_PLAYOFFS_NONE) {
        if (rules.winsNeeded == 1) {
            strcpy(text, "1 game");
        } else {
            menuFrame_writeNumber(menuFrame_append(text, "Best of "), 2 * rules.winsNeeded - 1);
        }
        y = drawFact("PLAYOFF SERIES", text, y);
    }
    if (rules.hasCards) {
        end = writeCount(text, rules.firstPacks, "pack");
        if (rules.gamePacks != 0) {
            menuFrame_append(menuFrame_writeNumber(menuFrame_append(end, ", then "), rules.gamePacks), " a game");
        }
        drawFact("CARDS", text, y);
    }
}

void seasonSetup_draw(void) {
    static const FooterItem footer[] = {
        { FOOTER_UP_DOWN, "Move" }, { FOOTER_ARROWS, "Change" }, { FOOTER_A, "Next" }, { FOOTER_B, "Back" },
    };
    static const FooterItem cardsFooter[] = {
        { FOOTER_ARROWS, "Player" }, { FOOTER_X, "Shuffle" }, { FOOTER_START, "Begin" }, { FOOTER_B, "Back" },
    };
    static const FooterItem captainsFooter[] = {
        { FOOTER_ARROWS, "Team" }, { FOOTER_A, "Player" }, { FOOTER_X, "Shuffle" }, { FOOTER_START, "Begin" }, { FOOTER_B, "Back" },
    };

    switch (page) {
        case PAGE_FORMAT:
            menuFrame_drawHeader("New Season", ICON_TEAMS);
            drawFormat();
            drawRuleHelp();
            menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
            break;
        case PAGE_CARDS:
            menuFrame_drawHeader("Teams and Cards", ICON_TEAMS);
            drawCards();
            drawRuleHelp();
            menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
            break;
        case PAGE_PLAYERS:
            menuFrame_drawHeader("Who Plays", ICON_TEAMS);
            drawPlayers();
            drawSummary();
            menuFrame_drawHelpLines(season_getPhase() == SEASON_PHASE_NONE || season_getPhase() == SEASON_PHASE_OVER
                                        ? "Each team is a profile, a guest or the CPU."
                                        : "This replaces the season that you are playing.",
                                    note);
            if (rules.hasCards) {
                menuFrame_drawFooter(cardsFooter, ARRAY_COUNT(cardsFooter));
            } else {
                menuFrame_drawFooter(captainsFooter, ARRAY_COUNT(captainsFooter));
            }
            break;
    }
}

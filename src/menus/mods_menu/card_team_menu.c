#include "menus/mods_menu/card_team_menu.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/smart_batting_order.h"
#include "main/mods/smart_random_teams.h"
#include "main/mods/stat_bars.h"
#include "menus/mods_menu/card_club.h"
#include "main/system/input_types.h"
#include "main/team_management/character_tables.h"
#include "main/ui/spani_default.h"
#include "main/mods/card_draw.h"
#include "main/mods/card_look.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "main/mods/card_pictures.h"
#include "menus/mods_menu/mods_menu.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
};

#define WINDOW_Y 34.0f
#define WINDOW_HEIGHT 350.0f
#define TITLE_Y (WINDOW_Y + 15.0f)
#define FIELD_X 13.0f
#define FIELD_WIDTH 440.0f
#define FIELD_MIDDLE (FIELD_X + 0.5f * FIELD_WIDTH)
#define FIELD_CARD 75.0f
#define BENCH_X 460.0f
#define BENCH_WIDTH 167.0f
#define BENCH_CARD 91.0f
#define ORDER_X 13.0f
#define ORDER_WIDTH 614.0f
#define ORDER_PITCH ((ORDER_WIDTH - 2.0f * MENU_WINDOW_SIDE) / PLAYERS_PER_TEAM)
#define ORDER_Y 128.0f
#define ORDER_CARD 88.0f
#define BIG_CARD_Y 272.0f
#define BIG_CARD 176.0f
#define CARD_SHAPE 0.715f // the width of a card for its height
#define MATCHUP_HEIGHT 284.0f
#define HELP_Y 397.0f

#define BENCH_COLUMNS 2
#define BENCH_CARDS (TEAM_CARDS - PLAYERS_PER_TEAM) // that show at a time
#define OUT_OF_SIGHT TEAM_CARDS // a held card that the bench has scrolled away from

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle positionText = { 0xFFE7A6FF, 0xD98A22FF, FALSE, FALSE };
static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };

typedef enum _TEAM_PAGE {
    TEAM_PAGE_FIELD, // the nine at their positions and the others on the bench
    TEAM_PAGE_ORDER, // the nine as they bat
} TEAM_PAGE;

// Where the cards of CardTeam.spots lie
static const Vec2f spotPlaces[TEAM_CARDS] = {
    { FIELD_MIDDLE, 238.0f },          // pitcher
    { FIELD_MIDDLE, 322.0f },          // catcher
    { FIELD_MIDDLE + 160.0f, 246.0f }, // 1st base
    { FIELD_MIDDLE + 80.0f, 188.0f },  // 2nd base
    { FIELD_MIDDLE - 160.0f, 246.0f }, // 3rd base
    { FIELD_MIDDLE - 80.0f, 188.0f },  // shortstop
    { FIELD_MIDDLE - 146.0f, 112.0f }, // left field
    { FIELD_MIDDLE, 106.0f },          // center field
    { FIELD_MIDDLE + 146.0f, 112.0f }, // right field
    { BENCH_X + 47.0f, 112.0f },
    { BENCH_X + 120.0f, 112.0f },
    { BENCH_X + 47.0f, 212.0f },
    { BENCH_X + 120.0f, 212.0f },
    { BENCH_X + 47.0f, 312.0f },
    { BENCH_X + 120.0f, 312.0f },
};

static CardTeam* team;
static int teamNumber;
static TEAM_PAGE page;
static int cursor; // on the spots, or on the batting order
static int held; // the spot or the batter that the player picked up, or NO_CARD
static BOOL isLooking; // at one card
static BOOL hasMore; // the team keeps more cards than these, and all of them are on the bench

// ---- The best positions ----

#define POSITION_SETS (1 << PLAYERS_PER_TEAM) // every set of taken positions, one bit each
#define RATING_SCALE 16.0f

// The best way to fill each set with the first cards, and where the last of those plays
typedef struct TeamSearch {
    s16 best[TEAM_CARDS + 1][POSITION_SETS]; // -1: not possible
    s8 positions[TEAM_CARDS + 1][POSITION_SETS];
} TeamSearch;

static int ratePosition(const u8* ratings, int position) {
    return (int)RATING_SCALE * (position == FIELDING_POSITION_PITCHER ? PITCHER_WEIGHT * ratings[position] : ratings[position]);
}

// The strongest batting order
static void chooseOrder(CardTeam* cards) {
    static CharacterStats players[PLAYERS_PER_TEAM];
    u8 order[PLAYERS_PER_TEAM];
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        const Card* card = &cards->cards[cards->spots[i]];
        int character = cardBox_getCharacter(card->number);

        players[i] = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW];
        cardDraw_getStats(card, &players[i].stats);
    }
    mods_chooseBattingOrder(players, order);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        cards->order[i] = cards->spots[order[i]];
    }
}

int cardTeamMenu_getPosition(const CardTeam* cards, int card) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (cards->spots[i] == card) {
            return i;
        }
    }
    return NO_CARD;
}

void cardTeamMenu_pickBest(CardTeam* cards) {
    static TeamSearch search;
    int left = POSITION_SETS - 1;
    int bench = PLAYERS_PER_TEAM;
    int set;
    int i;
    int position;

    memset(search.best[0], -1, sizeof(search.best[0]));
    search.best[0][0] = 0;
    for (i = 0; i < TEAM_CARDS; i++) {
        const Card* card = &cards->cards[i];
        StatTable stats;
        u8 ratings[PLAYERS_PER_TEAM];
        int batting;

        memcpy(search.best[i + 1], search.best[i], sizeof(search.best[0]));
        memset(search.positions[i + 1], NO_CARD, sizeof(search.positions[0]));
        cardDraw_getStats(card, &stats);
        cardDraw_ratePositions(card, ratings);
        batting = RATING_SCALE * BATTING_WEIGHT * statBars_rateBatting(&stats);
        for (position = 0; position < PLAYERS_PER_TEAM; position++) {
            int value = batting + ratePosition(ratings, position);

            for (set = 0; set < POSITION_SETS; set++) {
                int filled = set | 1 << position;

                if (filled != set && search.best[i][set] >= 0 && search.best[i][set] + value > search.best[i + 1][filled]) {
                    search.best[i + 1][filled] = search.best[i][set] + value;
                    search.positions[i + 1][filled] = position;
                }
            }
        }
    }
    for (i = TEAM_CARDS; i > 0; i--) {
        position = search.positions[i][left];
        if (position != NO_CARD) {
            cards->spots[position] = i - 1;
            left &= ~(1 << position);
        }
    }
    for (i = 0; i < TEAM_CARDS; i++) {
        if (cardTeamMenu_getPosition(cards, i) == NO_CARD) {
            cards->spots[bench++] = i;
        }
    }
    chooseOrder(cards);
    cards->isOrdered = FALSE;
}

// How much a card helps a team that has a place for it. Pitching has no more weight than the other positions here, as a
// team needs just one pitcher.
static int rateForTeam(const Card* card) {
    StatTable stats;
    u8 ratings[PLAYERS_PER_TEAM];
    int best = 0;
    int i;

    cardDraw_ratePositions(card, ratings);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ratings[i] > best) {
            best = ratings[i];
        }
    }
    cardDraw_getStats(card, &stats);
    return (int)(RATING_SCALE * (best + BATTING_WEIGHT * statBars_rateBatting(&stats)));
}

static int ratePitcher(const Card* card) {
    u8 ratings[PLAYERS_PER_TEAM];

    cardDraw_ratePositions(card, ratings);
    return ratings[FIELDING_POSITION_PITCHER];
}

// Puts a card in its place among the best ones so far, unless there are enough better ones.
static void addIfGood(CardTeam* cards, int* ratings, const Card* card, int rating) {
    int at;

    if (cards->count < TEAM_CARDS) {
        cards->count++;
    } else if (rating <= ratings[TEAM_CARDS - 1]) {
        return;
    }
    for (at = cards->count - 1; at > 0 && ratings[at - 1] < rating; at--) {
        ratings[at] = ratings[at - 1];
        cards->cards[at] = cards->cards[at - 1];
    }
    ratings[at] = rating;
    cards->cards[at] = *card;
}

void cardTeamMenu_pickBestOfClub(CardTeam* cards) {
    int ratings[TEAM_CARDS];
    Card pitcher;
    int bestPitching = 0;
    int teamPitching = 0;
    int kind;
    int i;

    cards->count = 0;
    for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
        for (i = 0; i < CARD_COUNT; i++) {
            int copies = cardClub_getCopies(cards - cardTeams, i, (CARD_KIND)kind);
            Card card;
            int rating;

            if (copies == 0) {
                continue;
            }
            card.number = i;
            card.kind = kind;
            rating = rateForTeam(&card);
            for (; copies > 0; copies--) {
                addIfGood(cards, ratings, &card, rating);
            }
            if (ratePitcher(&card) > bestPitching) {
                bestPitching = ratePitcher(&card);
                pitcher = card;
            }
        }
    }
    // The best pitcher is always on the team.
    for (i = 0; i < cards->count; i++) {
        if (ratePitcher(&cards->cards[i]) > teamPitching) {
            teamPitching = ratePitcher(&cards->cards[i]);
        }
    }
    if (bestPitching > teamPitching) {
        cards->cards[cards->count - 1] = pitcher;
    }
    cardTeamMenu_pickBest(cards);
}

// ---- Chemistry ----

#define GOOD_CHEMISTRY 90

static BOOL areFriends(int first, int second) {
    const u8* chemistry = Static_Stats_Tables.characterStats[first / CHAR_STATS_PER_ROW][first % CHAR_STATS_PER_ROW].chemistryByCharacter;

    return chemistry[second] >= GOOD_CHEMISTRY;
}

int cardTeamMenu_countFriends(int number, int character) {
    const CardTeam* cards = &cardTeams[number];
    int count = 0;
    int i;

    for (i = 0; i < cards->count; i++) {
        count += areFriends(character, cardBox_getCharacter(cards->cards[i].number));
    }
    return count;
}

static BOOL areCardsFriends(int first, int second) {
    return first != second && areFriends(cardBox_getCharacter(team->cards[first].number),
                                         cardBox_getCharacter(team->cards[second].number));
}

// How many pairs of the nine have good chemistry
static int countPairs(void) {
    int count = 0;
    int i;
    int j;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        for (j = 0; j < i; j++) {
            count += areCardsFriends(team->spots[i], team->spots[j]);
        }
    }
    return count;
}

// ---- Changing the team ----

static void swapCards(s8* cards, int first, int second) {
    s8 card = cards[first];

    cards[first] = cards[second];
    cards[second] = card;
}

// Whoever comes in from the bench bats where the other one did, if the player has changed the batting order.
static void swapSpots(int first, int second) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (first < PLAYERS_PER_TEAM && second >= PLAYERS_PER_TEAM && team->order[i] == team->spots[first]) {
            team->order[i] = team->spots[second];
        } else if (second < PLAYERS_PER_TEAM && first >= PLAYERS_PER_TEAM && team->order[i] == team->spots[second]) {
            team->order[i] = team->spots[first];
        }
    }
    swapCards(team->spots, first, second);
    if (!team->isOrdered) {
        chooseOrder(team);
    }
}

void cardTeamMenu_loadPictures(const CardTeam* cards) {
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        cardPictures_loadCard(cards->places[i], cards->cards[i].number);
    }
}

static int rateForSpot(const Card* card, int spot) {
    StatTable stats;
    u8 ratings[PLAYERS_PER_TEAM];

    if (spot >= PLAYERS_PER_TEAM) {
        return rateForTeam(card);
    }
    cardDraw_getStats(card, &stats);
    cardDraw_ratePositions(card, ratings);
    return (int)(RATING_SCALE * BATTING_WEIGHT * statBars_rateBatting(&stats)) + ratePosition(ratings, spot);
}

int cardTeamMenu_findPlace(const CardTeam* cards, const Card* card) {
    int most = 0;
    int found = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        int gain = rateForSpot(card, i) - rateForSpot(&cards->cards[cards->spots[i]], i);

        if (i == 0 || gain > most) {
            most = gain;
            found = i;
        }
    }
    return found;
}

// ---- The bench of a team that keeps its cards ----

// Everybody who isn't on the field. Six of them show, and those are the cards of CardTeam.spots.
typedef struct BenchCard {
    Card card;
    s16 rating;
} BenchCard;

static BenchCard bench[ALL_CARDS];
static int benchCount;
static int benchRow;     // the first one that shows
static int benchSpot;    // the position that it is sorted for, or NO_CARD
static int heldOnBench;  // the number of the held card there, or NO_CARD

static BOOL isSame(const Card* a, const Card* b) {
    return a->number == b->number && a->kind == b->kind;
}

static int countOnField(const Card* card) {
    int count = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        count += isSame(&team->cards[team->spots[i]], card);
    }
    return count;
}

// The number of a spot's card on the bench. After an odd last one there is a place without a card.
static int getBenchCard(int spot) {
    return benchRow * BENCH_COLUMNS + spot - PLAYERS_PER_TEAM;
}

static BOOL isEmpty(int spot) {
    return hasMore && spot >= PLAYERS_PER_TEAM && getBenchCard(spot) >= benchCount;
}

// Gives the spots of the bench the cards that show now. Those that stay in sight keep their pictures.
static void showBench(void) {
    s8 old[BENCH_CARDS];
    int i;
    int k;

    memcpy(old, &team->spots[PLAYERS_PER_TEAM], sizeof(old));
    memset(&team->spots[PLAYERS_PER_TEAM], NO_CARD, sizeof(old));
    for (i = 0; i < BENCH_CARDS; i++) {
        int number = getBenchCard(PLAYERS_PER_TEAM + i);

        for (k = 0; k < BENCH_CARDS && number < benchCount; k++) {
            if (old[k] != NO_CARD && isSame(&team->cards[old[k]], &bench[number].card)) {
                team->spots[PLAYERS_PER_TEAM + i] = old[k];
                old[k] = NO_CARD;
                break;
            }
        }
    }
    for (i = 0, k = 0; i < BENCH_CARDS; i++) {
        int number = getBenchCard(PLAYERS_PER_TEAM + i);
        int card;

        if (team->spots[PLAYERS_PER_TEAM + i] != NO_CARD) {
            continue;
        }
        while (old[k] == NO_CARD) {
            k++;
        }
        card = old[k++];
        team->spots[PLAYERS_PER_TEAM + i] = card;
        // The place without a card still needs one that the team can spare.
        team->cards[card] = bench[number < benchCount ? number : benchRow * BENCH_COLUMNS - 1].card;
        cardPictures_loadCard(team->places[card], team->cards[card].number);
    }
    if (heldOnBench != NO_CARD) {
        int spot = PLAYERS_PER_TEAM + heldOnBench - benchRow * BENCH_COLUMNS;

        held = spot >= PLAYERS_PER_TEAM && spot < TEAM_CARDS ? spot : OUT_OF_SIGHT;
    }
}

// Puts a card in its place among those from `first` on, the best ones first.
static void addToBench(int first, const Card* card, int rating) {
    int i;

    if (benchCount == ARRAY_COUNT(bench)) {
        return;
    }
    for (i = benchCount++; i > first && bench[i - 1].rating < rating; i--) {
        bench[i] = bench[i - 1];
    }
    bench[i].card = *card;
    bench[i].rating = rating;
}

// Sorts the bench for a position, or for any if `spot` is NO_CARD. The second and later copies of a card come last.
static void fillBench(int spot) {
    int first = 0;
    int pass;
    int i;
    int kind;

    benchCount = benchRow = 0;
    benchSpot = spot;
    heldOnBench = NO_CARD;
    for (pass = 0; pass < 2; pass++) {
        for (i = 0; i < CARD_COUNT; i++) {
            for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
                int copies = cardClub_getCopies(teamNumber, i, (CARD_KIND)kind);
                Card card;
                int rating;

                if (copies == 0) {
                    continue;
                }
                card.number = i;
                card.kind = kind;
                copies -= countOnField(&card);
                if (copies <= pass) {
                    continue;
                }
                rating = spot == NO_CARD ? rateForTeam(&card) : rateForSpot(&card, spot);
                if (pass == 0) {
                    addToBench(first, &card, rating);
                } else {
                    for (; copies > 1; copies--) {
                        addToBench(first, &card, rating);
                    }
                }
            }
        }
        first = benchCount;
    }
    showBench();
}

static void scrollBench(int row) {
    benchRow = row;
    showBench();
}

// Moves the cursor a row up or down, and the bench along with it. FALSE: that is the end.
static BOOL moveOnBench(int rows) {
    int number = getBenchCard(cursor) + rows * BENCH_COLUMNS;
    int row;

    if (number >= benchCount && getBenchCard(cursor) / BENCH_COLUMNS != (benchCount - 1) / BENCH_COLUMNS) {
        number = benchCount - 1; // the last row isn't full
    }
    if (number < 0 || number >= benchCount) {
        return FALSE;
    }
    row = menuFrame_scroll(benchRow, number / BENCH_COLUMNS, BENCH_CARDS / BENCH_COLUMNS);
    if (row != benchRow) {
        scrollBench(row);
    }
    cursor = PLAYERS_PER_TEAM + number - benchRow * BENCH_COLUMNS;
    return TRUE;
}

static void pickBestNine(void) {
    if (hasMore) {
        cardTeamMenu_pickBestOfClub(team);
        cardTeamMenu_loadPictures(team);
        fillBench(NO_CARD);
        if (isEmpty(cursor)) {
            cursor = 0;
        }
    } else {
        cardTeamMenu_pickBest(team);
    }
}

// The held card and the one at the cursor trade places.
static void swapHeld(void) {
    int spot;

    if (held == OUT_OF_SIGHT) {
        scrollBench(menuFrame_scroll(benchRow, heldOnBench / BENCH_COLUMNS, BENCH_CARDS / BENCH_COLUMNS));
    }
    swapSpots(held, cursor);
    spot = held >= PLAYERS_PER_TEAM ? held : cursor;
    if (hasMore && spot >= PLAYERS_PER_TEAM) {
        bench[getBenchCard(spot)].card = team->cards[team->spots[spot]];
    }
}

// ---- Input ----

static void openPage(TEAM_PAGE next) {
    page = next;
    cursor = 0;
    held = heldOnBench = NO_CARD;
}

void cardTeamMenu_open(int number, BOOL hasClub) {
    teamNumber = number;
    hasMore = hasClub;
    team = &cardTeams[number];
    isLooking = FALSE;
    openPage(TEAM_PAGE_FIELD);
    if (team->spots[0] == NO_CARD) {
        cardTeamMenu_pickBest(team);
    }
    if (hasMore) {
        fillBench(NO_CARD);
    }
}

BOOL cardTeamMenu_takesBack(void) {
    return isLooking || held != NO_CARD || page == TEAM_PAGE_ORDER;
}

static int getShownCard(void) {
    return page == TEAM_PAGE_FIELD ? team->spots[cursor] : team->order[cursor];
}

// Where each direction goes from a spot, the same way as the bases and the outfield lie
typedef struct SpotMoves {
    u8 up;
    u8 down;
    u8 left;
    u8 right;
} SpotMoves;

#define BENCH(card) (PLAYERS_PER_TEAM + (card))

static const SpotMoves spotMoves[TEAM_CARDS] = {
    { FIELDING_POSITION_CENTER_FIELD, FIELDING_POSITION_CATCHER, FIELDING_POSITION_SHORTSTOP, FIELDING_POSITION_SECOND_BASE }, // pitcher
    { FIELDING_POSITION_PITCHER, FIELDING_POSITION_CATCHER, FIELDING_POSITION_THIRD_BASE, FIELDING_POSITION_FIRST_BASE }, // catcher
    { FIELDING_POSITION_RIGHT_FIELD, FIELDING_POSITION_CATCHER, FIELDING_POSITION_SECOND_BASE, BENCH(2) }, // 1st base
    { FIELDING_POSITION_RIGHT_FIELD, FIELDING_POSITION_PITCHER, FIELDING_POSITION_SHORTSTOP, FIELDING_POSITION_FIRST_BASE }, // 2nd base
    { FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_CATCHER, FIELDING_POSITION_THIRD_BASE, FIELDING_POSITION_SHORTSTOP }, // 3rd base
    { FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_PITCHER, FIELDING_POSITION_THIRD_BASE, FIELDING_POSITION_SECOND_BASE }, // shortstop
    { FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_THIRD_BASE, FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_CENTER_FIELD }, // left field
    { FIELDING_POSITION_CENTER_FIELD, FIELDING_POSITION_PITCHER, FIELDING_POSITION_LEFT_FIELD, FIELDING_POSITION_RIGHT_FIELD }, // center field
    { FIELDING_POSITION_RIGHT_FIELD, FIELDING_POSITION_FIRST_BASE, FIELDING_POSITION_CENTER_FIELD, BENCH(0) }, // right field
    { BENCH(0), BENCH(2), FIELDING_POSITION_RIGHT_FIELD, BENCH(1) },
    { BENCH(1), BENCH(3), BENCH(0), BENCH(1) },
    { BENCH(0), BENCH(4), FIELDING_POSITION_FIRST_BASE, BENCH(3) },
    { BENCH(1), BENCH(5), BENCH(2), BENCH(3) },
    { BENCH(2), BENCH(4), FIELDING_POSITION_FIRST_BASE, BENCH(5) },
    { BENCH(3), BENCH(5), BENCH(4), BENCH(5) },
};

static int findSpot(u16 direction) {
    const SpotMoves* moves = &spotMoves[cursor];

    if (direction & INPUT_BUTTON_UP) {
        return moves->up;
    }
    if (direction & INPUT_BUTTON_DOWN) {
        return moves->down;
    }
    return (direction & INPUT_BUTTON_LEFT) ? moves->left : moves->right;
}

static void moveCursor(u16 repeated) {
    if (page == TEAM_PAGE_FIELD && hasMore && cursor >= PLAYERS_PER_TEAM && (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN))) {
        if (!moveOnBench((repeated & INPUT_BUTTON_UP) ? -1 : 1)) {
            return;
        }
    } else if (page == TEAM_PAGE_FIELD) {
        int next = findSpot(repeated);

        if (isEmpty(next)) {
            return;
        }
        cursor = next;
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        int next = cursor + ((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);

        if (held != NO_CARD && next >= 0 && next < PLAYERS_PER_TEAM) {
            swapCards(team->order, cursor, next); // the batter moves along
            team->isOrdered = TRUE;
            cursor = held = next;
        } else if (held == NO_CARD) {
            cursor = (next + PLAYERS_PER_TEAM) % PLAYERS_PER_TEAM;
        }
    } else {
        return;
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

static void pickUp(void) {
    BOOL isOnBench = page == TEAM_PAGE_FIELD && hasMore && cursor >= PLAYERS_PER_TEAM;

    if (held == NO_CARD || (isOnBench && heldOnBench != NO_CARD && held != cursor)) {
        held = cursor;
        if (isOnBench) {
            heldOnBench = getBenchCard(cursor);
        } else if (page == TEAM_PAGE_FIELD && hasMore) {
            fillBench(cursor);
        }
    } else {
        if (page == TEAM_PAGE_FIELD && held != cursor) {
            swapHeld();
        }
        held = heldOnBench = NO_CARD;
    }
    playModsMenuSound(MENU_SFX_CONFIRM);
}

BOOL cardTeamMenu_update(u16 pressed, u16 repeated) {
    if (isLooking) {
        if (cardLook_update(pressed, repeated)) {
            isLooking = FALSE;
        }
    } else if (pressed & INPUT_BUTTON_B) {
        if (held != NO_CARD) {
            held = heldOnBench = NO_CARD;
        } else {
            openPage(TEAM_PAGE_FIELD);
        }
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (pressed & INPUT_BUTTON_START) {
        if (page == TEAM_PAGE_ORDER) {
            return TRUE;
        }
        openPage(TEAM_PAGE_ORDER);
        if (hasMore) {
            fillBench(NO_CARD); // the best ones stay with the team
        }
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (pressed & INPUT_BUTTON_X) {
        if (page == TEAM_PAGE_FIELD) {
            pickBestNine();
        } else {
            chooseOrder(team);
            team->isOrdered = FALSE;
        }
        held = heldOnBench = NO_CARD;
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if (pressed & INPUT_BUTTON_Y) {
        isLooking = TRUE;
        cardLook_open();
    } else if (pressed & INPUT_BUTTON_A) {
        pickUp();
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN | INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        moveCursor(repeated);
    }
    return FALSE;
}

// ---- Drawing ----

void cardTeamMenu_drawFriendMark(f32 x, f32 y) {
    menuDraw_pill(x - 22.0f, y, 44.0f, 14.0f, 0x2FA85AFF);
    menuDraw_text("CHEM", x, y, 8.5f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
}

// A card with the light of the cursor, or lifted up while the player holds it
static void drawCard(int card, f32 x, f32 y, f32 height, BOOL isSelected, BOOL isHeld, int frame) {
    CardPose pose;

    if (isHeld) {
        screenDraw_rect(x - 0.5f * CARD_SHAPE * height, y - 0.5f * height, CARD_SHAPE * height, height, 0x02040C78);
        x += 5.0f;
        y -= 9.0f;
        height *= 1.1f;
    }
    if (isSelected || isHeld) {
        screenDraw_rect(x - 0.5f * CARD_SHAPE * height - 3.0f, y - 0.5f * height - 3.0f, CARD_SHAPE * height + 6.0f, height + 6.0f,
                        isHeld ? 0xFFF0B0FF : 0xFF9A20FF);
    }
    cardDraw_setPose(&pose, x, y, height);
    cardDraw_card(&team->cards[card], team->places[card], &pose, frame, 0);
}

static void drawQuad(f32 x, f32 top, f32 bottom, f32 halfWidth, f32 middle, u32 rgba) {
    Vec2f points[4];

    points[0].x = points[2].x = x;
    points[0].y = top;
    points[1].x = x + halfWidth;
    points[1].y = points[3].y = middle;
    points[2].y = bottom;
    points[3].x = x - halfWidth;
    screenDraw_quad(points, rgba);
}

static void drawGrass(void) {
    f32 left = FIELD_X + MENU_WINDOW_SIDE;
    f32 top = WINDOW_Y + MENU_WINDOW_TOP;
    f32 width = FIELD_WIDTH - 2.0f * MENU_WINDOW_SIDE;
    f32 stripe = (WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / 8;
    int i;

    for (i = 0; i < 8; i++) {
        screenDraw_rect(left, top + i * stripe, width, stripe, i % 2 == 0 ? 0x2F7D3CFF : 0x358845FF);
    }
    drawQuad(FIELD_MIDDLE, 150.0f, 360.0f, 200.0f, 246.0f, 0xB9824EFF);
    drawQuad(FIELD_MIDDLE, 182.0f, 322.0f, 136.0f, 246.0f, 0x358845FF);
}

static void drawField(int frame) {
    int shown = getShownCard();
    char text[32];
    int i;

    menuDraw_window(FIELD_X, WINDOW_Y, FIELD_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(team->name, FIELD_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 200.0f);
    menuFrame_append(menuFrame_writeNumber(text, countPairs()), countPairs() == 1 ? " pair with good chemistry" : " pairs with good chemistry");
    menuDraw_text(text, FIELD_X + FIELD_WIDTH - 22.0f, TITLE_Y, 9.0f, &titleText, MENU_TEXT_RIGHT, 200.0f);
    menuDraw_window(BENCH_X, WINDOW_Y, BENCH_WIDTH, WINDOW_HEIGHT);
    if (hasMore) {
        menuDraw_text("Bench", BENCH_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
        menuFrame_append(menuFrame_writeNumber(text, benchCount), " cards");
        menuDraw_text(text, BENCH_X + BENCH_WIDTH - 20.0f, TITLE_Y, 9.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    } else {
        menuDraw_text("Bench", BENCH_X + 0.5f * BENCH_WIDTH, TITLE_Y, 11.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    }
    drawGrass();
    for (i = 0; i < TEAM_CARDS; i++) {
        f32 x = spotPlaces[i].x;
        f32 y = spotPlaces[i].y;
        f32 height = i < PLAYERS_PER_TEAM ? FIELD_CARD : BENCH_CARD;

        if (isEmpty(i)) {
            continue;
        }
        drawCard(team->spots[i], x, y, height, i == cursor, i == held, frame);
        if (i < PLAYERS_PER_TEAM) {
            menuDraw_orangePill(x - 19.0f, y + 0.5f * height - 6.0f, 38.0f, 15.0f);
            menuDraw_text(positionNames[i], x, y + 0.5f * height - 6.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        } else if (hasMore && benchSpot != NO_CARD) {
            u8 ratings[PLAYERS_PER_TEAM];

            cardDraw_ratePositions(&team->cards[team->spots[i]], ratings);
            menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, positionNames[benchSpot]), " "), ratings[benchSpot]);
            menuDraw_orangePill(x - 24.0f, y + 0.5f * height - 6.0f, 48.0f, 15.0f);
            menuDraw_text(text, x, y + 0.5f * height - 6.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 42.0f);
        }
        if (areCardsFriends(shown, team->spots[i])) {
            cardTeamMenu_drawFriendMark(x, y - 0.5f * height + 5.0f);
        }
    }
    if (hasMore) {
        menuFrame_drawMore(BENCH_X + 0.5f * BENCH_WIDTH, 60.0f, 372.0f, benchRow > 0,
                           (benchRow + BENCH_CARDS / BENCH_COLUMNS) * BENCH_COLUMNS < benchCount);
    }
}

static void drawOrder(int frame) {
    static const char* const places[PLAYERS_PER_TEAM] = {
        "Leadoff", "Bats 2nd", "Bats 3rd", "Cleanup", "Bats 5th", "Bats 6th", "Bats 7th", "Bats 8th", "Bats 9th",
    };
    int shown = getShownCard();
    int position = cardTeamMenu_getPosition(team, shown);
    const Card* card = &team->cards[shown];
    CardPose pose;
    char text[48];
    int i;

    menuDraw_window(ORDER_X, WINDOW_Y, ORDER_WIDTH, WINDOW_HEIGHT);
    menuDraw_text(team->name, ORDER_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 250.0f);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 x = ORDER_X + MENU_WINDOW_SIDE + (i + 0.5f) * ORDER_PITCH;

        drawCard(team->order[i], x, ORDER_Y, ORDER_CARD, i == cursor, i == held, frame);
        menuDraw_orangePill(x - 13.0f, ORDER_Y + 48.0f, 26.0f, 18.0f);
        menuFrame_writeNumber(text, i + 1);
        menuDraw_text(text, x, ORDER_Y + 48.0f, 11.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
    for (i = 1; i < PLAYERS_PER_TEAM; i++) {
        if (areCardsFriends(team->order[i - 1], team->order[i])) {
            cardTeamMenu_drawFriendMark(ORDER_X + MENU_WINDOW_SIDE + i * ORDER_PITCH, ORDER_Y - 38.0f);
        }
    }
    cardDraw_setPose(&pose, 320.0f, BIG_CARD_Y, BIG_CARD);
    cardDraw_card(card, team->places[shown], &pose, frame, 255);
    menuDraw_text(places[cursor], 140.0f, BIG_CARD_Y - 14.0f, 22.0f, &positionText, MENU_TEXT_CENTER, 210.0f);
    menuFrame_append(menuFrame_append(text, "Plays "), positionNames[position]);
    menuDraw_text(text, 140.0f, BIG_CARD_Y + 18.0f, 12.0f, &menuValueText, MENU_TEXT_CENTER, 210.0f);
    menuDraw_text(characterNames[cardBox_getCharacter(card->number)], 500.0f, BIG_CARD_Y - 14.0f, 14.0f, &menuValueText,
                  MENU_TEXT_CENTER, 210.0f);
    menuDraw_text(cardDraw_getRarityName(cardBox_getRarity(card->number)), 500.0f, BIG_CARD_Y + 12.0f, 11.0f, &positionText,
                  MENU_TEXT_CENTER, 210.0f);
}

// A line of the matchup: the position, the face and the name
static void drawPlayer(const CardTeam* cards, int place, f32 x, f32 y, f32 width, f32 height) {
    const Card* card = &cards->cards[cards->order[place]];
    int character = cardBox_getCharacter(card->number);
    char text[4];

    menuFrame_writeNumber(text, place + 1);
    menuDraw_text(text, x + 14.0f, y, 11.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    menuDraw_text(positionNames[cardTeamMenu_getPosition(cards, cards->order[place])], x + 40.0f, y, 11.0f, &positionText,
                  MENU_TEXT_CENTER, 0.0f);
    screenDraw_icon(GLYPHS, PICTURE_FACES + character, x + 72.0f, y, height - 3.0f, 0, COLOR_WHITE);
    menuDraw_text(characterNames[character], x + 92.0f, y, 10.0f, &menuValueText, MENU_TEXT_LEFT,
                  width - 92.0f - (card->kind != CARD_NORMAL ? 64.0f : 8.0f));
    if (card->kind != CARD_NORMAL) {
        menuDraw_text(cardDraw_getKindName((CARD_KIND)card->kind), x + width - 8.0f, y, 8.0f, &positionText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawHelp(const char* note) {
    char text[96];

    if (note[0] != '\0') {
        menuDraw_text(note, 320.0f, HELP_Y, 10.0f, &menuSelectedText, MENU_TEXT_CENTER, 580.0f);
    } else if (held != NO_CARD) {
        BOOL isSorted = page == TEAM_PAGE_FIELD && hasMore && heldOnBench == NO_CARD;

        menuDraw_text(isSorted ? "Pick the card to swap with. The best ones for this position come first on the bench." :
                      page == TEAM_PAGE_FIELD ? "Pick the card to swap with." : "Left and right move this batter.", 320.0f, HELP_Y, 10.0f,
                      &menuSelectedText, MENU_TEXT_CENTER, 580.0f);
    } else if (page == TEAM_PAGE_ORDER) {
        menuDraw_text("CHEM links two batters in a row with good chemistry.", 320.0f, HELP_Y, 10.0f, &helpText, MENU_TEXT_CENTER,
                      580.0f);
    } else {
        const Card* card = &team->cards[getShownCard()];
        const char* name = characterNames[cardBox_getCharacter(card->number)];

        cardDraw_writePositions(card, menuFrame_append(menuFrame_append(text, name), " plays best at "));
        strcat(text, hasMore ? ". All your cards are on the bench." : ". CHEM marks good chemistry.");
        menuDraw_text(text, 320.0f, HELP_Y, 10.0f, &helpText, MENU_TEXT_CENTER, 580.0f);
    }
}

void cardTeamMenu_draw(int frame, const char* note) {
    static const FooterItem fieldFooter[] = {
        { FOOTER_A, "Swap" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Best nine" }, { FOOTER_START, "Next" }, { FOOTER_B, "Back" },
    };
    static const FooterItem orderFooter[] = {
        { FOOTER_A, "Move" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Best order" }, { FOOTER_START, "Done" }, { FOOTER_B, "Back" },
    };

    if (page == TEAM_PAGE_FIELD) {
        menuFrame_drawHeader("Build Your Team", ICON_TEAMS);
        drawField(frame);
        menuFrame_drawFooter(fieldFooter, ARRAY_COUNT(fieldFooter));
    } else {
        menuFrame_drawHeader("Batting Order", ICON_TEAMS);
        drawOrder(frame);
        menuFrame_drawFooter(orderFooter, ARRAY_COUNT(orderFooter));
    }
    drawHelp(note);
    if (isLooking) {
        cardLook_draw(&team->cards[getShownCard()], team->places[getShownCard()], team->profile, frame);
    }
}

void cardTeamMenu_drawTeam(int number, f32 x) {
    f32 pitch = (MATCHUP_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / PLAYERS_PER_TEAM;
    f32 width = CARD_TEAM_WIDTH - 2.0f * MENU_WINDOW_SIDE;
    int i;

    menuDraw_window(x, WINDOW_Y, CARD_TEAM_WIDTH, MATCHUP_HEIGHT);
    menuDraw_text(cardTeams[number].name, x + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 250.0f);
    x += MENU_WINDOW_SIDE;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 y = WINDOW_Y + MENU_WINDOW_TOP + (i + 0.5f) * pitch;

        if (i % 2 == 0) {
            screenDraw_rect(x, y - 0.5f * pitch, width, pitch, MENU_WINDOW_STRIPE);
        }
        drawPlayer(&cardTeams[number], i, x, y, width, pitch);
    }
}

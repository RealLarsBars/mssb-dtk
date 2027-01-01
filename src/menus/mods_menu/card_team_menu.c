#include "menus/mods_menu/card_team_menu.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/smart_batting_order.h"
#include "main/mods/smart_random_teams.h"
#include "main/mods/ultimate_team.h"
#include "main/mods/stat_bars.h"
#include "menus/mods_menu/card_club.h"
#include "menus/mods_menu/card_grid.h"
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

#define REPLACE_Y 43.0f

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
static BOOL hasMore; // the team keeps more cards than these, which can take their places
static BOOL isReplacing; // picks one of them for the cursor's place
static char news[96]; // what the last press did, or empty

// ---- The best positions ----

#define POSITION_SETS (1 << PLAYERS_PER_TEAM) // every set of taken positions, one bit each
#define RATING_SCALE 16.0f
#define OVERALL_WEIGHT 0.3f // of the big number on the card, so that a much better card isn't left out for a small detail

// The best way to fill each set with the first cards, and where the last of those plays
typedef struct TeamSearch {
    s16 best[TEAM_CARDS + 1][POSITION_SETS]; // -1: not possible
    s8 positions[TEAM_CARDS + 1][POSITION_SETS];
} TeamSearch;

static int ratePosition(const u8* ratings, int position) {
    return (int)RATING_SCALE * (position == FIELDING_POSITION_PITCHER ? PITCHER_WEIGHT * ratings[position] : ratings[position]);
}

// What a card is worth wherever it plays
static int rateAnywhere(const Card* card) {
    StatTable stats;

    cardDraw_getStats(card, &stats);
    return (int)(RATING_SCALE * (BATTING_WEIGHT * statBars_rateBatting(&stats) + OVERALL_WEIGHT * cardBox_rate(card)));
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

// The best nine of the cards and where they play. The others follow them in `spots`.
static void chooseNine(CardTeam* cards) {
    static TeamSearch search;
    int left = POSITION_SETS - 1;
    int bench = PLAYERS_PER_TEAM;
    int set;
    int i;
    int position;

    memset(search.best[0], -1, sizeof(search.best[0]));
    search.best[0][0] = 0;
    for (i = 0; i < cards->count; i++) {
        const Card* card = &cards->cards[i];
        u8 ratings[PLAYERS_PER_TEAM];
        int anywhere;

        memcpy(search.best[i + 1], search.best[i], sizeof(search.best[0]));
        memset(search.positions[i + 1], NO_CARD, sizeof(search.positions[0]));
        cardDraw_ratePositions(card, ratings);
        anywhere = rateAnywhere(card);
        for (position = 0; position < PLAYERS_PER_TEAM; position++) {
            int value = anywhere + ratePosition(ratings, position);

            for (set = 0; set < POSITION_SETS; set++) {
                int filled = set | 1 << position;

                if (filled != set && search.best[i][set] >= 0 && search.best[i][set] + value > search.best[i + 1][filled]) {
                    search.best[i + 1][filled] = search.best[i][set] + value;
                    search.positions[i + 1][filled] = position;
                }
            }
        }
    }
    for (i = cards->count; i > 0; i--) {
        position = search.positions[i][left];
        if (position != NO_CARD) {
            cards->spots[position] = i - 1;
            left &= ~(1 << position);
        }
    }
    for (i = 0; i < cards->count; i++) {
        if (cardTeamMenu_getPosition(cards, i) == NO_CARD) {
            cards->spots[bench++] = i;
        }
    }
}

void cardTeamMenu_pickBest(CardTeam* cards) {
    chooseNine(cards);
    chooseOrder(cards);
    cards->isOrdered = FALSE;
}

// How much a card helps a team that has a place for it. Pitching has no more weight than the other positions here, as a
// team needs just one pitcher.
static int rateForTeam(const Card* card) {
    u8 ratings[PLAYERS_PER_TEAM];
    int best = 0;
    int i;

    cardDraw_ratePositions(card, ratings);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ratings[i] > best) {
            best = ratings[i];
        }
    }
    return (int)RATING_SCALE * best + rateAnywhere(card);
}

// Puts a card in its place among the best ones behind the nine, unless there are enough better ones.
static void addToBench(CardTeam* cards, int* ratings, const Card* card, int rating) {
    int at;

    if (cards->count < TEAM_CARDS) {
        cards->count++;
    } else if (rating <= ratings[TEAM_CARDS - 1]) {
        return;
    }
    for (at = cards->count - 1; at > PLAYERS_PER_TEAM && ratings[at - 1] < rating; at--) {
        ratings[at] = ratings[at - 1];
        cards->cards[at] = cards->cards[at - 1];
    }
    ratings[at] = rating;
    cards->cards[at] = *card;
}

// Leaves only the best nine of the cards, in the order of their positions.
static void keepNine(CardTeam* cards) {
    Card nine[PLAYERS_PER_TEAM];
    int i;

    chooseNine(cards);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        nine[i] = cards->cards[cards->spots[i]];
    }
    memcpy(cards->cards, nine, sizeof(nine));
    cards->count = PLAYERS_PER_TEAM;
}

static int countAmongNine(const CardTeam* cards, const Card* card) {
    int count = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        count += cards->cards[i].number == card->number && cards->cards[i].kind == card->kind;
    }
    return count;
}

// A card that isn't among the best nine of some of the cards isn't among the best nine of all of them either. So a few at a
// time can try for a place, and what is left at the end is the best team.
void cardTeamMenu_pickBestOfClub(CardTeam* cards) {
    int ratings[TEAM_CARDS];
    int copies;
    int kind;
    int i;
    Card card;

    cards->count = 0;
    for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
        for (i = 0; i < CARD_COUNT; i++) {
            card.number = i;
            card.kind = kind;
            for (copies = cardClub_getCopies(cards - cardTeams, i, (CARD_KIND)kind); copies > 0; copies--) {
                if (cards->count == TEAM_CARDS) {
                    keepNine(cards);
                }
                cards->cards[cards->count++] = card;
            }
        }
    }
    keepNine(cards);
    for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
        for (i = 0; i < CARD_COUNT; i++) {
            int rating;

            copies = cardClub_getCopies(cards - cardTeams, i, (CARD_KIND)kind);
            if (copies == 0) {
                continue;
            }
            card.number = i;
            card.kind = kind;
            rating = rateForTeam(&card);
            for (copies -= countAmongNine(cards, &card); copies > 0; copies--) {
                addToBench(cards, ratings, &card, rating);
            }
        }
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
    u8 ratings[PLAYERS_PER_TEAM];

    if (spot >= PLAYERS_PER_TEAM) {
        return rateForTeam(card);
    }
    cardDraw_ratePositions(card, ratings);
    return rateAnywhere(card) + ratePosition(ratings, spot);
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

// ---- Replacing a card with one that isn't on the team ----

typedef struct OtherCard {
    Card card;
    u8 copies;
    u8 isTwin; // of a card on the team
    s16 rating;
} OtherCard;

static OtherCard others[ALL_CARDS];
static int otherCount;

static int countOnTeam(const Card* card) {
    int count = 0;
    int i;

    for (i = 0; i < TEAM_CARDS; i++) {
        count += team->cards[i].number == card->number && team->cards[i].kind == card->kind;
    }
    return count;
}

// The best ones for the place come first, and copies of the team's cards last.
static void addOther(const OtherCard* card) {
    int i;

    for (i = otherCount++; i > 0; i--) {
        const OtherCard* before = &others[i - 1];

        if (before->isTwin != card->isTwin ? card->isTwin : before->rating >= card->rating) {
            break;
        }
        others[i] = *before;
    }
    others[i] = *card;
}

// How good a card is at the cursor's position. The bench takes the highest ratings.
static int rateOther(const Card* card) {
    u8 ratings[PLAYERS_PER_TEAM];
    int overall = cardBox_rate(card);

    if (cursor >= PLAYERS_PER_TEAM) {
        return overall;
    }
    cardDraw_ratePositions(card, ratings);
    return ratings[cursor] * 100 + overall;
}

static void startReplacing(void) {
    int number;
    int kind;
    int i;

    otherCount = 0;
    for (number = 0; number < CARD_COUNT; number++) {
        for (kind = 0; kind < CARD_KIND_COUNT; kind++) {
            int copies = cardClub_getCopies(teamNumber, number, (CARD_KIND)kind);
            OtherCard other;

            if (copies == 0) {
                continue;
            }
            other.card.number = number;
            other.card.kind = kind;
            other.isTwin = countOnTeam(&other.card) != 0;
            other.copies = copies - countOnTeam(&other.card);
            if (other.copies > 0) {
                other.rating = rateOther(&other.card);
                addOther(&other);
            }
        }
    }
    if (otherCount == 0) {
        strcpy(news, "All of your cards are on the team already.");
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    cardGrid_start(teamNumber ^ 1, team->profile); // the other team doesn't show now
    if (cursor < PLAYERS_PER_TEAM) {
        cardGrid_showPosition(cursor);
    }
    for (i = 0; i < otherCount; i++) {
        cardGrid_add(&others[i].card, others[i].copies, FALSE);
    }
    cardGrid_open();
    isReplacing = TRUE;
    playModsMenuSound(MENU_SFX_OPEN);
}

static const char* getName(const Card* card) {
    return characterNames[cardBox_getCharacter(card->number)];
}

static void replace(const Card* card) {
    int slot = team->spots[cursor];
    Card* old = &team->cards[slot];

    menuFrame_append(menuFrame_append(menuFrame_append(news, getName(card)), " is on your team now, instead of "), getName(old));
    strcat(news, ".");
    *old = *card;
    cardPictures_loadCard(team->places[slot], card->number);
    if (cursor < PLAYERS_PER_TEAM && !team->isOrdered) {
        chooseOrder(team);
    }
    isReplacing = FALSE;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

static void updateReplacing(u16 pressed, u16 repeated) {
    switch (cardGrid_update(pressed, repeated)) {
        case CARD_GRID_ACTION_CHOOSE:
            replace(cardGrid_getChosen());
            break;
        case CARD_GRID_ACTION_BACK:
            isReplacing = FALSE;
            playModsMenuSound(MENU_SFX_CANCEL);
            break;
        default:
            break;
    }
}

static void pickBestNine(void) {
    if (hasMore) {
        cardTeamMenu_pickBestOfClub(team);
        cardTeamMenu_loadPictures(team);
    } else {
        cardTeamMenu_pickBest(team);
    }
}

// ---- Batting hands ----

BOOL cardTeamMenu_hasOtherHand(const CardTeam* cards, int card) {
    int number = cards->cards[card].number;

    return cards->profile != PROFILE_NONE ? ultimateTeam_hasOtherHand(cards->profile, number)
                                          : cardSet_has(cards->otherHands, number, CARD_NORMAL);
}

static const char* getHandName(int card) {
    StatTable stats;

    cardDraw_getStats(&team->cards[card], &stats);
    return (stats.BattingStance ^ cardTeamMenu_hasOtherHand(team, card)) == BATTING_HAND_LEFT ? "left" : "right";
}

static void switchHand(int card) {
    int number = team->cards[card].number;

    if (team->profile != PROFILE_NONE) {
        ultimateTeam_switchHand(team->profile, number);
    } else if (cardTeamMenu_hasOtherHand(team, card)) {
        cardSet_remove(team->otherHands, number, CARD_NORMAL);
    } else {
        cardSet_add(team->otherHands, number, CARD_NORMAL);
    }
    menuFrame_append(menuFrame_append(menuFrame_append(news, getName(&team->cards[card])), " bats "), getHandName(card));
    strcat(news, "-handed now.");
    playModsMenuSound(MENU_SFX_CONFIRM);
}

// ---- Input ----

static void openPage(TEAM_PAGE next) {
    page = next;
    cursor = 0;
    held = NO_CARD;
}

void cardTeamMenu_open(int number, BOOL hasClub) {
    teamNumber = number;
    hasMore = hasClub;
    team = &cardTeams[number];
    isLooking = isReplacing = FALSE;
    news[0] = '\0';
    openPage(TEAM_PAGE_FIELD);
    if (team->spots[0] == NO_CARD) {
        cardTeamMenu_pickBest(team);
    }
}

BOOL cardTeamMenu_takesBack(void) {
    return isLooking || isReplacing || held != NO_CARD || page == TEAM_PAGE_ORDER;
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
    if (page == TEAM_PAGE_FIELD) {
        cursor = findSpot(repeated);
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
    if (held == NO_CARD) {
        held = cursor;
    } else {
        if (page == TEAM_PAGE_FIELD && held != cursor) {
            swapSpots(held, cursor);
        }
        held = NO_CARD;
    }
    playModsMenuSound(MENU_SFX_CONFIRM);
}

BOOL cardTeamMenu_update(u16 pressed, u16 repeated) {
    if ((pressed | repeated) != 0) {
        news[0] = '\0';
    }
    if (isReplacing) {
        updateReplacing(pressed, repeated);
    } else if (pressed & INPUT_TRIGGER_L) {
        switchHand(getShownCard());
    } else if (isLooking) {
        if (cardLook_update(pressed, repeated)) {
            isLooking = FALSE;
        }
    } else if (pressed & INPUT_BUTTON_B) {
        if (held != NO_CARD) {
            held = NO_CARD;
        } else {
            openPage(TEAM_PAGE_FIELD);
        }
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (pressed & INPUT_BUTTON_START) {
        if (page == TEAM_PAGE_ORDER) {
            return TRUE;
        }
        openPage(TEAM_PAGE_ORDER);
        playModsMenuSound(MENU_SFX_OPEN);
    } else if ((pressed & INPUT_BUTTON_X) && page == TEAM_PAGE_FIELD && hasMore) {
        held = NO_CARD;
        startReplacing();
    } else if (pressed & (page == TEAM_PAGE_FIELD && hasMore ? INPUT_TRIGGER_R : INPUT_BUTTON_X)) {
        if (page == TEAM_PAGE_FIELD) {
            pickBestNine();
        } else {
            chooseOrder(team);
            team->isOrdered = FALSE;
        }
        held = NO_CARD;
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
    menuDraw_text("Bench", BENCH_X + 0.5f * BENCH_WIDTH, TITLE_Y, 11.0f, &titleText, MENU_TEXT_CENTER, 0.0f);
    drawGrass();
    for (i = 0; i < TEAM_CARDS; i++) {
        f32 x = spotPlaces[i].x;
        f32 y = spotPlaces[i].y;
        f32 height = i < PLAYERS_PER_TEAM ? FIELD_CARD : BENCH_CARD;

        drawCard(team->spots[i], x, y, height, i == cursor, i == held, frame);
        if (i < PLAYERS_PER_TEAM) {
            menuDraw_orangePill(x - 19.0f, y + 0.5f * height - 6.0f, 38.0f, 15.0f);
            menuDraw_text(positionNames[i], x, y + 0.5f * height - 6.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        } else if (held != NO_CARD && held < PLAYERS_PER_TEAM) {
            u8 ratings[PLAYERS_PER_TEAM];

            cardDraw_ratePositions(&team->cards[team->spots[i]], ratings);
            menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, positionNames[held]), " "), ratings[held]);
            menuDraw_orangePill(x - 24.0f, y + 0.5f * height - 6.0f, 48.0f, 15.0f);
            menuDraw_text(text, x, y + 0.5f * height - 6.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 42.0f);
        }
        if (areCardsFriends(shown, team->spots[i])) {
            cardTeamMenu_drawFriendMark(x, y - 0.5f * height + 5.0f);
        }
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
    menuFrame_append(menuFrame_append(menuFrame_append(text, "Bats "), getHandName(shown)), "-handed");
    menuDraw_text(text, 140.0f, BIG_CARD_Y + 38.0f, 12.0f, &menuValueText, MENU_TEXT_CENTER, 210.0f);
    menuDraw_text(characterNames[cardBox_getCharacter(card->number)], 500.0f, BIG_CARD_Y - 14.0f, 14.0f, &menuValueText,
                  MENU_TEXT_CENTER, 210.0f);
    menuDraw_text(cardDraw_getTierName(card), 500.0f, BIG_CARD_Y + 12.0f, 11.0f, &positionText, MENU_TEXT_CENTER, 210.0f);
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
    char text[128];

    if (news[0] != '\0') {
        note = news;
    }
    if (note[0] != '\0') {
        menuDraw_text(note, 320.0f, HELP_Y, 10.0f, &menuSelectedText, MENU_TEXT_CENTER, 580.0f);
    } else if (held != NO_CARD) {
        menuDraw_text(page == TEAM_PAGE_FIELD ? "Pick the card to swap with." : "Left and right move this batter.", 320.0f, HELP_Y, 10.0f,
                      &menuSelectedText, MENU_TEXT_CENTER, 580.0f);
    } else if (page == TEAM_PAGE_ORDER) {
        menuDraw_text("L switches the batting hand. CHEM links two batters with good chemistry.", 320.0f, HELP_Y, 10.0f, &helpText, MENU_TEXT_CENTER,
                      580.0f);
    } else {
        const Card* card = &team->cards[getShownCard()];
        const char* name = characterNames[cardBox_getCharacter(card->number)];

        cardDraw_writePositions(card, menuFrame_append(menuFrame_append(text, name), " plays best at "));
        menuFrame_append(menuFrame_append(text + strlen(text), " and bats "), getHandName(getShownCard()));
        strcat(text, hasMore ? ". L switches hands, R picks your best team." : ". L switches hands.");
        menuDraw_text(text, 320.0f, HELP_Y, 10.0f, &helpText, MENU_TEXT_CENTER, 580.0f);
    }
}

// Who has to make room, and for where
static void drawReplacing(int frame) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Put on Team" }, { FOOTER_Y, "Look" }, { FOOTER_B, "Back" } };
    const Card* old = &team->cards[team->spots[cursor]];
    char text[96];
    char* end = menuFrame_append(menuFrame_append(text, "Who plays instead of "), getName(old));

    menuFrame_drawHeader("Replace a Player", ICON_TEAMS);
    if (cursor < PLAYERS_PER_TEAM) {
        u8 ratings[PLAYERS_PER_TEAM];

        cardDraw_ratePositions(old, ratings);
        end = menuFrame_append(menuFrame_append(menuFrame_append(end, " - "), positionNames[cursor]), " ");
        menuFrame_writeNumber(end, ratings[cursor]);
    } else {
        menuFrame_append(end, " on the bench");
    }
    menuDraw_text(text, 320.0f, REPLACE_Y, 11.0f, &menuSelectedText, MENU_TEXT_CENTER, 560.0f);
    cardGrid_draw(frame);
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    cardGrid_drawLook(frame);
}

void cardTeamMenu_draw(int frame, const char* note) {
    static const FooterItem clubFooter[] = {
        { FOOTER_A, "Swap" }, { FOOTER_X, "Replace" }, { FOOTER_Y, "Look" }, { FOOTER_START, "Next" }, { FOOTER_B, "Back" },
    };
    static const FooterItem fieldFooter[] = {
        { FOOTER_A, "Swap" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Best nine" }, { FOOTER_START, "Next" }, { FOOTER_B, "Back" },
    };
    static const FooterItem orderFooter[] = {
        { FOOTER_A, "Move" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Best order" }, { FOOTER_START, "Done" }, { FOOTER_B, "Back" },
    };

    if (isReplacing) {
        drawReplacing(frame);
        return;
    }
    if (page == TEAM_PAGE_FIELD) {
        menuFrame_drawHeader("Build Your Team", ICON_TEAMS);
        drawField(frame);
        menuFrame_drawFooter(hasMore ? clubFooter : fieldFooter, ARRAY_COUNT(fieldFooter));
    } else {
        menuFrame_drawHeader("Batting Order", ICON_TEAMS);
        drawOrder(frame);
        menuFrame_drawFooter(orderFooter, ARRAY_COUNT(orderFooter));
    }
    drawHelp(note);
    if (isLooking) {
        cardLook_draw(&team->cards[getShownCard()], team->places[getShownCard()], team->profile,
                      cardTeamMenu_hasOtherHand(team, getShownCard()), frame);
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

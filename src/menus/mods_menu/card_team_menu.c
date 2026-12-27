#include "menus/mods_menu/card_team_menu.h"
#include "main/mods/character_names.h"
#include "main/mods/smart_random_teams.h"
#include "main/mods/stat_bars.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "math.h"
#include "menus/mods_menu/card_draw.h"
#include "menus/mods_menu/card_packs_menu.h"
#include "menus/mods_menu/card_pictures.h"
#include "menus/mods_menu/menu_frame.h"
#include "menus/mods_menu/mods_menu.h"
#include "string.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_TEAMS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
};

#define COLUMNS 5
#define ROWS (TEAM_CARDS / COLUMNS)

#define WINDOW_Y 34.0f
#define WINDOW_HEIGHT 350.0f
#define CARDS_X 13.0f
#define CARDS_WIDTH 366.0f
#define COLUMN_PITCH ((CARDS_WIDTH - 2.0f * MENU_WINDOW_SIDE) / COLUMNS)
#define CARD_PITCH ((WINDOW_HEIGHT - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / ROWS)
#define CARD_SIZE 91.0f
#define NINE_X 386.0f
#define NINE_WIDTH 241.0f
#define TITLE_Y (WINDOW_Y + 15.0f)
#define MATCHUP_HEIGHT 284.0f
#define HELP_Y 397.0f

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle positionText = { 0xFFE7A6FF, 0xD98A22FF, FALSE, FALSE };
static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static CardTeam* team;
static int teamNumber;
static int cursor; // on the cards
static BOOL isInNine; // the cursor is on the nine instead
static int nineCursor;
static int moved; // the position whose player is about to trade places, or NO_CARD
static BOOL isLooking; // at one card
static BOOL isArranged[TEAMS_PER_GAME]; // the player moved someone, so the others stay where they are
static const char* warning; // about the last button, or NULL

// ---- The best positions ----

#define POSITION_SETS (1 << PLAYERS_PER_TEAM) // every set of taken positions, one bit each
#define RATING_SCALE 16.0f
#define PLAYER_VALUE 2500 // more than all ratings together, so that nobody stays out while there is a free position

// The best way to fill each set with the first cards, and where the last of those plays
typedef struct TeamSearch {
    s16 best[TEAM_CARDS + 1][POSITION_SETS]; // -1: not possible
    s8 positions[TEAM_CARDS + 1][POSITION_SETS];
} TeamSearch;

static int rate(const Card* card, int position, int pitcherWeight) {
    int rating = mods_getPositionRatings(cardBox_getCharacter(card->number))[position];

    return PLAYER_VALUE + (int)RATING_SCALE * (position == FIELDING_POSITION_PITCHER ? pitcherWeight * rating : rating);
}

// Puts as many of the wanted cards on the team as it can.
static void arrange(CardTeam* cards, const u8* isWanted) {
    TeamSearch* search = (TeamSearch*)cardPictures_getWorkRoom();
    int most = 0;
    int wanted = 0; // until the team is full, everyone goes where they are good
    int set;
    int i;
    int position;

    for (i = 0; i < TEAM_CARDS; i++) {
        wanted += isWanted[i];
    }
    memset(search->best[0], -1, sizeof(search->best[0]));
    search->best[0][0] = 0;
    for (i = 0; i < TEAM_CARDS; i++) {
        const Card* card = &cards->cards[i];
        StatTable stats;
        int batting;

        memcpy(search->best[i + 1], search->best[i], sizeof(search->best[0]));
        memset(search->positions[i + 1], NO_CARD, sizeof(search->positions[0]));
        if (!isWanted[i]) {
            continue;
        }
        cardDraw_getStats(card, &stats);
        batting = RATING_SCALE * BATTING_WEIGHT * statBars_rateBatting(&stats);
        for (position = 0; position < PLAYERS_PER_TEAM; position++) {
            int value = batting + rate(card, position, wanted < PLAYERS_PER_TEAM ? 1 : PITCHER_WEIGHT);

            for (set = 0; set < POSITION_SETS; set++) {
                int filled = set | 1 << position;

                if (filled != set && search->best[i][set] >= 0 && search->best[i][set] + value > search->best[i + 1][filled]) {
                    search->best[i + 1][filled] = search->best[i][set] + value;
                    search->positions[i + 1][filled] = position;
                }
            }
        }
    }
    for (set = 1; set < POSITION_SETS; set++) {
        if (search->best[TEAM_CARDS][set] > search->best[TEAM_CARDS][most]) {
            most = set;
        }
    }
    memset(cards->nine, NO_CARD, sizeof(cards->nine));
    for (i = TEAM_CARDS; i > 0; i--) {
        position = search->positions[i][most];
        if (position != NO_CARD) {
            cards->nine[position] = i - 1;
            most &= ~(1 << position);
        }
    }
}

void cardTeamMenu_pickBest(int number) {
    u8 isWanted[TEAM_CARDS];

    memset(isWanted, TRUE, sizeof(isWanted));
    arrange(&cardTeams[number], isWanted);
    isArranged[number] = FALSE;
}

// ---- Changing the team ----

static int findPosition(int card) {
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (team->nine[i] == card) {
            return i;
        }
    }
    return NO_CARD;
}

static int countPlayers(void) {
    int count = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        count += team->nine[i] != NO_CARD;
    }
    return count;
}

// The others go to new positions around the change, unless the player has moved someone.
static void toggleCard(int card) {
    int position = findPosition(card);

    if (position == NO_CARD && countPlayers() == PLAYERS_PER_TEAM) {
        warning = "Your nine is full. Press A on someone in it to make room.";
        playModsMenuSound(MENU_SFX_DENIED);
        return;
    }
    if (isArranged[teamNumber]) {
        if (position != NO_CARD) {
            team->nine[position] = NO_CARD;
        } else {
            int best = NO_CARD;
            int i;

            for (i = 0; i < PLAYERS_PER_TEAM; i++) {
                if (team->nine[i] == NO_CARD &&
                    (best == NO_CARD || rate(&team->cards[card], i, 1) > rate(&team->cards[card], best, 1))) {
                    best = i;
                }
            }
            team->nine[best] = card;
        }
    } else {
        u8 isWanted[TEAM_CARDS];
        int i;

        for (i = 0; i < TEAM_CARDS; i++) {
            isWanted[i] = (findPosition(i) != NO_CARD) != (i == card);
        }
        arrange(team, isWanted);
    }
    playModsMenuSound(position != NO_CARD ? MENU_SFX_CANCEL : MENU_SFX_CONFIRM);
}

static void tradePlaces(void) {
    if (moved == NO_CARD) {
        moved = nineCursor;
    } else {
        s8 card = team->nine[moved];

        team->nine[moved] = team->nine[nineCursor];
        team->nine[nineCursor] = card;
        moved = NO_CARD;
        isArranged[teamNumber] = TRUE;
    }
    playModsMenuSound(MENU_SFX_CONFIRM);
}

// ---- Input ----

void cardTeamMenu_open(int number) {
    teamNumber = number;
    team = &cardTeams[number];
    cursor = nineCursor = 0;
    moved = NO_CARD;
    isInNine = isLooking = FALSE;
    warning = NULL;
    if (countPlayers() == 0) {
        isArranged[number] = FALSE;
    }
}

BOOL cardTeamMenu_takesBack(void) {
    return isLooking || moved != NO_CARD;
}

static int getShownCard(void) {
    return isInNine ? team->nine[nineCursor] : cursor;
}

static void moveCursor(u16 repeated) {
    if (isInNine) {
        if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
            nineCursor = (nineCursor + PLAYERS_PER_TEAM + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % PLAYERS_PER_TEAM;
        } else if (moved == NO_CARD) {
            isInNine = FALSE;
            cursor = nineCursor / 3 * COLUMNS + ((repeated & INPUT_BUTTON_LEFT) ? COLUMNS - 1 : 0);
        } else {
            return;
        }
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        cursor = (cursor + TEAM_CARDS + ((repeated & INPUT_BUTTON_UP) ? -COLUMNS : COLUMNS)) % TEAM_CARDS;
    } else {
        int column = cursor % COLUMNS + ((repeated & INPUT_BUTTON_LEFT) ? -1 : 1);

        if (column < 0 || column == COLUMNS) {
            isInNine = TRUE;
            nineCursor = cursor / COLUMNS * 3 + 1;
        } else {
            cursor += (repeated & INPUT_BUTTON_LEFT) ? -1 : 1;
        }
    }
    playModsMenuSound(MENU_SFX_CURSOR);
}

BOOL cardTeamMenu_update(u16 pressed, u16 repeated) {
    if (pressed != 0) {
        warning = NULL;
    }
    if (isLooking) {
        if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_Y)) {
            isLooking = FALSE;
            playModsMenuSound(MENU_SFX_CANCEL);
        }
        return FALSE;
    }
    if (pressed & INPUT_BUTTON_B) {
        moved = NO_CARD;
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (pressed & INPUT_BUTTON_START) {
        if (countPlayers() == PLAYERS_PER_TEAM) {
            return TRUE;
        }
        warning = "Pick 9 cards first. X picks the best nine for you.";
        playModsMenuSound(MENU_SFX_DENIED);
    } else if (pressed & INPUT_BUTTON_X) {
        cardTeamMenu_pickBest(teamNumber);
        moved = NO_CARD;
        playModsMenuSound(MENU_SFX_CONFIRM);
    } else if ((pressed & INPUT_BUTTON_Y) && getShownCard() != NO_CARD) {
        isLooking = TRUE;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (pressed & INPUT_BUTTON_A) {
        if (isInNine) {
            tradePlaces();
        } else {
            toggleCard(cursor);
        }
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN | INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        moveCursor(repeated);
    }
    return FALSE;
}

// ---- Drawing ----

static void drawCards(int frame) {
    char title[32];
    int i;

    menuDraw_window(CARDS_X, WINDOW_Y, CARDS_WIDTH, WINDOW_HEIGHT);
    menuFrame_append(menuFrame_append(title, team->name), " - 15 cards");
    menuDraw_text(title, CARDS_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 300.0f);
    for (i = 0; i < TEAM_CARDS; i++) {
        f32 x = CARDS_X + MENU_WINDOW_SIDE + (i % COLUMNS + 0.5f) * COLUMN_PITCH;
        f32 y = WINDOW_Y + MENU_WINDOW_TOP + (i / COLUMNS + 0.5f) * CARD_PITCH;
        int position = findPosition(i);
        CardPose pose;

        if (!isInNine && i == cursor) {
            screenDraw_rect(x - 34.5f, y - 48.0f, 69.0f, 96.0f, 0xFF9A20FF);
        }
        cardDraw_setPose(&pose, x, y, CARD_SIZE);
        cardDraw_card(&team->cards[i], CARD_PLACE(teamNumber, i), &pose, frame, 0);
        if (position != NO_CARD) {
            menuDraw_orangePill(x - 21.0f, y + 32.0f, 42.0f, 16.0f);
            menuDraw_text(positionNames[position], x, y + 32.0f, 9.0f, &menuValueText, MENU_TEXT_CENTER, 0.0f);
        }
    }
}

// A line of a list of players: the position, the face and the name
static void drawPlayer(const CardTeam* cards, int position, f32 x, f32 y, f32 width, f32 height) {
    int card = cards->nine[position];
    int character;

    menuDraw_text(positionNames[position], x + 22.0f, y, 11.0f, &positionText, MENU_TEXT_CENTER, 0.0f);
    if (card == NO_CARD) {
        menuDraw_text("-", x + 70.0f, y, 11.0f, &quietText, MENU_TEXT_LEFT, 0.0f);
        return;
    }
    character = cardBox_getCharacter(cards->cards[card].number);
    screenDraw_icon(GLYPHS, PICTURE_FACES + character, x + 54.0f, y, height - 3.0f, 0, COLOR_WHITE);
    menuDraw_text(characterNames[character], x + 74.0f, y, 10.0f, &menuValueText, MENU_TEXT_LEFT, width - 74.0f - 42.0f);
    if (cards->cards[card].isFoil) {
        menuDraw_text("FOIL", x + width - 8.0f, y, 8.0f, &positionText, MENU_TEXT_RIGHT, 0.0f);
    }
}

static void drawPlayers(const CardTeam* cards, f32 x, f32 windowWidth, f32 windowHeight, int selected, int picked) {
    f32 pitch = (windowHeight - MENU_WINDOW_TOP - MENU_WINDOW_BOTTOM) / PLAYERS_PER_TEAM;
    f32 width = windowWidth - 2.0f * MENU_WINDOW_SIDE;
    int i;

    x += MENU_WINDOW_SIDE;
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 y = WINDOW_Y + MENU_WINDOW_TOP + (i + 0.5f) * pitch;

        if (i % 2 == 0) {
            screenDraw_rect(x, y - 0.5f * pitch, width, pitch, MENU_WINDOW_STRIPE);
        }
        if (i == picked) {
            menuDraw_pill(x + 3.0f, y, width - 6.0f, pitch - 4.0f, 0x10588EFF);
        }
        if (i == selected) {
            menuDraw_orangePill(x + 3.0f, y, width - 6.0f, pitch - 4.0f);
        }
        drawPlayer(cards, i, x, y, width, pitch < 30.0f ? pitch : 30.0f);
    }
}

static void drawNine(void) {
    char count[8];

    menuDraw_window(NINE_X, WINDOW_Y, NINE_WIDTH, WINDOW_HEIGHT);
    menuDraw_text("Your Nine", NINE_X + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    menuFrame_append(menuFrame_writeNumber(count, countPlayers()), " of 9");
    menuDraw_text(count, NINE_X + NINE_WIDTH - 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    drawPlayers(team, NINE_X, NINE_WIDTH, WINDOW_HEIGHT, isInNine ? nineCursor : NO_CARD, moved);
}

static void drawHelp(const char* note) {
    char text[64];
    int card = getShownCard();

    if (note[0] != '\0') {
        menuDraw_text(note, 320.0f, HELP_Y, 10.0f, &menuSelectedText, MENU_TEXT_CENTER, 580.0f);
    } else if (warning != NULL) {
        menuDraw_text(warning, 320.0f, HELP_Y, 10.0f, &menuSelectedText, MENU_TEXT_CENTER, 580.0f);
    } else if (moved != NO_CARD) {
        menuDraw_text("Pick the position to trade places with.", 320.0f, HELP_Y, 10.0f, &helpText, MENU_TEXT_CENTER, 580.0f);
    } else if (card != NO_CARD) {
        int character = cardBox_getCharacter(team->cards[card].number);

        cardDraw_writePositions(character, menuFrame_append(menuFrame_append(text, characterNames[character]), " plays best at "));
        menuDraw_text(text, 320.0f, HELP_Y, 10.0f, &helpText, MENU_TEXT_CENTER, 580.0f);
    }
}

static void drawLook(int frame) {
    int card = getShownCard();
    CARD_RARITY rarity = cardBox_getRarity(team->cards[card].number);
    CardPose pose;

    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, 0x02040CDC);
    cardDraw_glow(320.0f, 218.0f, 300.0f, COLOR_ALPHA(cardDraw_getRarityColor(rarity), 110));
    cardDraw_setPose(&pose, 320.0f, 218.0f, 380.0f);
    cardDraw_card(&team->cards[card], CARD_PLACE(teamNumber, card), &pose, frame, 255);
    cardDraw_sheen(&pose, (frame % 170) / 45.0f, 150);
}

void cardTeamMenu_draw(int frame, const char* note) {
    static const FooterItem cardsFooter[] = {
        { FOOTER_A, "Add" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Best nine" }, { FOOTER_START, "Done" }, { FOOTER_B, "Back" },
    };
    static const FooterItem nineFooter[] = {
        { FOOTER_A, "Move" }, { FOOTER_Y, "Look" }, { FOOTER_X, "Best nine" }, { FOOTER_START, "Done" }, { FOOTER_B, "Back" },
    };
    FooterItem items[ARRAY_COUNT(cardsFooter)];

    menuFrame_drawHeader("Build Your Team", ICON_TEAMS);
    drawCards(frame);
    drawNine();
    drawHelp(note);
    memcpy(items, isInNine ? nineFooter : cardsFooter, sizeof(items));
    if (!isInNine && findPosition(cursor) != NO_CARD) {
        items[0].text = "Remove";
    }
    menuFrame_drawFooter(items, ARRAY_COUNT(items));
    if (isLooking) {
        drawLook(frame);
    }
}

void cardTeamMenu_drawTeam(int number, f32 x) {
    menuDraw_window(x, WINDOW_Y, CARD_TEAM_WIDTH, MATCHUP_HEIGHT);
    menuDraw_text(cardTeams[number].name, x + 22.0f, TITLE_Y, 11.0f, &titleText, MENU_TEXT_LEFT, 250.0f);
    drawPlayers(&cardTeams[number], x, CARD_TEAM_WIDTH, MATCHUP_HEIGHT, NO_CARD, NO_CARD);
}

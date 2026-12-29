#include "menus/mods_menu/card_draft_menu.h"
#include "main/frontend/mb_subfunc.h"
#include "main/mods/card_binder.h"
#include "main/mods/character_names.h"
#include "main/mods/menu_frame.h"
#include "main/mods/smart_random_teams.h"
#include "main/mods/stat_bars.h"
#include "main/system/input_types.h"
#include "main/team_management/orderchange.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/card_draw.h"
#include "menus/mods_menu/card_pictures.h"
#include "menus/mods_menu/card_team_menu.h"
#include "menus/mods_menu/mods_menu.h"
#include "string.h"

#define ICON_TEAMS 30 // a picture of UI_TAG_GLYPH_SHEETS

#define COLUMNS 10
#define ROW_COUNT (CARD_PLACES / COLUMNS)
#define COLUMN_PITCH 61.0f
#define ROW_PITCH 92.0f
#define FIRST_X (320.0f - 0.5f * COLUMN_PITCH * (COLUMNS - 1))
#define FIRST_Y 104.0f
#define CARD_SIZE 80.0f
#define NAMES_Y 43.0f
#define CPU_FRAMES 45

static const MenuTextStyle helpText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };

// A card on the table
typedef struct TableCard {
    Card card;
    u8 place; // where card_pictures.h has it
    s8 owner; // the team that took it, or NO_CARD
} TableCard;

static TableCard table[CARD_PLACES];
static int cursor;
static int turn; // how many cards are taken
static int firstTeam;
static int timer; // since the last card was taken
static BOOL isLooking;

// The best cards come first.
static void sortTable(void) {
    int i;
    int j;

    for (i = 1; i < CARD_PLACES; i++) {
        TableCard card = table[i];

        for (j = i; j > 0 && table[j - 1].card.number > card.card.number; j--) {
            table[j] = table[j - 1];
        }
        table[j] = card;
    }
}

void cardDraftMenu_open(void) {
    int team;
    int i;

    for (team = 0; team < TEAMS_PER_GAME; team++) {
        for (i = 0; i < TEAM_CARDS; i++) {
            TableCard* card = &table[CARD_PLACE(team, i)];

            card->card = cardTeams[team].cards[i];
            card->place = cardTeams[team].places[i];
            card->owner = NO_CARD;
        }
        cardTeams[team].count = 0;
    }
    sortTable();
    firstTeam = randRangeInclusive(0, 1);
    turn = cursor = timer = 0;
    isLooking = FALSE;
}

// The team that picks second gets two in a row to make up for it, and so on.
int cardDraftMenu_getTeam(void) {
    return (turn + turn / 2 + firstTeam) % TEAMS_PER_GAME;
}

BOOL cardDraftMenu_takesBack(void) {
    return isLooking;
}

// The next card in a direction that nobody has yet, or the same one.
static int findFree(int from, int step) {
    int i;

    for (i = 1; i <= CARD_PLACES; i++) {
        int next = (from + i * step + CARD_PLACES * COLUMNS) % CARD_PLACES;

        if (table[next].owner == NO_CARD) {
            return next;
        }
    }
    return from;
}

static f32 rateCard(const TableCard* card) {
    const u8* ratings = mods_getPositionRatings(cardBox_getCharacter(card->card.number));
    StatTable stats;
    int best = 0;
    int i;

    cardDraw_getStats(&card->card, &stats);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ratings[i] > best) {
            best = ratings[i];
        }
    }
    return BATTING_WEIGHT * statBars_rateBatting(&stats) + best + randRangeInclusive(0, 20) / 10.0f;
}

static int pickForCpu(void) {
    int found = NO_CARD;
    f32 best = 0.0f;
    int i;

    for (i = 0; i < CARD_PLACES; i++) {
        if (table[i].owner == NO_CARD) {
            f32 rating = rateCard(&table[i]);

            if (found == NO_CARD || rating > best) {
                found = i;
                best = rating;
            }
        }
    }
    return found;
}

static void takeCard(int index) {
    int number = cardDraftMenu_getTeam();
    CardTeam* team = &cardTeams[number];
    TableCard* card = &table[index];

    card->owner = number;
    team->cards[team->count] = card->card;
    team->places[team->count] = card->place;
    team->count++;
    if (team->profile != PROFILE_NONE) {
        cardBinder_add(team->profile, &card->card);
    }
    turn++;
    timer = 0;
    playModsMenuSound(MENU_SFX_CONFIRM);
}

BOOL cardDraftMenu_update(u16 pressed, u16 repeated) {
    timer++;
    if (turn == CARD_PLACES) {
        return timer > CPU_FRAMES;
    }
    if (isLooking) {
        if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_Y)) {
            isLooking = FALSE;
            playModsMenuSound(MENU_SFX_CANCEL);
        }
    } else if (!cardTeams[cardDraftMenu_getTeam()].isHuman) {
        if (timer >= CPU_FRAMES) {
            takeCard(pickForCpu());
            cursor = findFree(CARD_PLACES - 1, 1); // the best card that is left
        }
    } else if (pressed & INPUT_BUTTON_Y) {
        isLooking = TRUE;
        playModsMenuSound(MENU_SFX_OPEN);
    } else if (pressed & INPUT_BUTTON_A) {
        if (table[cursor].owner != NO_CARD) {
            playModsMenuSound(MENU_SFX_DENIED);
        } else {
            takeCard(cursor);
            cursor = findFree(cursor, 1);
        }
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        cursor = (cursor + CARD_PLACES + ((repeated & INPUT_BUTTON_UP) ? -COLUMNS : COLUMNS)) % CARD_PLACES;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        cursor = findFree(cursor, (repeated & INPUT_BUTTON_LEFT) ? -1 : 1);
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return FALSE;
}

// ---- Drawing ----

static void drawName(int number, f32 x, MENU_TEXT_ALIGN align) {
    const CardTeam* team = &cardTeams[number];
    char text[32];

    menuFrame_append(menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, team->name), " - "), team->count), " of 15");
    menuDraw_text(text, x, NAMES_Y, 11.0f, turn < CARD_PLACES && number == cardDraftMenu_getTeam() ? &menuSelectedText : &menuValueText,
                  align, 240.0f);
}

static void drawTableCard(int index, int frame) {
    const TableCard* card = &table[index];
    f32 x = FIRST_X + COLUMN_PITCH * (index % COLUMNS);
    f32 y = FIRST_Y + ROW_PITCH * (index / COLUMNS);
    CardPose pose;

    if (index == cursor) {
        screenDraw_rect(x - 30.5f, y - 43.0f, 61.0f, 86.0f, 0xFF9A20FF);
    }
    cardDraw_setPose(&pose, x, y, CARD_SIZE);
    cardDraw_card(&card->card, card->place, &pose, frame, 0);
    if (card->owner != NO_CARD) {
        screenDraw_rect(x - 28.5f, y - 40.0f, 57.0f, 80.0f, 0x02040CC8);
        menuDraw_text(cardTeams[card->owner].name, x, y, 9.0f, &menuValueText, MENU_TEXT_CENTER, 52.0f);
    } else if (cardTeamMenu_countFriends(cardDraftMenu_getTeam(), cardBox_getCharacter(card->card.number)) > 0) {
        cardTeamMenu_drawFriendMark(x, y + 29.0f);
    }
}

static void drawHelp(const char* note) {
    const Card* card = &table[cursor].card;
    int character = cardBox_getCharacter(card->number);
    int friends = cardTeamMenu_countFriends(cardDraftMenu_getTeam(), character);
    char text[64 + CARD_BONUS_LENGTH];
    char* end;

    end = menuFrame_append(menuFrame_append(text, characterNames[character]), " - ");
    end = menuFrame_append(end, cardDraw_getRarityName(cardBox_getRarity(card->number)));
    if (card->kind != CARD_NORMAL) {
        end = menuFrame_append(menuFrame_append(end, " - "), cardDraw_getKindName((CARD_KIND)card->kind));
        cardDraw_writeBonus(card, menuFrame_append(end, " - "));
    }
    menuDraw_text(text, 320.0f, 350.0f, 13.0f, &menuValueText, MENU_TEXT_CENTER, 580.0f);
    cardDraw_writePositions(character, menuFrame_append(text, "Plays best at "));
    end = text + strlen(text);
    if (friends > 0) {
        end = menuFrame_writeNumber(menuFrame_append(end, ". Good chemistry with "), friends);
        menuFrame_append(end, " of your cards.");
    }
    if (note[0] != '\0') {
        menuDraw_text(note, 320.0f, 376.0f, 10.0f, &menuSelectedText, MENU_TEXT_CENTER, 580.0f);
    } else {
        menuDraw_text(text, 320.0f, 376.0f, 10.0f, &helpText, MENU_TEXT_CENTER, 580.0f);
    }
}

void cardDraftMenu_draw(int frame, const char* note) {
    static const FooterItem footer[] = { { FOOTER_A, "Take" }, { FOOTER_Y, "Look" }, { FOOTER_B, "Back" } };
    int i;

    menuFrame_drawHeader("Draft Your Cards", ICON_TEAMS);
    drawName(0, 30.0f, MENU_TEXT_LEFT);
    drawName(1, 610.0f, MENU_TEXT_RIGHT);
    for (i = 0; i < CARD_PLACES; i++) {
        drawTableCard(i, frame);
    }
    if (turn < CARD_PLACES) {
        drawHelp(note);
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    if (isLooking) {
        cardTeamMenu_drawLook(&table[cursor].card, table[cursor].place, PROFILE_NONE, frame);
    }
}

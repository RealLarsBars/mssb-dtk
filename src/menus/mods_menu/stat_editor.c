#include "menus/mods_menu/stat_editor.h"
#include "main/mods/character_names.h"
#include "main/mods/mod_settings.h"
#include "main/mods/stat_bars.h"
#include "main/mods/stat_edits.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "menus/mods_menu/menu_frame.h"
#include "menus/mods_menu/mods_menu.h"

#define GLYPHS UI_TAG_GLYPH_SHEETS

// Pictures of GLYPHS
enum {
    ICON_STATS = 30,
    PICTURE_FACES = 153, // + CHAR_ID
    ICON_DISC = 232,
};

#define GRID_COLUMNS 9
#define GRID_ROWS (NUM_CHOOSABLE_CHARACTERS / GRID_COLUMNS)
#define GRID_WINDOW_X 14.0f
#define GRID_WINDOW_Y 44.0f
#define GRID_WINDOW_WIDTH 408.0f
#define GRID_WINDOW_HEIGHT 300.0f
#define GRID_X (GRID_WINDOW_X + 28.0f)
#define GRID_Y (GRID_WINDOW_Y + 34.0f)
#define CELL_WIDTH 39.0f
#define CELL_HEIGHT 40.0f
#define FACE_SIZE 32.0f

#define CARD_X 430.0f
#define CARD_WIDTH 196.0f
#define BAR_X (CARD_X + 90.0f)
#define BAR_WIDTH 62.0f
#define BAR_VALUE_X (CARD_X + 176.0f)
#define BAR_FIRST_Y 214.0f
#define BAR_PITCH 26.0f

#define ROW_PITCH 27.0f
#define SLIDER_STEP 5

#define MOST_CHOICES 3

typedef struct StatText {
    const char* name;
    const char* help;
    const char* choices[MOST_CHOICES]; // NULL: a slider
    const char* choiceHelp[MOST_CHOICES];
} StatText;

typedef struct StatPage {
    const char* name;
    STAT first;
    int count;
} StatPage;

static const StatPage pages[] = {
    { "Batting", STAT_CONTACT, STAT_PITCH_SPEED - STAT_CONTACT },
    { "Pitching", STAT_PITCH_SPEED, STAT_SPEED - STAT_PITCH_SPEED },
    { "Fielding", STAT_SPEED, STAT_COUNT - STAT_SPEED },
};

// A slider's help is one text. Each choice has its own.
static const StatText texts[STAT_COUNT] = {
    // Batting
    { "Contact", "How much of the bat makes good contact on a normal swing.\nThe characters have 30 to 90." },
    { "Charge Contact", "How much of the bat makes good contact on a charged swing.\nThe characters have 10 to 45." },
    { "Power", "How hard a normal swing hits the ball.\nThe characters have 5 to 60." },
    { "Charge Power", "How hard a charged swing hits the ball.\nThe characters have 1 to 95." },
    { "Bunting", "How much of the bat makes good contact on a bunt.\nThe characters have 10 to 80." },
    { "Hit Height",
      NULL,
      { "LEVEL", "HIGH", "LOW" },
      { "Hits go high and low about equally.", "More hits go high, such as fly balls.",
        "More hits stay low, such as ground balls." } },
    { "Hit Side",
      NULL,
      { "EVEN", "PULL", "PUSH" },
      { "Hits have the same power on both sides of the field.",
        "Hits to the batter's own side go up to 5 percent harder,\nand hits to the other side up to 15 percent softer.",
        "Hits to the side across from the batter go up to 5 percent\nharder, and hits to the batter's side 15 percent softer." } },
    { "Curved Hits",
      NULL,
      { "OFF", "ON" },
      { "Hits curve the usual small amount in the air.", "Hits curve much more in the air,\nwhich makes them harder to catch." } },
    { "Star Swing",
      NULL,
      { "POP FLY", "GROUNDER", "LINE DRIVE" },
      { "The regular star swing hits a high fly ball.", "The regular star swing hits a hard ground ball.",
        "The regular star swing hits a line drive that curves." } },
    // Pitching
    { "Pitch Speed", "The speed of a normal pitch.\nThe characters have 110 to 130." },
    { "Charge Speed", "The speed of a fully charged pitch.\nThe characters have 150 to 175." },
    { "Curve", "How far to the side a pitch can be steered.\nThe characters have 30 to 90." },
    { "Curve Control", "How soon a pitch turns when it's steered: after 8 frames\nat 1, and 2 frames at 100. The characters have 40 to 90." },
    { "Cursed Ball", "Takes power from hits that aren't perfect. At 100 nice hits\nlose 20 percent and sour hits 50. The characters have 40 to 90." },
    { "Star Pitch",
      NULL,
      { "BREAKING", "FASTBALL", "CHANGE-UP" },
      { "The regular star pitch curves a lot.", "The regular star pitch is a very fast ball.",
        "The regular star pitch is a slow ball." } },
    // Running and fielding
    { "Speed", "How fast they run, both on the bases and in the field.\nThe characters have 10 to 90." },
    { "Throwing Arm", "How fast they throw the ball in the field.\nThe characters have 30 to 100." },
    { "Weight", "Heavier fielders block a hard hit over a wider area,\nand are harder to knock over at a base." },
    { "Laser Beam",
      NULL,
      { "OFF", "ON" },
      { "Throws to home have the usual speed.", "Throws to home are much faster\nwhile a runner is on 3rd." } },
    { "Quick Throw",
      NULL,
      { "OFF", "ON" },
      { "Winds up for 6 frames before a throw,\nand for 12 in the outfield.", "Throws right away, without winding up." } },
    { "Super Catch",
      NULL,
      { "OFF", "ON" },
      { "Can bobble a hard hit ball.", "Never bobbles a ball that comes straight from the bat." } },
    { "Ball Dash",
      NULL,
      { "OFF", "ON" },
      { "Runs at the usual speed while holding the ball.", "Runs 50 percent faster while holding the ball." } },
};

// With the colors of a character next to each other
static const u8 gridCharacters[GRID_ROWS * GRID_COLUMNS] = {
    CHAR_ID_MARIO, CHAR_ID_LUIGI, CHAR_ID_PEACH, CHAR_ID_DAISY, CHAR_ID_YOSHI, CHAR_ID_BIRDO, CHAR_ID_DK, CHAR_ID_DIDDY, CHAR_ID_DIXIE,
    CHAR_ID_WARIO, CHAR_ID_WALUIGI, CHAR_ID_BOWSER, CHAR_ID_BOWSERJR, CHAR_ID_BABYMARIO, CHAR_ID_BABYLUIGI, CHAR_ID_BOO, CHAR_ID_KINGBOO, CHAR_ID_PETEY,
    CHAR_ID_TOAD_RED, CHAR_ID_TOAD_BLUE, CHAR_ID_TOAD_YELLOW, CHAR_ID_TOAD_GREEN, CHAR_ID_TOAD_PURPLE, CHAR_ID_TOADETTE, CHAR_ID_TOADSWORTH, CHAR_ID_GOOMBA, CHAR_ID_PARAGOOMBA,
    CHAR_ID_KOOPA_GREEN, CHAR_ID_KOOPA_RED, CHAR_ID_PARATROOPA_RED, CHAR_ID_PARATROOPA_GREEN, CHAR_ID_MONTY, CHAR_ID_MAGIKOOPA_BLUE, CHAR_ID_MAGIKOOPA_RED, CHAR_ID_MAGIKOOPA_GREEN, CHAR_ID_MAGIKOOPA_YELLOW,
    CHAR_ID_SHYGUY_RED, CHAR_ID_SHYGUY_BLUE, CHAR_ID_SHYGUY_YELLOW, CHAR_ID_SHYGUY_GREEN, CHAR_ID_SHYGUY_BLACK, CHAR_ID_DRYBONES_GRAY, CHAR_ID_DRYBONES_GREEN, CHAR_ID_DRYBONES_RED, CHAR_ID_DRYBONES_BLUE,
    CHAR_ID_PIANTA_BLUE, CHAR_ID_PIANTA_RED, CHAR_ID_PIANTA_YELLOW, CHAR_ID_NOKI_BLUE, CHAR_ID_NOKI_RED, CHAR_ID_NOKI_GREEN, CHAR_ID_BRO_HAMMER, CHAR_ID_BRO_FIRE, CHAR_ID_BRO_BOOMERANG,
};

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static BOOL isGridShown; // or else the stats of the character
static int cursor;       // in gridCharacters
static int page;
static int row;

static int getCharacter(void) {
    return gridCharacters[cursor];
}

static STAT getStat(int pageRow) {
    return (STAT)(pages[page].first + pageRow);
}

static BOOL hasCaptainStarSkills(int character) {
    StatTable stats;

    statEdits_getTable(character, &stats);
    return stats.CaptainStarHitPitch != CAPTAIN_STAR_TYPE_NONE;
}

static BOOL isSlider(STAT stat) {
    return texts[stat].help != NULL;
}

// ---- Input ----

void statEditor_open(void) {
    isGridShown = TRUE;
}

static BOOL updateGrid(u16 pressed, u16 repeated) {
    int x = cursor % GRID_COLUMNS;
    int y = cursor / GRID_COLUMNS;

    if (pressed & INPUT_BUTTON_B) {
        playModsMenuSound(MENU_SFX_CANCEL);
        return FALSE;
    }
    if (pressed & INPUT_BUTTON_A) {
        isGridShown = FALSE;
        page = 0;
        row = 0;
        playModsMenuSound(MENU_SFX_CONFIRM);
        return TRUE;
    }
    if (pressed & INPUT_BUTTON_Y) {
        if (statEdits_isEdited(getCharacter())) {
            statEdits_reset(getCharacter());
            playModsMenuSound(MENU_SFX_CONFIRM);
        } else {
            playModsMenuSound(MENU_SFX_DENIED);
        }
        return TRUE;
    }
    if (repeated & INPUT_BUTTON_LEFT) {
        x = (x + GRID_COLUMNS - 1) % GRID_COLUMNS;
    } else if (repeated & INPUT_BUTTON_RIGHT) {
        x = (x + 1) % GRID_COLUMNS;
    }
    if (repeated & INPUT_BUTTON_UP) {
        y = (y + GRID_ROWS - 1) % GRID_ROWS;
    } else if (repeated & INPUT_BUTTON_DOWN) {
        y = (y + 1) % GRID_ROWS;
    }
    if (cursor != y * GRID_COLUMNS + x) {
        cursor = y * GRID_COLUMNS + x;
        playModsMenuSound(MENU_SFX_CURSOR);
    }
    return TRUE;
}

// Sliders stop at the multiples of SLIDER_STEP, and at the character's normal value.
static int getNextValue(STAT stat, int value, int direction) {
    int normal = statEdits_getNormal(getCharacter(), stat);
    int lowest = statEdits_getLowest(stat);
    int highest = statEdits_getHighest(stat);
    int next = value + direction;

    if (isSlider(stat) && highest - lowest > SLIDER_STEP) {
        while (next % SLIDER_STEP != 0 && next != normal && next > lowest && next < highest) {
            next += direction;
        }
    }
    return next < lowest ? lowest : next > highest ? highest : next;
}

static void changeStat(int value) {
    if (value != statEdits_get(getCharacter(), getStat(row))) {
        statEdits_set(getCharacter(), getStat(row), value);
        playModsMenuSound(MENU_SFX_CURSOR);
    }
}

static void updateStats(u16 pressed, u16 repeated) {
    STAT stat = getStat(row);
    int value = statEdits_get(getCharacter(), stat);

    if (pressed & INPUT_BUTTON_B) {
        isGridShown = TRUE;
        playModsMenuSound(MENU_SFX_CANCEL);
    } else if (pressed & (INPUT_TRIGGER_L | INPUT_TRIGGER_R)) {
        page = (page + ARRAY_COUNT(pages) + ((pressed & INPUT_TRIGGER_L) ? -1 : 1)) % ARRAY_COUNT(pages);
        row = 0;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (repeated & (INPUT_BUTTON_UP | INPUT_BUTTON_DOWN)) {
        row = (row + pages[page].count + ((repeated & INPUT_BUTTON_UP) ? -1 : 1)) % pages[page].count;
        playModsMenuSound(MENU_SFX_CURSOR);
    } else if (pressed & INPUT_BUTTON_Y) {
        changeStat(statEdits_getNormal(getCharacter(), stat));
    } else if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        changeStat(getNextValue(stat, value, (repeated & INPUT_BUTTON_LEFT) ? -1 : 1));
    } else if ((pressed & INPUT_BUTTON_A) && !isSlider(stat)) {
        changeStat(value == statEdits_getHighest(stat) ? statEdits_getLowest(stat) : value + 1);
    }
}

BOOL statEditor_update(u16 pressed, u16 repeated) {
    if (isGridShown) {
        return updateGrid(pressed, repeated);
    }
    updateStats(pressed, repeated);
    return TRUE;
}

// ---- Drawing the characters ----

static void drawBar(int i, const char* name, int value) {
    f32 y = BAR_FIRST_Y + i * BAR_PITCH;
    char number[4];

    menuFrame_writeNumber(number, value);
    menuDraw_text(name, CARD_X + 20.0f, y, 9.5f, &quietText, MENU_TEXT_LEFT, 66.0f);
    menuDraw_pill(BAR_X, y, BAR_WIDTH, 9.0f, 0x0A2250FF);
    menuDraw_orangePill(BAR_X + 1.0f, y, 7.0f + (BAR_WIDTH - 9.0f) * value / 10.0f, 7.0f);
    menuDraw_text(number, BAR_VALUE_X, y, 10.0f, &menuValueText, MENU_TEXT_RIGHT, 0.0f);
}

static void drawCard(void) {
    StatTable stats;
    StatBars bars;

    statEdits_getTable(getCharacter(), &stats);
    statBars_get(&stats, &bars);
    menuDraw_window(CARD_X, GRID_WINDOW_Y, CARD_WIDTH, GRID_WINDOW_HEIGHT);
    menuDraw_text(characterNames[getCharacter()], CARD_X + 0.5f * CARD_WIDTH, GRID_WINDOW_Y + 15.0f, 10.5f, &titleText,
                  MENU_TEXT_CENTER, CARD_WIDTH - 40.0f);
    screenDraw_icon(GLYPHS, PICTURE_FACES + getCharacter(), CARD_X + 0.5f * CARD_WIDTH, 133.0f, 88.0f, 0, COLOR_WHITE);
    menuDraw_text(statEdits_isEdited(getCharacter()) ? "Edited" : "Normal stats", CARD_X + 0.5f * CARD_WIDTH, 190.0f, 10.0f,
                  statEdits_isEdited(getCharacter()) ? &menuSelectedText : &quietText, MENU_TEXT_CENTER, 0.0f);
    drawBar(0, "Batting", bars.batting);
    drawBar(1, "Pitching", bars.pitching);
    drawBar(2, "Fielding", bars.fielding);
    drawBar(3, "Running", bars.running);
}

static void drawGrid(void) {
    static const FooterItem footer[] = {
        { FOOTER_ARROWS, "Move" }, { FOOTER_A, "Edit" }, { FOOTER_Y, "Normal Stats" }, { FOOTER_B, "Back" },
    };
    int i;

    menuFrame_drawHeader("Edit Stats", ICON_STATS);
    menuDraw_window(GRID_WINDOW_X, GRID_WINDOW_Y, GRID_WINDOW_WIDTH, GRID_WINDOW_HEIGHT);
    menuDraw_text("Characters", GRID_WINDOW_X + 22.0f, GRID_WINDOW_Y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 0.0f);
    for (i = 0; i < ARRAY_COUNT(gridCharacters); i++) {
        f32 x = GRID_X + (i % GRID_COLUMNS + 0.5f) * CELL_WIDTH;
        f32 y = GRID_Y + (i / GRID_COLUMNS + 0.5f) * CELL_HEIGHT;

        if (i == cursor) {
            menuDraw_orangePill(x - 0.5f * CELL_WIDTH, y, CELL_WIDTH, CELL_HEIGHT - 2.0f);
        }
        screenDraw_icon(GLYPHS, PICTURE_FACES + gridCharacters[i], x, y, FACE_SIZE, 0, COLOR_WHITE);
        if (statEdits_isEdited(gridCharacters[i])) {
            screenDraw_icon(GLYPHS, ICON_DISC, x + 13.0f, y + 12.0f, 12.0f, 0, 0x14161EFF);
            screenDraw_icon(GLYPHS, ICON_DISC, x + 13.0f, y + 12.0f, 9.0f, 0, 0xF08C1EFF);
        }
    }
    drawCard();
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    menuFrame_drawHelpLines("Pick a character to change their stats.\nAn orange dot marks the ones that you edited.", "");
}

// ---- Drawing the stats ----

static void drawStat(int pageRow) {
    f32 y = MENU_PANEL_Y + 19.5f + pageRow * ROW_PITCH;
    STAT stat = getStat(pageRow);
    int value = statEdits_get(getCharacter(), stat);
    int normal = statEdits_getNormal(getCharacter(), stat);
    int lowest = statEdits_getLowest(stat);
    int highest = statEdits_getHighest(stat);

    menuFrame_drawRow(texts[stat].name, y, pageRow == 0, pageRow == row);
    if (isSlider(stat)) {
        char number[4];

        // Weight goes from 1 to 5 on the screen.
        menuFrame_writeNumber(number, stat == STAT_WEIGHT ? value + 1 : value);
        menuFrame_drawSlider(y, (f32)(value - lowest) / (highest - lowest), (f32)(normal - lowest) / (highest - lowest), number,
                             value != normal);
    } else {
        menuFrame_drawChoices(y, texts[stat].choices, highest - lowest + 1, value - lowest, FALSE);
    }
}

static void drawStatHelp(void) {
    static const char normalLabel[] = "Normally ";
    STAT stat = getStat(row);
    int value = statEdits_get(getCharacter(), stat);
    int normal = statEdits_getNormal(getCharacter(), stat);
    int lowest = statEdits_getLowest(stat);
    char note[80];
    char* end = note;

    note[0] = '\0';
    if ((stat == STAT_STAR_SWING || stat == STAT_STAR_PITCH) && hasCaptainStarSkills(getCharacter())) {
        menuFrame_append(note, "Used when Captain Stars on the Teams page is REGULAR.");
    } else if (value != normal) {
        end = menuFrame_append(end, normalLabel);
        if (isSlider(stat)) {
            menuFrame_writeNumber(end, stat == STAT_WEIGHT ? normal + 1 : normal);
        } else {
            menuFrame_append(end, texts[stat].choices[normal - lowest]);
        }
    }
    menuFrame_drawHelp(texts[stat].name, isSlider(stat) ? texts[stat].help : texts[stat].choiceHelp[value - lowest], note);
}

static void drawStats(void) {
    static const FooterItem footer[] = {
        { FOOTER_ARROWS, "Change" }, { FOOTER_Y, "Normal" }, { FOOTER_B, "Back" },
    };
    char title[40];
    int i;

    menuFrame_append(menuFrame_append(menuFrame_append(title, characterNames[getCharacter()]), " - "), pages[page].name);
    menuFrame_drawHeader(title, PICTURE_FACES + getCharacter());
    menuFrame_drawPageArrows();
    menuFrame_drawPanel(pages[page].count * ROW_PITCH + 12.0f);
    for (i = 0; i < pages[page].count; i++) {
        drawStat(i);
    }
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
    drawStatHelp();
}

void statEditor_draw(void) {
    if (isGridShown) {
        drawGrid();
    } else {
        drawStats();
    }
}

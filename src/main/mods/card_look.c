#include "main/mods/card_look.h"
#include "main/mods/card_stats.h"
#include "main/mods/menu_frame.h"
#include "main/mods/ultimate_team.h"
#include "main/system/input_types.h"
#include "main/ui/spani_default.h"
#include "main/mods/card_draw.h"
#include "main/sound/sound_ids.h"
#include "main/sound/sound_setup.h"
#include "musyx/musyx.h"
#include "string.h"

#define CARD_X 172.0f
#define CARD_Y 218.0f
#define CARD_SIZE 380.0f
#define NOTES_X 322.0f
#define NOTES_WIDTH 300.0f
#define MOST_PITCH 24.0f   // between the rows of the window
#define ROWS_HEIGHT 312.0f // that there is room for
#define CARD_FACTS 6
#define LOOK_PAGES 3

#define playSound(id) sndFXStartEx(id, menuFxVolumes[(id) - MENU_SFX_CURSOR], SOUND_PAN_CENTER, 0)

static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xFFD27AFF, FALSE, FALSE };
static const MenuTextStyle nameText = { 0xEBEBEBFF, 0xCDCDCDFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

static int page;
static f32 pitch;
static f32 rowY; // of the next row

void cardLook_open(void) {
    page = 0;
    playSound(MENU_SFX_OPEN);
}

BOOL cardLook_update(u16 pressed, u16 repeated) {
    if (pressed & (INPUT_BUTTON_A | INPUT_BUTTON_B | INPUT_BUTTON_Y)) {
        playSound(MENU_SFX_CANCEL);
        return TRUE;
    }
    if (repeated & (INPUT_BUTTON_LEFT | INPUT_BUTTON_RIGHT)) {
        page = (page + LOOK_PAGES + ((repeated & INPUT_BUTTON_LEFT) ? -1 : 1)) % LOOK_PAGES;
        playSound(MENU_SFX_CURSOR);
    }
    return FALSE;
}

static void openWindow(const char* title, const char* note, int rows) {
    f32 height;
    f32 y;

    pitch = rows * MOST_PITCH > ROWS_HEIGHT ? ROWS_HEIGHT / rows : MOST_PITCH;
    height = MENU_WINDOW_TOP + rows * pitch + MENU_WINDOW_BOTTOM;
    y = CARD_Y - 0.5f * height;
    menuDraw_window(NOTES_X, y, NOTES_WIDTH, height);
    menuDraw_text(title, NOTES_X + 22.0f, y + 15.0f, 11.0f, &titleText, MENU_TEXT_LEFT, 150.0f);
    menuDraw_text(note, NOTES_X + NOTES_WIDTH - 22.0f, y + 15.0f, 11.0f, &titleText, MENU_TEXT_RIGHT, 0.0f);
    rowY = y + MENU_WINDOW_TOP + 0.5f * pitch;
}

static void drawRow(const char* name, const char* value, const MenuTextStyle* style) {
    menuDraw_text(name, NOTES_X + 24.0f, rowY, 11.0f, &nameText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(value, NOTES_X + NOTES_WIDTH - 24.0f, rowY, 11.5f, style, MENU_TEXT_RIGHT,
                  NOTES_WIDTH - 60.0f - menuDraw_textWidth(name, 11.0f, &nameText));
    rowY += pitch;
}

static void drawNumber(const char* name, int value) {
    char text[16];

    menuFrame_writeNumber(text, value);
    drawRow(name, text, &menuValueText);
}

// ---- What its kind adds, how rare it is, and what it has done ----

static void drawRate(const char* name, int value, BOOL isAverage) {
    char text[16];

    if (value < 0) {
        strcpy(text, "-");
    } else if (isAverage) {
        careerStats_writeAverage(value, text);
    } else {
        careerStats_writeHundredths(value, text);
    }
    drawRow(name, text, &menuValueText);
}

static void drawCardStats(const Card* card, int profile) {
    static const CardStats nothing;
    const CardStats* stats = cardStats_find(profile, card);
    CareerStats career;

    if (stats == NULL) {
        stats = &nothing;
    }
    career.atBats = stats->atBats;
    career.hits = stats->hits;
    career.outsPitched = stats->outsPitched;
    career.earnedRuns = stats->earnedRuns;
    drawNumber("Games", stats->games);
    drawRate("Batting average", careerStats_getAverage(&career), TRUE);
    drawNumber("Home runs", stats->homeRuns);
    drawNumber("Runs batted in", stats->runsBattedIn);
    drawRate("Earned run average", careerStats_getEarnedRunAverage(&career), FALSE);
    drawNumber("Strikeouts pitched", stats->strikeouts);
}

// A better card can be at its best somewhere else than the character usually is.
static void drawPositions(const Card* card) {
    char positions[CARD_POSITIONS_LENGTH];
    BOOL isNew = cardDraw_hasNewPositions(card);

    cardDraw_writePositions(card, positions);
    drawRow("Best position", positions, isNew ? &cardBetterText : &menuValueText);
    if (isNew) {
        Card normal;

        normal.number = card->number;
        normal.kind = CARD_NORMAL;
        cardDraw_writePositions(&normal, positions);
        drawRow("Usual position", positions, &menuValueText);
    }
}

static void drawOverview(const Card* card, int profile) {
    char lines[CARD_BOOST_LINES][CARD_BOOST_LENGTH];
    int count = cardDraw_writeBoost(card, lines);
    char text[40];
    int i;

    menuFrame_append(menuFrame_append(text, cardDraw_getTierName(card)), " card");
    openWindow(text, cardDraw_getStyleName(card),
               count + 2 + cardDraw_hasNewPositions(card) + (card->kind == CARD_NORMAL) + (profile != PROFILE_NONE ? CARD_FACTS + 1 : 0));
    for (i = 0; i < count; i++) {
        menuDraw_text(lines[i], NOTES_X + 24.0f, rowY, 11.0f, &menuSelectedText, MENU_TEXT_LEFT, NOTES_WIDTH - 48.0f);
        rowY += pitch;
    }
    if (card->kind == CARD_NORMAL) {
        cardDraw_writeStrengths(card, text);
        drawRow("Upgrades", text, &menuSelectedText);
    }
    drawPositions(card);
    cardDraw_writeOdds(card, text);
    drawRow("Odds", text, &menuValueText);
    if (profile != PROFILE_NONE) {
        drawNumber("Ultimate Team copies", ultimateTeam_getCopies(profile, card->number, (CARD_KIND)card->kind));
        drawCardStats(card, profile);
    }
}

// ---- All stats, with the names of the stat editor ----

typedef struct NumberRow {
    const char* name;
    int offset; // in StatTable
} NumberRow;

static const NumberRow numberRows[] = {
    { "Contact", OFFSET_OF(StatTable, SlapContactSize) },
    { "Charge Contact", OFFSET_OF(StatTable, ChargeContactSize) },
    { "Power", OFFSET_OF(StatTable, SlapHitPower) },
    { "Charge Power", OFFSET_OF(StatTable, ChargeHitPower) },
    { "Bunting", OFFSET_OF(StatTable, BuntingContactSize) },
    { "Pitch Speed", OFFSET_OF(StatTable, CurveBallSpeed) },
    { "Charge Speed", OFFSET_OF(StatTable, FastBallSpeed) },
    { "Curve", OFFSET_OF(StatTable, Curve) },
    { "Curve Control", OFFSET_OF(StatTable, curveControl) },
    { "Cursed Ball", OFFSET_OF(StatTable, cursedBall) },
    { "Speed", OFFSET_OF(StatTable, Speed) },
    { "Throwing Arm", OFFSET_OF(StatTable, ThrowingArm) },
    { "Weight", OFFSET_OF(StatTable, Weight) },
};

// The character's own number stands next to one that went up.
static void drawNumbers(const StatTable* own, const StatTable* stats) {
    int i;

    openWindow("All stats", "", ARRAY_COUNT(numberRows));
    for (i = 0; i < ARRAY_COUNT(numberRows); i++) {
        int before = ((const u8*)own)[numberRows[i].offset];
        int now = ((const u8*)stats)[numberRows[i].offset];
        char text[16];

        if (now > before) {
            menuFrame_writeNumber(menuFrame_append(text, "was "), before);
            menuDraw_text(text, NOTES_X + NOTES_WIDTH - 66.0f, rowY, 9.5f, &quietText, MENU_TEXT_RIGHT, 0.0f);
        }
        menuFrame_writeNumber(text, now);
        drawRow(numberRows[i].name, text, now > before ? &cardBetterText : &menuValueText);
    }
}

typedef struct PlayRow {
    const char* name;
    u32 play; // FIELDING_ABILITIES
} PlayRow;

static const PlayRow playRows[] = {
    { "Curved Hits", FIELDING_ABILITIES_SUPER_CURVE },    { "Laser Beam", FIELDING_ABILITIES_LASER },
    { "Quick Throw", FIELDING_ABILITIES_QUICK_THROW },    { "Super Catch", FIELDING_ABILITIES_SUPER_CATCH },
    { "Ball Dash", FIELDING_ABILITIES_BALL_DASH },        { "Super Jump", FIELDING_ABILITIES_SUPER_JUMP },
    { "Sliding Catch", FIELDING_ABILITIES_SLIDING_CATCH }, { "Wall Jump", FIELDING_ABILITIES_WALL_JUMP },
    { "Wall Climb", FIELDING_ABILITIES_CLAMBER },         { "Magical Catch", FIELDING_ABILITIES_MAGICAL_CATCH },
    { "Tongue Catch", FIELDING_ABILITIES_TONGUE_CATCH },  { "Suction Catch", FIELDING_ABILITIES_SUCTION },
    { "Body Check", FIELDING_ABILITIES_BODY_CHECK },
};

static void drawSkills(const StatTable* own, const StatTable* stats) {
    static const char* const heights[] = { "Level", "High", "Low" };
    static const char* const sides[] = { "Even", "Pull", "Push" };
    static const char* const swings[] = { "None", "Pop fly", "Grounder", "Line drive" };
    static const char* const pitches[] = { "None", "Breaking", "Fastball", "Change-up" };
    BOOL isCaptain = stats->CaptainStarHitPitch != CAPTAIN_STAR_TYPE_NONE;
    int rows = 6;
    int i;

    for (i = 0; i < ARRAY_COUNT(playRows); i++) {
        rows += (stats->FieldingStats & playRows[i].play) != 0;
    }
    openWindow("Skills", "", rows);
    drawRow("Bats", stats->BattingStance == BATTING_HAND_LEFT ? "Left" : "Right", &menuValueText);
    drawRow("Throws", stats->FieldingArm != 0 ? "Left" : "Right", &menuValueText);
    drawRow("Hit Height", heights[stats->HitTrajectoryHighLow], &menuValueText);
    drawRow("Hit Side", sides[stats->HitTrajectoryPushPull], &menuValueText);
    drawRow("Star Swing", isCaptain ? "Captain" : swings[stats->NonCaptainStarSwing],
            stats->NonCaptainStarSwing != own->NonCaptainStarSwing ? &cardBetterText : &menuValueText);
    drawRow("Star Pitch", isCaptain ? "Captain" : pitches[stats->NonCaptainStarPitch], &menuValueText);
    for (i = 0; i < ARRAY_COUNT(playRows); i++) {
        if (stats->FieldingStats & playRows[i].play) {
            BOOL isNew = !(own->FieldingStats & playRows[i].play);

            drawRow(playRows[i].name, isNew ? "New" : "Yes", isNew ? &cardBetterText : &menuValueText);
        }
    }
}

void cardLook_draw(const Card* card, int place, int profile, BOOL hasOtherHand, int frame) {
    static const FooterItem footer[] = { { FOOTER_ARROWS, "More stats" }, { FOOTER_B, "Back" } };
    Card normal;
    StatTable own;
    StatTable stats;
    CardPose pose;

    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, 0x02040CDC);
    // In the menus there is always the back to show. In a match the card comes in on its own.
    if (cardPictures_isReady() || cardPictures_getCard(place) != NULL) {
        cardDraw_glow(CARD_X, CARD_Y, 300.0f, COLOR_ALPHA(cardDraw_getColor(card), 110));
        cardDraw_setPose(&pose, CARD_X, CARD_Y, CARD_SIZE);
        cardDraw_card(card, place, &pose, frame, 255);
        cardDraw_sheen(&pose, (frame % 170) / 45.0f, 150);
    }
    if (page == 0) {
        drawOverview(card, profile);
    } else {
        normal.number = card->number;
        normal.kind = CARD_NORMAL;
        cardDraw_getStats(&normal, &own);
        cardDraw_getStats(card, &stats);
        stats.BattingStance ^= hasOtherHand;
        if (page == 1) {
            drawNumbers(&own, &stats);
        } else {
            drawSkills(&own, &stats);
        }
    }
    screenDraw_rect(0.0f, 412.0f, 640.0f, 36.0f, 0x0A0C12FF); // over the footer of the page behind
    menuFrame_drawFooter(footer, ARRAY_COUNT(footer));
}

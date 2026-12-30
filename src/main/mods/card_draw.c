#include "main/mods/card_draw.h"
#include "main/mods/character_names.h"
#include "main/mods/smart_random_teams.h"
#include "main/mods/card_ratings.h"
#include "main/mods/stat_bars.h"
#include "main/team_management/roster_data.h"
#include "math.h"
#include "string.h"
#include "main/mods/card_pictures.h"
#include "main/mods/menu_frame.h"

// Everything on a card and a wrapper is placed in these units, whatever its size on the screen.
#define CARD_WIDTH 300.0f
#define CARD_HEIGHT 420.0f
#define WRAPPER_HEIGHT 460.0f
#define EDGE 15.0f // around the art
#define ART_TOP 38.0f // where the outlines of all cards are straight
#define ART_BOTTOM 263.0f // above the name and the numbers

// Where the picture of the character is
#define FIGURE_LEFT 10.0f
#define FIGURE_TOP 6.0f
#define FIGURE_RIGHT 290.0f
#define FIGURE_BOTTOM 270.0f

#define SMALL_CARD 140.0f // up to this height it only has its overall rating and its mark
#define BASE_COLOR 0xFFD257FF
#define OUTLINE_COLOR 0x14161EFF
#define SHADE_COLOR 0x04060CD0

#define BAND_ROWS 3
#define BAND_SLANT 0.3f
#define FOIL_COLORS 6
#define FOIL_STEP 45
#define FOIL_BANDS 16
#define SHEEN_STEP 30.0f
#define TWINKLE_FRAMES 48

#define TEAR_PIXEL 29 // the row of the wrapper's picture where it tears
#define TEAR_Y 52.0f
#define TEAR_COLUMNS 11 // of 16 pixels
#define WRAPPER_PIXELS 176
#define WRAPPER_ROWS 256

#define OVERALL_X 56.0f // the middle of the big number

#define RAY_COUNT 16
#define MOST_POSITIONS_SHOWN 3
#define PITCHING_GAIN 0.5f // a better card lifts every pitching stat at once, which would make nearly everybody a pitcher

static const MenuTextStyle positionText = { 0xFFE7A6FF, 0xD98A22FF, FALSE, FALSE };
static const MenuTextStyle outlinedText = { 0xFFF0C8FF, 0xFFD27AFF, FALSE, TRUE };
static const MenuTextStyle quietText = { 0x9DB6CCFF, 0x86A0B8FF, FALSE, TRUE };

void cardDraw_setPose(CardPose* pose, f32 x, f32 y, f32 height) {
    pose->x = x;
    pose->y = y;
    pose->height = height;
    pose->turn = pose->tilt = 0.0f;
}

const char* cardDraw_getRarityName(CARD_RARITY rarity) {
    static const char* const names[] = { "Single", "Double", "Triple", "Home Run", "Grand Slam" };

    return names[rarity - CARD_SINGLE];
}

u32 cardDraw_getRarityColor(CARD_RARITY rarity) {
    static const u32 colors[] = { 0x9AA4B6FF, 0x4F9BD8FF, 0x3FBF83FF, 0xFFB545FF, 0xFFE07AFF };

    return colors[rarity - CARD_SINGLE];
}

const char* cardDraw_getKindName(CARD_KIND kind) {
    static const char* const names[CARD_KIND_COUNT] = { "Normal", "Foil", "In-Form", "All-Star", "Legend" };

    return names[kind];
}

u32 cardDraw_getKindColor(CARD_KIND kind) {
    static const u32 colors[CARD_KIND_COUNT] = { 0xC8D2E0FF, 0x9AE6FFFF, 0xFFC23AFF, 0x4A90FFFF, 0xFFF4D0FF };

    return colors[kind];
}

static const StatTable* getOwnStats(int character) {
    return &Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats;
}

const MenuTextStyle cardBetterText = { 0xD8FFB0FF, 0x6EE04AFF, FALSE, TRUE };

const char* cardDraw_getStyleName(const Card* card) {
    static const char* const names[CARD_STRENGTH_COUNT] = { "Slugger", "Hitter", "Ace", "Gold Glove", "Speedster" };
    CardBoost boost;

    cardBox_readBoost(getOwnStats(cardBox_getCharacter(card->number)), card, &boost);
    return names[boost.strengths[0]];
}

static const char* getPlayName(u32 play) {
    switch (play) {
    case FIELDING_ABILITIES_SUPER_CURVE:
        return "Curved Hits";
    case FIELDING_ABILITIES_LASER:
        return "Laser Beam";
    case FIELDING_ABILITIES_SUPER_CATCH:
        return "Super Catch";
    case FIELDING_ABILITIES_QUICK_THROW:
        return "Quick Throw";
    default:
        return "Ball Dash";
    }
}

static const char* const strengthNames[CARD_STRENGTH_COUNT] = { "Power", "Contact", "Pitching", "Arm", "Speed" };

// One line for all of the other strengths that go up by the same
static void writeOthers(const u8* strengths, int count, int amount, char* text) {
    int i;

    if (count == CARD_STRENGTH_COUNT - 2) {
        text = menuFrame_append(text, "The rest");
    } else {
        for (i = 0; i < count; i++) {
            text = menuFrame_append(menuFrame_append(text, i == 0 ? "" : " and "), strengthNames[strengths[i]]);
        }
    }
    menuFrame_writeNumber(menuFrame_append(text, " up "), amount);
}

int cardDraw_writeBoost(const Card* card, char lines[][CARD_BOOST_LENGTH]) {
    CardBoost boost;
    int count = 0;
    int i;
    int j;

    if (card->kind == CARD_NORMAL) {
        return 0;
    }
    cardBox_readBoost(getOwnStats(cardBox_getCharacter(card->number)), card, &boost);
    for (i = 0; i < 2; i++) {
        int strength = boost.strengths[i];

        if (boost.amounts[strength] != 0) {
            menuFrame_writeNumber(menuFrame_append(menuFrame_append(lines[count++], strengthNames[strength]), " up "),
                                  boost.amounts[strength]);
        }
        boost.amounts[strength] = 0;
    }
    for (i = 0; i < CARD_STRENGTH_COUNT; i++) {
        int amount = boost.amounts[i];
        u8 same[CARD_STRENGTH_COUNT];
        int sameCount = 0;

        if (amount == 0) {
            continue;
        }
        for (j = i; j < CARD_STRENGTH_COUNT; j++) {
            if (boost.amounts[j] == amount) {
                same[sameCount++] = j;
                boost.amounts[j] = 0;
            }
        }
        writeOthers(same, sameCount, amount, lines[count++]);
    }
    if (boost.plays[0] != 0) {
        menuFrame_append(menuFrame_append(lines[count++], "Learns "), getPlayName(boost.plays[0]));
    }
    if (boost.plays[1] != 0) {
        menuFrame_append(menuFrame_append(lines[count++], "And "), getPlayName(boost.plays[1]));
    }
    if (boost.starSwing != REGULAR_STAR_SWING_NONE) {
        strcpy(lines[count++], boost.starSwing == REGULAR_STAR_SWING_POPFLY ? "Pop fly star swing" : "Line drive star swing");
    }
    return count;
}

void cardDraw_writeStrengths(const Card* card, char* text) {
    CardBoost boost;

    cardBox_readBoost(getOwnStats(cardBox_getCharacter(card->number)), card, &boost);
    text = menuFrame_append(menuFrame_append(text, strengthNames[boost.strengths[0]]), " and ");
    menuFrame_append(text, strengthNames[boost.strengths[1]]);
}

void cardDraw_writeOdds(const Card* card, char* text) {
    menuFrame_append(menuFrame_writeNumber(menuFrame_append(text, "1 in "), cardBox_getOdds(card)), " packs");
}

void cardDraw_writeBonus(const Card* card, char* text) {
    char lines[CARD_BOOST_LINES][CARD_BOOST_LENGTH];
    int count = cardDraw_writeBoost(card, lines);
    int i;

    text[0] = '\0';
    for (i = 0; i < count; i++) {
        if (i > 0) {
            text = menuFrame_append(text, ", ");
            lines[i][0] += 'a' - 'A';
        }
        text = menuFrame_append(text, lines[i]);
    }
}

void cardDraw_getStats(const Card* card, StatTable* stats) {
    *stats = *getOwnStats(cardBox_getCharacter(card->number));
    cardBox_addBoost(stats, card);
}

// ---- Shapes on something that is turned ----

// A point of a card, from its top left corner. fullHeight is the height of the thing in units.
static void place(const CardPose* pose, f32 fullHeight, f32 u, f32 v, Vec* point) {
    f32 scale = pose->height / fullHeight;
    f32 x = (u - 0.5f * CARD_WIDTH) * scale;
    f32 y = (v - 0.5f * fullHeight) * scale;
    f32 across = x * cos(pose->turn);
    f32 tiltSin = sin(pose->tilt);
    f32 tiltCos = cos(pose->tilt);

    point->x = pose->x + across * tiltCos - y * tiltSin;
    point->y = pose->y + across * tiltSin + y * tiltCos;
    point->z = x * sin(pose->turn);
}

static void setColors(u32* colors, u32 rgba) {
    colors[0] = colors[1] = colors[2] = colors[3] = rgba;
}

static void drawBox(const CardPose* pose, f32 left, f32 top, f32 right, f32 bottom, u32 rgba) {
    Vec points[4];
    u32 colors[4];

    place(pose, CARD_HEIGHT, left, top, &points[0]);
    place(pose, CARD_HEIGHT, left, bottom, &points[1]);
    place(pose, CARD_HEIGHT, right, bottom, &points[2]);
    place(pose, CARD_HEIGHT, right, top, &points[3]);
    setColors(colors, rgba);
    screenDraw_shape(points, colors, NULL);
}

static void drawPart(const CardPose* pose, f32 fullHeight, f32 left, f32 top, f32 right, f32 bottom, const SpriteTexObj* texture) {
    Vec points[4];
    u32 colors[4];

    place(pose, fullHeight, left, top, &points[0]);
    place(pose, fullHeight, left, bottom, &points[1]);
    place(pose, fullHeight, right, bottom, &points[2]);
    place(pose, fullHeight, right, top, &points[3]);
    setColors(colors, COLOR_WHITE);
    screenDraw_shape(points, colors, texture);
}

static void drawWhole(const CardPose* pose, f32 fullHeight, const SpriteTexObj* texture) {
    drawPart(pose, fullHeight, 0.0f, 0.0f, CARD_WIDTH, fullHeight, texture);
}

static f32 clampToArt(f32 u) {
    if (u < EDGE) {
        return EDGE;
    }
    return u > CARD_WIDTH - EDGE ? CARD_WIDTH - EDGE : u;
}

// Slanted bands over the art that blend from each color to the next.
static void drawBands(const CardPose* pose, f32 start, f32 step, const u32* colors, int count) {
    f32 height = (ART_BOTTOM - ART_TOP) / BAND_ROWS;
    int row;
    int i;

    for (row = 0; row < BAND_ROWS; row++) {
        f32 top = ART_TOP + height * row;
        f32 topStart = start - BAND_SLANT * top;
        f32 bottomStart = topStart - BAND_SLANT * height;

        for (i = 0; i < count - 1; i++) {
            f32 left = i * step;
            f32 right = left + step;
            Vec points[4];
            u32 corners[4];

            if (topStart + right <= EDGE || bottomStart + left >= CARD_WIDTH - EDGE) {
                continue;
            }
            place(pose, CARD_HEIGHT, clampToArt(topStart + left), top, &points[0]);
            place(pose, CARD_HEIGHT, clampToArt(bottomStart + left), top + height, &points[1]);
            place(pose, CARD_HEIGHT, clampToArt(bottomStart + right), top + height, &points[2]);
            place(pose, CARD_HEIGHT, clampToArt(topStart + right), top, &points[3]);
            corners[0] = corners[1] = colors[i];
            corners[2] = corners[3] = colors[i + 1];
            if (row == 0) {
                // The outlines differ further up, so the bands fade in.
                corners[0] = COLOR_ALPHA(corners[0], 0);
                corners[3] = COLOR_ALPHA(corners[3], 0);
            }
            screenDraw_shape(points, corners, NULL);
        }
    }
}

static void drawFoil(const CardPose* pose, int frame) {
    static const u32 rainbow[FOIL_COLORS] = { 0xFF6E9650, 0xFFE07848, 0x78FFA050, 0x6EE6FF48, 0x8C82FF50, 0xFFFFFF48 };
    u32 colors[FOIL_BANDS];
    int i;

    for (i = 0; i < FOIL_BANDS; i++) {
        colors[i] = rainbow[i % FOIL_COLORS];
    }
    // They move until every color is where the same one was before.
    drawBands(pose, EDGE - frame % (FOIL_COLORS * FOIL_STEP), FOIL_STEP, colors, FOIL_BANDS);
}

// A thin star ray across a point
static void drawRay(const CardPose* pose, f32 u, f32 v, f32 across, f32 down) {
    Vec points[4];
    u32 colors[4];

    place(pose, CARD_HEIGHT, u - across, v, &points[0]);
    place(pose, CARD_HEIGHT, u, v + down, &points[1]);
    place(pose, CARD_HEIGHT, u + across, v, &points[2]);
    place(pose, CARD_HEIGHT, u, v - down, &points[3]);
    setColors(colors, 0xFFFFF0F0);
    screenDraw_shape(points, colors, NULL);
}

// The slow light over the art of the very rare kinds
static void drawLights(const CardPose* pose, CARD_KIND kind, int frame) {
    static const u32 lights[CARD_KIND_COUNT][FOIL_COLORS] = {
        { 0 },
        { 0 },
        { 0xFFD25000, 0xFFD25000, 0xFFE9A058, 0xFFD25000, 0xFFD25000, 0xFFD25000 },
        { 0xFFFFFF00, 0xFFFFFF50, 0xFFFFFF00, 0xFFFFFF38, 0xFFFFFF00, 0xFFFFFF00 },
        { 0xFFA0D040, 0xFFF0A048, 0xA0FFD040, 0xA0C8FF48, 0xE0A0FF40, 0xFFFFFF60 },
    };
    u32 colors[FOIL_BANDS];
    int i;

    for (i = 0; i < FOIL_BANDS; i++) {
        colors[i] = lights[kind][i % FOIL_COLORS];
    }
    drawBands(pose, EDGE - frame % (FOIL_COLORS * FOIL_STEP), FOIL_STEP, colors, FOIL_BANDS);
}

// Bright stars that come and go along the frame of the very rare kinds
static void drawTwinkles(const CardPose* pose, CARD_KIND kind, int frame) {
    static const s16 spots[][2] = { { 26, 60 }, { 270, 92 }, { 150, 14 }, { 276, 250 }, { 24, 214 }, { 236, 34 }, { 64, 30 }, { 150, 404 } };
    int count = kind == CARD_LEGEND ? 8 : kind == CARD_ALL_STAR ? 6 : 4;
    int i;

    for (i = 0; i < count; i++) {
        f32 way = ((frame + i * TWINKLE_FRAMES * 5 / 8) % (TWINKLE_FRAMES * 2)) / (f32)TWINKLE_FRAMES;

        if (way < 1.0f) {
            f32 reach = 20.0f * sin(PI * way);

            drawRay(pose, spots[i][0], spots[i][1], reach, 0.13f * reach);
            drawRay(pose, spots[i][0], spots[i][1], 0.13f * reach, reach);
        }
    }
}

void cardDraw_sheen(const CardPose* pose, f32 progress, int alpha) {
    u32 colors[5];

    if (progress <= 0.0f || progress >= 1.0f) {
        return;
    }
    colors[0] = 0xFF78A000;
    colors[1] = COLOR_ALPHA(0xFFA0C000, alpha / 2);
    colors[2] = COLOR_ALPHA(0xFFFFE600, alpha);
    colors[3] = COLOR_ALPHA(0x8CC8FF00, alpha / 2);
    colors[4] = 0x5ABEFF00;
    drawBands(pose, -4.0f * SHEEN_STEP + progress * (CARD_WIDTH + 4.0f * SHEEN_STEP + BAND_SLANT * CARD_HEIGHT), SHEEN_STEP, colors,
              ARRAY_COUNT(colors));
}

// ---- What is on a card ----

// A square that stands on its corner. reach is half of its height.
static void drawBase(const CardPose* pose, f32 u, f32 v, f32 reach, u32 rgba) {
    Vec points[4];
    u32 colors[4];

    place(pose, CARD_HEIGHT, u - reach, v, &points[0]);
    place(pose, CARD_HEIGHT, u, v + reach, &points[1]);
    place(pose, CARD_HEIGHT, u + reach, v, &points[2]);
    place(pose, CARD_HEIGHT, u, v - reach, &points[3]);
    setColors(colors, rgba);
    screenDraw_shape(points, colors, NULL);
}

// First base, second, third and home, each `size` from the middle
static void drawBases(const CardPose* pose, f32 u, f32 v, f32 size, int bases) {
    static const s8 sides[4][2] = { { 1, 0 }, { 0, -1 }, { -1, 0 }, { 0, 1 } };
    int i;

    for (i = 0; i < 4; i++) {
        f32 baseU = u + sides[i][0] * size;
        f32 baseV = v + sides[i][1] * size;

        drawBase(pose, baseU, baseV, 0.78f * size, OUTLINE_COLOR);
        drawBase(pose, baseU, baseV, 0.62f * size, i < bases ? BASE_COLOR : 0x3C4250FF);
    }
}

void cardDraw_mark(f32 x, f32 y, f32 size, int bases) {
    CardPose pose;

    // One unit is one pixel.
    cardDraw_setPose(&pose, x, y, CARD_HEIGHT);
    drawBases(&pose, 0.5f * CARD_WIDTH, 0.5f * CARD_HEIGHT, size, bases);
}

static int getBases(const Card* card) {
    CARD_RARITY rarity = cardBox_getRarity(card->number);

    return rarity == CARD_GRAND_SLAM ? 4 : rarity;
}

#define NEAR_BEST 3 // how far below its best position a character may be to play another one without any upgrades

static int findBest(const u8* ratings) {
    int best = 0;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ratings[i] > best) {
            best = ratings[i];
        }
    }
    return best;
}

// Whether a card is good enough to play the position that it is made for. From In-Form on, all are.
static BOOL playsOwnPosition(const Card* card) {
    const u8* usual = mods_getPositionRatings(cardBox_getCharacter(card->number));

    return card->kind >= CARD_IN_FORM || usual[cardBox_getPosition(card->number)] + NEAR_BEST >= findBest(usual);
}

// The guides rate the characters as they are. To that comes what the card made better for the position. The card's own
// position is as good as its best one. Only pitchers have to earn it, because they decide the most.
void cardDraw_ratePositions(const Card* card, u8* ratings) {
    int character = cardBox_getCharacter(card->number);
    const StatTable* own = getOwnStats(character);
    const u8* usual = mods_getPositionRatings(character);
    int position = cardBox_getPosition(card->number);
    StatTable stats;
    int i;

    cardDraw_getStats(card, &stats);
    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        f32 gain = statBars_ratePosition(&stats, i) - statBars_ratePosition(own, i);

        if (i == FIELDING_POSITION_PITCHER && i != position) {
            gain *= PITCHING_GAIN;
        }
        ratings[i] = usual[i] + (int)(gain + 0.5f);
    }
    if (position != FIELDING_POSITION_PITCHER && playsOwnPosition(card)) {
        ratings[position] = findBest(ratings);
    }
}

// The best ones, and first of all the one that the card is made for
void cardDraw_writePositions(const Card* card, char* text) {
    int own = cardBox_getPosition(card->number);
    u8 ratings[PLAYERS_PER_TEAM];
    int shown = 0;
    int best;
    int wanted;
    int i;

    cardDraw_ratePositions(card, ratings);
    best = findBest(ratings);
    text[0] = '\0';
    if (playsOwnPosition(card)) {
        text = menuFrame_append(text, positionNames[own]);
        ratings[own] = 0;
        shown++;
    }
    for (wanted = best; wanted >= best - 1; wanted--) {
        for (i = 0; i < PLAYERS_PER_TEAM && shown < MOST_POSITIONS_SHOWN; i++) {
            if (ratings[i] == wanted) {
                if (shown++ != 0) {
                    text = menuFrame_append(text, " ");
                }
                text = menuFrame_append(text, positionNames[i]);
            }
        }
    }
}

BOOL cardDraw_hasNewPositions(const Card* card) {
    char usual[CARD_POSITIONS_LENGTH];
    char positions[CARD_POSITIONS_LENGTH];
    Card normal;

    normal.number = card->number;
    normal.kind = CARD_NORMAL;
    cardDraw_writePositions(&normal, usual);
    cardDraw_writePositions(card, positions);
    return strcmp(usual, positions) != 0;
}

// The big number: on the left, clear of the character, or on a small card where the name and the ratings would be.
static void drawOverall(const Card* card, const CardPose* pose, int overall) {
    static const MenuTextStyle overallText = { 0xFFFFFFFF, 0xFFDC82FF, FALSE, TRUE };
    f32 scale = pose->height / CARD_HEIGHT;
    f32 top = pose->y - 0.5f * pose->height;
    char number[4];

    menuFrame_writeNumber(number, overall);
    if (pose->height <= SMALL_CARD) {
        menuDraw_text(number, pose->x, top + 308.0f * scale, 58.0f * scale, &overallText, MENU_TEXT_CENTER, 0.0f);
    } else {
        menuDraw_text(number, pose->x + (OVERALL_X - 0.5f * CARD_WIDTH) * scale, top + 66.0f * scale, 36.0f * scale, &overallText,
                      MENU_TEXT_CENTER, 0.0f);
    }
}

// Green if it went up, with an arrow if it is one of the two that the card builds on most.
static void drawRating(const char* name, int value, BOOL isBetter, BOOL hasArrow, f32 x, f32 y, f32 scale) {
    static const MenuTextStyle numberText = { 0xFFFFFFFF, 0xE4E8F0FF, FALSE, TRUE };
    char number[4];

    menuFrame_writeNumber(number, value);
    menuDraw_text(number, x + 34.0f * scale, y, 17.0f * scale, isBetter ? &cardBetterText : &numberText, MENU_TEXT_RIGHT, 0.0f);
    menuDraw_text(name, x + 44.0f * scale, y, 13.0f * scale, &quietText, MENU_TEXT_LEFT, 0.0f);
    if (hasArrow) {
        // An arrow up
        Vec2f points[4];

        points[0].x = x + 99.0f * scale;
        points[1].x = points[2].x = x + 106.0f * scale;
        points[3].x = x + 92.0f * scale;
        points[0].y = y - 6.0f * scale;
        points[1].y = points[2].y = points[3].y = y + 6.0f * scale;
        screenDraw_quad(points, 0x7CEB55FF);
    }
}

static void drawDetails(const Card* card, const CardPose* pose, const CardRatings* ratings, int alpha) {
    int character = cardBox_getCharacter(card->number);
    f32 scale = pose->height / CARD_HEIGHT;
    f32 left = pose->x - 0.5f * CARD_WIDTH * scale;
    f32 top = pose->y - 0.5f * pose->height;
    char positions[CARD_POSITIONS_LENGTH];
    CardBoost boost;
    CardRatings own;
    int i;

    screenDraw_setAlpha(alpha);
    cardRatings_get(getOwnStats(character), &own);
    cardBox_readBoost(getOwnStats(character), card, &boost);
    menuDraw_text(characterNames[character], pose->x, top + 282.0f * scale, 18.0f * scale, &menuValueText, MENU_TEXT_CENTER, 236.0f * scale);
    // Batting and pitching on the left, fielding on the right
    for (i = 0; i < CARD_RATING_COUNT; i++) {
        static const u8 strengths[CARD_RATING_COUNT] = {
            STRENGTH_POWER, STRENGTH_CONTACT, STRENGTH_PITCHING, STRENGTH_GLOVE, STRENGTH_GLOVE, STRENGTH_SPEED,
        };
        BOOL isBetter = ratings->values[i] > own.values[i];
        BOOL isStrength = strengths[i] == boost.strengths[0] || strengths[i] == boost.strengths[1];

        drawRating(cardRatingNames[i], ratings->values[i], isBetter, isBetter && isStrength, left + (i < 3 ? 36.0f : 158.0f) * scale,
                   top + (314.0f + 22.0f * (i % 3)) * scale, scale);
    }
    cardDraw_writePositions(card, positions);
    menuDraw_text(positions, left + OVERALL_X * scale, top + 97.0f * scale, 13.0f * scale,
                  cardDraw_hasNewPositions(card) ? &cardBetterText : &outlinedText, MENU_TEXT_CENTER, 62.0f * scale);
    if (card->kind != CARD_NORMAL) {
        const char* style = cardDraw_getStyleName(card);
        f32 width = menuDraw_textWidth(style, 11.0f * scale, &positionText) + 18.0f * scale;

        menuDraw_text(cardDraw_getKindName((CARD_KIND)card->kind), pose->x, top + 382.0f * scale, 12.0f * scale, &positionText,
                      MENU_TEXT_CENTER, 0.0f);
        screenDraw_rect(left + 20.0f * scale, top + 240.0f * scale, width, 21.0f * scale, SHADE_COLOR);
        menuDraw_text(style, left + 20.0f * scale + 0.5f * width, top + 250.5f * scale, 11.0f * scale, &menuValueText, MENU_TEXT_CENTER, 0.0f);
    }
    screenDraw_setAlpha(255);
}

CARD_BASE cardDraw_getBase(const Card* card) {
    if (card->kind >= CARD_IN_FORM) {
        return (CARD_BASE)(CARD_BASE_IN_FORM + card->kind - CARD_IN_FORM);
    }
    return (CARD_BASE)(CARD_BASE_SINGLE + cardBox_getRarity(card->number) - CARD_SINGLE);
}

static void drawShadow(const CardPose* pose) {
    f32 width = pose->height * (CARD_WIDTH / CARD_HEIGHT) * fabs(cos(pose->turn));
    Vec points[4];
    u32 colors[4];

    points[0].x = points[1].x = pose->x - 0.75f * width;
    points[2].x = points[3].x = pose->x + 0.75f * width;
    points[0].y = points[3].y = pose->y - 0.68f * pose->height;
    points[1].y = points[2].y = pose->y + 0.76f * pose->height;
    points[0].z = points[1].z = points[2].z = points[3].z = 0.0f;
    setColors(colors, 0x000000C0);
    screenDraw_shape(points, colors, cardPictures_getGlow());
}

void cardDraw_card(const Card* card, int cardPlace, const CardPose* pose, int frame, int details) {
    const SpriteTexObj* front = cardPictures_getCard(cardPlace);
    BOOL isSmall = pose->height <= SMALL_CARD;

    if (!isSmall) {
        drawShadow(pose);
    }
    if (cos(pose->turn) < 0.0 || front == NULL) {
        drawWhole(pose, CARD_HEIGHT, cardPictures_getBack());
        return;
    }
    drawWhole(pose, CARD_HEIGHT, cardPictures_getBase(cardDraw_getBase(card)));
    drawPart(pose, CARD_HEIGHT, FIGURE_LEFT, FIGURE_TOP, FIGURE_RIGHT, FIGURE_BOTTOM, front);
    if (card->kind == CARD_FOIL) {
        drawFoil(pose, frame);
    } else if (card->kind != CARD_NORMAL) {
        drawLights(pose, (CARD_KIND)card->kind, frame);
        drawTwinkles(pose, (CARD_KIND)card->kind, frame);
    }
    if (isSmall) {
        drawBases(pose, 62.0f, 72.0f, 16.0f, getBases(card));
    } else {
        drawBases(pose, OVERALL_X, 130.0f, 11.0f, getBases(card));
    }
    // Letters can't turn, so they are only there while the card faces the players.
    if (details > 0 || (isSmall && pose->turn == 0.0f && pose->tilt == 0.0f)) {
        StatTable stats;
        CardRatings ratings;

        cardDraw_getStats(card, &stats);
        cardRatings_get(&stats, &ratings);
        screenDraw_setAlpha(isSmall ? 255 : details);
        drawOverall(card, pose, cardBox_rate(card, &stats));
        if (details > 0) {
            drawDetails(card, pose, &ratings, details);
        }
        screenDraw_setAlpha(255);
    }
}

// ---- Wrappers ----

static void drawTornTop(const CardPose* pose, const SpriteTexObj* texture, f32 torn) {
    f32 away = torn > 1.0f ? torn - 1.0f : 0.0f;
    u32 colors[4];
    int i;

    setColors(colors, COLOR_ALPHA(COLOR_WHITE, (int)(255.0f * (1.0f - away))));
    for (i = 0; i < TEAR_COLUMNS; i++) {
        PicturePart part;
        Vec points[4];
        int side;

        part.left = i * WRAPPER_PIXELS / TEAR_COLUMNS;
        part.right = (i + 1) * WRAPPER_PIXELS / TEAR_COLUMNS;
        part.top = 0;
        part.bottom = TEAR_PIXEL;
        for (side = 0; side < 2; side++) {
            f32 across = (f32)(i + side) / TEAR_COLUMNS;
            f32 lift = 4.0f * (1.25f * torn - across);
            f32 u = CARD_WIDTH * across + 180.0f * away;
            f32 up;

            lift = lift < 0.0f ? 0.0f : lift > 1.0f ? 1.0f : lift;
            up = lift * 34.0f * (1.0f - 0.4f * across) + 260.0f * away;
            place(pose, WRAPPER_HEIGHT, u, -up, &points[side == 0 ? 0 : 3]);
            place(pose, WRAPPER_HEIGHT, u, TEAR_Y - up, &points[side == 0 ? 1 : 2]);
        }
        screenDraw_shapePart(points, colors, texture, &part);
    }
}

// The light that comes out where it is open
static void drawTearLight(const CardPose* pose, f32 torn, u32 light) {
    f32 open = torn > 1.0f ? 1.0f : torn;
    Vec points[4];
    u32 colors[4];

    place(pose, WRAPPER_HEIGHT, -40.0f, -150.0f, &points[0]);
    place(pose, WRAPPER_HEIGHT, 6.0f, TEAR_Y + 4.0f, &points[1]);
    place(pose, WRAPPER_HEIGHT, 6.0f + (CARD_WIDTH - 12.0f) * open, TEAR_Y + 4.0f, &points[2]);
    place(pose, WRAPPER_HEIGHT, CARD_WIDTH * open + 50.0f, -150.0f, &points[3]);
    colors[0] = colors[3] = COLOR_ALPHA(light, 0);
    colors[1] = colors[2] = COLOR_ALPHA(light, 230);
    screenDraw_shape(points, colors, NULL);
}

void cardDraw_wrapper(int index, const CardPose* pose, f32 torn, u32 light, const char* name) {
    const SpriteTexObj* texture = cardPictures_getWrapper(index);
    PicturePart part;
    Vec points[4];
    u32 colors[4];

    if (texture == NULL) {
        return;
    }
    drawShadow(pose);
    if (torn <= 0.0f) {
        drawWhole(pose, WRAPPER_HEIGHT, texture);
    } else {
        part.left = 0;
        part.right = WRAPPER_PIXELS;
        part.top = TEAR_PIXEL;
        part.bottom = WRAPPER_ROWS;
        place(pose, WRAPPER_HEIGHT, 0.0f, TEAR_Y, &points[0]);
        place(pose, WRAPPER_HEIGHT, 0.0f, WRAPPER_HEIGHT, &points[1]);
        place(pose, WRAPPER_HEIGHT, CARD_WIDTH, WRAPPER_HEIGHT, &points[2]);
        place(pose, WRAPPER_HEIGHT, CARD_WIDTH, TEAR_Y, &points[3]);
        setColors(colors, COLOR_WHITE);
        screenDraw_shapePart(points, colors, texture, &part);
    }
    if (pose->tilt == 0.0f) {
        static const MenuTextStyle titleText = { 0xFFFFFFFF, 0xECD9A4FF, TRUE, TRUE };
        f32 scale = pose->height / WRAPPER_HEIGHT;
        f32 top = pose->y - 0.5f * pose->height;

        menuDraw_text(name, pose->x, top + 367.0f * scale, 18.0f * scale, &titleText, MENU_TEXT_CENTER, 270.0f * scale);
        menuDraw_text("5 CARDS", pose->x, top + 391.0f * scale, 11.0f * scale, &positionText, MENU_TEXT_CENTER, 0.0f);
    }
    if (torn > 0.0f) {
        drawTearLight(pose, torn, light);
        drawTornTop(pose, texture, torn);
    }
}

// ---- Light ----

void cardDraw_glow(f32 x, f32 y, f32 radius, u32 rgba) {
    Vec points[4];
    u32 colors[4];

    points[0].x = points[1].x = x - radius;
    points[2].x = points[3].x = x + radius;
    points[0].y = points[3].y = y - radius;
    points[1].y = points[2].y = y + radius;
    points[0].z = points[1].z = points[2].z = points[3].z = 0.0f;
    setColors(colors, rgba);
    screenDraw_shape(points, colors, cardPictures_getGlow());
}

void cardDraw_rays(f32 x, f32 y, f32 length, f32 angle, u32 rgba) {
    int alpha = rgba & 0xFF;
    int i;

    for (i = 0; i < RAY_COUNT; i++) {
        f32 middle = angle + 2.0f * PI / RAY_COUNT * i;
        f32 width = 0.05f + 0.025f * (i % 3);
        f32 first = middle - width;
        f32 last = middle + width;
        Vec points[4];
        u32 colors[4];

        points[0].x = points[3].x = x;
        points[0].y = points[3].y = y;
        points[1].x = x + length * cos(first);
        points[1].y = y + length * sin(first);
        points[2].x = x + length * cos(last);
        points[2].y = y + length * sin(last);
        points[0].z = points[1].z = points[2].z = points[3].z = 0.0f;
        colors[0] = colors[3] = COLOR_ALPHA(rgba, i % 2 != 0 ? alpha / 2 : alpha);
        colors[1] = colors[2] = COLOR_ALPHA(rgba, 0);
        screenDraw_shape(points, colors, NULL);
    }
}

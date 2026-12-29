#include "menus/mods_menu/card_draw.h"
#include "main/mods/character_names.h"
#include "main/mods/smart_random_teams.h"
#include "main/mods/stat_bars.h"
#include "main/team_management/roster_data.h"
#include "math.h"
#include "menus/mods_menu/card_pictures.h"
#include "main/mods/menu_frame.h"

// Everything on a card and a wrapper is placed in these units, whatever its size on the screen.
#define CARD_WIDTH 300.0f
#define CARD_HEIGHT 420.0f
#define WRAPPER_HEIGHT 460.0f
#define EDGE 15.0f // around the art

#define SMALL_CARD 140.0f // up to this height only a large mark is on it
#define BASE_COLOR 0xFFD257FF
#define OUTLINE_COLOR 0x14161EFF
#define SHADE_COLOR 0x04060CD0

#define BAND_ROWS 3
#define BAND_SLANT 0.3f
#define FOIL_COLORS 6
#define FOIL_STEP 45
#define FOIL_BANDS 16
#define SHEEN_STEP 30.0f
#define LEGEND_FRAMES 60 // until the frame of a legend has its next color

#define TEAR_PIXEL 29 // the row of the wrapper's picture where it tears
#define TEAR_Y 52.0f
#define TEAR_COLUMNS 11 // of 16 pixels
#define WRAPPER_PIXELS 176
#define WRAPPER_ROWS 256

#define RAY_COUNT 16
#define MOST_POSITIONS_SHOWN 3

static const MenuTextStyle positionText = { 0xFFE7A6FF, 0xD98A22FF, FALSE, FALSE };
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

void cardDraw_writeBonus(CARD_KIND kind, char* text) {
    menuFrame_writeNumber(menuFrame_append(menuFrame_append(text, cardDraw_getKindName(kind)), " card, stats up by "), cardBox_getBonus(kind));
}

void cardDraw_getStats(const Card* card, StatTable* stats) {
    int character = cardBox_getCharacter(card->number);

    *stats = Static_Stats_Tables.characterStats[character / CHAR_STATS_PER_ROW][character % CHAR_STATS_PER_ROW].stats;
    cardBox_addBonus(stats, (CARD_KIND)card->kind);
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

static void drawWhole(const CardPose* pose, f32 fullHeight, const SpriteTexObj* texture) {
    Vec points[4];
    u32 colors[4];

    place(pose, fullHeight, 0.0f, 0.0f, &points[0]);
    place(pose, fullHeight, 0.0f, fullHeight, &points[1]);
    place(pose, fullHeight, CARD_WIDTH, fullHeight, &points[2]);
    place(pose, fullHeight, CARD_WIDTH, 0.0f, &points[3]);
    setColors(colors, COLOR_WHITE);
    screenDraw_shape(points, colors, texture);
}

static f32 clampToArt(f32 u) {
    if (u < EDGE) {
        return EDGE;
    }
    return u > CARD_WIDTH - EDGE ? CARD_WIDTH - EDGE : u;
}

// Slanted bands over the art that blend from each color to the next.
static void drawBands(const CardPose* pose, f32 start, f32 step, const u32* colors, int count) {
    f32 height = (CARD_HEIGHT - 2.0f * EDGE) / BAND_ROWS;
    int row;
    int i;

    for (row = 0; row < BAND_ROWS; row++) {
        f32 top = EDGE + height * row;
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

static u32 blendColors(u32 from, u32 to, f32 amount) {
    u32 blended = 0xFF;
    int shift;

    for (shift = 8; shift < 32; shift += 8) {
        int first = from >> shift & 0xFF;
        int last = to >> shift & 0xFF;

        blended |= (u32)(first + (int)((last - first) * amount)) << shift;
    }
    return blended;
}

// The very rare kinds have a frame and a corner in their own colors, and a slow light over the art.
static void drawSpecial(const CardPose* pose, CARD_KIND kind, int frame) {
    static const u32 lights[CARD_KIND_COUNT][FOIL_COLORS] = {
        { 0 },
        { 0 },
        { 0x14100060, 0xFFC03A20, 0xFFE9A060, 0xFFC03A20, 0x14100060, 0x14100060 },
        { 0x2458FF48, 0x2458FF20, 0xFFFFFF50, 0xFF304820, 0xFF304848, 0xFFFFFF28 },
        { 0xFFF4C050, 0xFF9AD048, 0xA0C8FF50, 0xA8FFC848, 0xFFF4A050, 0xFFFFFF60 },
    };
    static const u32 legendColors[] = { 0xFFF2B8FF, 0xFFA6D2FF, 0xA9C4FFFF, 0xA6F5D0FF };
    int step = frame / LEGEND_FRAMES % ARRAY_COUNT(legendColors);
    u32 color = kind == CARD_LEGEND ? blendColors(legendColors[step], legendColors[(step + 1) % ARRAY_COUNT(legendColors)],
                                               frame % LEGEND_FRAMES / (f32)LEGEND_FRAMES) : cardDraw_getKindColor(kind);
    u32 inner = kind == CARD_IN_FORM ? 0x120E04FF : kind == CARD_ALL_STAR ? 0xE8323CFF : 0xD8A030FF;
    u32 colors[FOIL_BANDS];
    Vec points[4];
    u32 corners[4];
    int i;

    for (i = 0; i < FOIL_BANDS; i++) {
        colors[i] = lights[kind][i % FOIL_COLORS];
    }
    drawBands(pose, EDGE - frame % (FOIL_COLORS * FOIL_STEP), FOIL_STEP, colors, FOIL_BANDS);
    for (i = 0; i < 2; i++) {
        f32 near = i == 0 ? 6.0f : 17.0f;
        f32 far = i == 0 ? 17.0f : 23.0f;
        u32 side = i == 0 ? color : inner;

        drawBox(pose, near, near, CARD_WIDTH - near, far, side);
        drawBox(pose, near, CARD_HEIGHT - far, CARD_WIDTH - near, CARD_HEIGHT - near, side);
        drawBox(pose, near, far, far, CARD_HEIGHT - far, side);
        drawBox(pose, CARD_WIDTH - far, far, CARD_WIDTH - near, CARD_HEIGHT - far, side);
    }
    for (i = 0; i < 2; i++) {
        f32 reach = i == 0 ? 112.0f : 98.0f;

        place(pose, CARD_HEIGHT, CARD_WIDTH - 6.0f - reach, 6.0f, &points[0]);
        place(pose, CARD_HEIGHT, CARD_WIDTH - 6.0f, 6.0f + reach, &points[1]);
        place(pose, CARD_HEIGHT, CARD_WIDTH - 6.0f, 6.0f, &points[2]);
        points[3] = points[2];
        setColors(corners, i == 0 ? inner : color);
        screenDraw_shape(points, corners, NULL);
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

void cardDraw_writePositions(int character, char* text) {
    const u8* ratings = mods_getPositionRatings(character);
    int shown = 0;
    int best = 0;
    int wanted;
    int i;

    for (i = 0; i < PLAYERS_PER_TEAM; i++) {
        if (ratings[i] > best) {
            best = ratings[i];
        }
    }
    text[0] = '\0';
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

static void drawBar(const char* name, int value, f32 x, f32 y, f32 scale) {
    char number[4];
    u32 color = value >= 8 ? 0xF59A2CFF : 0xC4CCD8FF;

    menuFrame_writeNumber(number, value);
    menuDraw_text(name, x, y, 10.5f * scale, &quietText, MENU_TEXT_LEFT, 0.0f);
    menuDraw_text(number, x + 58.0f * scale, y, 12.0f * scale, value >= 8 ? &positionText : &menuValueText, MENU_TEXT_RIGHT, 0.0f);
    screenDraw_rect(x, y + 14.0f * scale, 58.0f * scale, 9.0f * scale, OUTLINE_COLOR);
    screenDraw_rect(x + scale, y + 15.0f * scale, 5.6f * value * scale, 7.0f * scale, color);
}

static void drawDetails(const Card* card, const CardPose* pose, int alpha) {
    int character = cardBox_getCharacter(card->number);
    f32 scale = pose->height / CARD_HEIGHT;
    f32 left = pose->x - 0.5f * CARD_WIDTH * scale;
    f32 top = pose->y - 0.5f * pose->height;
    f32 textLeft = left + 26.0f * scale;
    f32 barsY = top + 362.0f * scale;
    char positions[CARD_POSITIONS_LENGTH];
    StatTable stats;
    StatBars bars;

    screenDraw_setAlpha(alpha);
    screenDraw_rect(left + EDGE * scale, top + 308.0f * scale, (CARD_WIDTH - 2.0f * EDGE) * scale, 97.0f * scale, SHADE_COLOR);
    screenDraw_rect(left + EDGE * scale, top + 306.0f * scale, (CARD_WIDTH - 2.0f * EDGE) * scale, 3.0f * scale,
                    cardDraw_getRarityColor(cardBox_getRarity(card->number)));
    cardDraw_writePositions(character, positions);
    menuDraw_text(characterNames[character], textLeft, top + 330.0f * scale, 17.0f * scale, &menuValueText, MENU_TEXT_LEFT,
                  164.0f * scale);
    menuDraw_text(positions, left + 274.0f * scale, top + 330.0f * scale, 12.5f * scale, &positionText, MENU_TEXT_RIGHT, 78.0f * scale);
    cardDraw_getStats(card, &stats);
    statBars_get(&stats, &bars);
    drawBar("BAT", bars.batting, textLeft, barsY, scale);
    drawBar("PIT", bars.pitching, textLeft + 64.0f * scale, barsY, scale);
    drawBar("FLD", bars.fielding, textLeft + 128.0f * scale, barsY, scale);
    drawBar("RUN", bars.running, textLeft + 192.0f * scale, barsY, scale);
    if (card->kind == CARD_FOIL) {
        screenDraw_rect(left + 210.0f * scale, top + 20.0f * scale, 70.0f * scale, 30.0f * scale, SHADE_COLOR);
        menuDraw_text("FOIL", left + 245.0f * scale, top + 35.0f * scale, 14.0f * scale, &positionText, MENU_TEXT_CENTER, 0.0f);
    } else if (card->kind != CARD_NORMAL) {
        screenDraw_rect(left + 90.0f * scale, top + 278.0f * scale, 120.0f * scale, 30.0f * scale, SHADE_COLOR);
        menuDraw_text(cardDraw_getKindName((CARD_KIND)card->kind), pose->x, top + 293.0f * scale, 16.0f * scale, &positionText,
                      MENU_TEXT_CENTER, 0.0f);
    }
    screenDraw_setAlpha(255);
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
    drawWhole(pose, CARD_HEIGHT, front);
    if (card->kind == CARD_FOIL) {
        drawFoil(pose, frame);
    } else if (card->kind != CARD_NORMAL) {
        drawSpecial(pose, (CARD_KIND)card->kind, frame);
    }
    if (isSmall) {
        drawBox(pose, 20.0f, 20.0f, 92.0f, 92.0f, SHADE_COLOR);
        drawBases(pose, 56.0f, 56.0f, 18.0f, getBases(card));
    } else {
        drawBox(pose, 20.0f, 20.0f, 68.0f, 68.0f, SHADE_COLOR);
        drawBases(pose, 44.0f, 44.0f, 12.0f, getBases(card));
    }
    if (details > 0) {
        drawDetails(card, pose, details);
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

void cardDraw_wrapper(int index, const CardPose* pose, f32 torn, u32 light) {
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

        menuDraw_text("Superstar Pack", pose->x, top + 367.0f * scale, 18.0f * scale, &titleText, MENU_TEXT_CENTER, 270.0f * scale);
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

#include "menus/mods_menu/card_fanfare.h"
#include "main/mods/menu_draw.h"
#include "main/mods/menu_frame.h"
#include "main/mods/screen_draw.h"
#include "math.h"
#include "menus/mods_menu/mods_menu.h"

#define STEP_FRAMES 46
#define DARK_FRAMES 62    // the lights go out before a Legend
#define WALKOUT_RATING 86 // about one pack in seven has such a card

#define CLUE_START 46 // of the walkout
#define CLUE_FRAMES 62
#define COUNT_START (CLUE_START + 2 * CLUE_FRAMES)
#define COUNT_FRAMES 76
#define WALKOUT_FRAMES (COUNT_START + COUNT_FRAMES + 34)
#define FOOTSTEP_FRAMES 24
#define COUNT_FROM 40

#define DARKNESS 0x02030800
#define FIRST_COLOR 0xFFCF6000 // of a home run, where every climb starts
#define RING_PARTS 28
#define RING_FRAMES 30
#define BOLT_PARTS 7
#define NO_BLOW 1000
#define PRISM_RAYS 20
#define TUNNEL_X 320.0f // the way out, at the far end
#define TUNNEL_Y 170.0f
#define TUNNEL_WIDTH 62.0f // half of it
#define TUNNEL_HEIGHT 46.0f
#define TUNNEL_NEAR 9.0f // how much bigger it is where the players look from
#define ARCHES 6
#define PITCH_CENTER 0x2000
#define PITCH_TOP 0x3FFF

static const MenuTextStyle nameTexts[CARD_KIND_COUNT] = {
    { 0xFFFFFFFF, 0xC8D2E0FF, TRUE, TRUE }, { 0xFFFFFFFF, 0x6EDCFFFF, TRUE, TRUE },
    { 0xFFF0B0FF, 0xFF8A14FF, TRUE, TRUE }, { 0xFFFFFFFF, 0x4A9CFFFF, TRUE, TRUE },
    { 0xFFFFFFFF, 0xFFD25AFF, TRUE, TRUE },
};
static const MenuTextStyle labelText = { 0xB8C8DCFF, 0x93A8C0FF, FALSE, TRUE };

// ---- Numbers and colors ----

static f32 clamp(f32 value) {
    return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

static f32 easeOut(f32 amount) {
    amount = 1.0f - clamp(amount);
    return 1.0f - amount * amount * amount;
}

// A number from 0 to 1 that is always the same for i.
static f32 scatter(int i) {
    u32 value = (i + 77) * 0x5D588B65 + 1;

    value = (value ^ value >> 13) * 0x5D588B65;
    return (value >> 16) / 65536.0f;
}

static u32 fade(u32 color, f32 alpha) {
    return COLOR_ALPHA(color, (int)(255.0f * clamp(alpha)));
}

static u32 mix(u32 from, u32 to, f32 amount) {
    u32 mixed = 0;
    int shift;

    for (shift = 8; shift < 32; shift += 8) {
        int first = from >> shift & 0xFF;
        int last = to >> shift & 0xFF;

        mixed |= (u32)(first + (int)((last - first) * amount)) << shift;
    }
    return mixed;
}

// The light of a kind. A Legend goes through all colors.
static u32 getLight(CARD_KIND kind, int frame) {
    static const u32 lights[CARD_KIND_COUNT] = { FIRST_COLOR, 0x7CE4FF00, 0xFF7A1800, 0x3C8CFF00, 0 };
    static const u32 rainbow[] = { 0xFF3C8200, 0xFFB41E00, 0x46F07800, 0x28BEFF00, 0xA050FF00 };
    int count = ARRAY_COUNT(rainbow);

    if (kind == CARD_LEGEND) {
        int first = frame / 16 % count;

        return mix(rainbow[first], rainbow[(first + 1) % count], frame % 16 / 16.0f);
    }
    return lights[kind];
}

// Right behind the card
static u32 getGlow(CARD_KIND kind) {
    return kind == CARD_LEGEND ? 0xFFE9A800 : mix(getLight(kind, 0), 0xFFFFFF00, 0.3f);
}

// ---- Shapes ----

static void setPoint(Vec* point, f32 x, f32 y) {
    point->x = x;
    point->y = y;
    point->z = 0.0f;
}

static void drawDark(f32 alpha) {
    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, fade(DARKNESS, alpha));
}

static void drawFlash(f32 alpha) {
    if (alpha > 0.0f) {
        screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, fade(0xFFFFFF00, alpha));
    }
}

// The shock wave of a blow
static void drawRing(f32 x, f32 y, int since, f32 reach, u32 color) {
    f32 way = since / (f32)RING_FRAMES;
    f32 outer = 60.0f + reach * easeOut(way);
    f32 inner = outer - 70.0f * (1.0f - way) - 6.0f;
    int i;

    if (since < 0 || since >= RING_FRAMES) {
        return;
    }
    for (i = 0; i < RING_PARTS; i++) {
        f32 first = 2.0f * PI / RING_PARTS * i;
        f32 last = first + 2.0f * PI / RING_PARTS;
        Vec points[4];
        u32 colors[4];

        setPoint(&points[0], x + inner * cos(first), y + inner * sin(first));
        setPoint(&points[1], x + outer * cos(first), y + outer * sin(first));
        setPoint(&points[2], x + outer * cos(last), y + outer * sin(last));
        setPoint(&points[3], x + inner * cos(last), y + inner * sin(last));
        colors[0] = colors[3] = fade(color, 0.0f);
        colors[1] = colors[2] = fade(mix(color, 0xFFFFFF00, 0.5f), 0.9f * (1.0f - way));
        screenDraw_shape(points, colors, NULL);
    }
}

// The rays of a Legend, each in its own color
static void drawPrism(f32 x, f32 y, int frame, f32 alpha) {
    int i;

    for (i = 0; i < PRISM_RAYS; i++) {
        f32 middle = 2.0f * PI / PRISM_RAYS * i + (i % 2 == 0 ? 0.009f : -0.006f) * frame;
        f32 width = 0.06f + 0.05f * scatter(i) + 0.02f * sin(0.07f * frame + 2 * i);
        u32 color = getLight(CARD_LEGEND, 16 * i + frame);
        Vec points[4];
        u32 colors[4];

        setPoint(&points[0], x, y);
        setPoint(&points[1], x + 580.0f * cos(middle - width), y + 580.0f * sin(middle - width));
        setPoint(&points[2], x + 580.0f * cos(middle + width), y + 580.0f * sin(middle + width));
        points[3] = points[0];
        colors[0] = colors[3] = fade(mix(color, 0xFFFFFF00, 0.55f), alpha);
        colors[1] = colors[2] = fade(color, 0.3f * alpha);
        screenDraw_shape(points, colors, NULL);
    }
}

// Spotlights from below that sweep over the screen and meet behind the card
static void drawBeams(int count, int frame, u32 color, f32 strength) {
    int i;

    for (i = 0; i < count; i++) {
        f32 foot = 640.0f * (i + 0.5f) / count;
        f32 lean = (320.0f - foot) * 0.7f + 150.0f * sin(0.028f * frame + 1.9f * i);
        Vec points[4];
        u32 colors[4];

        setPoint(&points[0], foot - 8.0f, 460.0f);
        setPoint(&points[1], foot + lean - 58.0f, -30.0f);
        setPoint(&points[2], foot + lean + 58.0f, -30.0f);
        setPoint(&points[3], foot + 8.0f, 460.0f);
        colors[0] = colors[3] = fade(mix(color, 0xFFFFFF00, 0.4f), 0.55f * strength);
        colors[1] = colors[2] = fade(color, 0.0f);
        screenDraw_shape(points, colors, NULL);
    }
}

static void drawLine(f32 fromX, f32 fromY, f32 toX, f32 toY, f32 width, u32 rgba) {
    f32 length = MAX(__fabs(toX - fromX), __fabs(toY - fromY)) + 0.01f; // near enough for thin lines
    f32 acrossX = (fromY - toY) / length * width;
    f32 acrossY = (toX - fromX) / length * width;
    Vec2f points[4];

    points[0].x = fromX - acrossX;
    points[0].y = fromY - acrossY;
    points[1].x = fromX + acrossX;
    points[1].y = fromY + acrossY;
    points[2].x = toX + acrossX;
    points[2].y = toY + acrossY;
    points[3].x = toX - acrossX;
    points[3].y = toY - acrossY;
    screenDraw_quad(points, rgba);
}

// Lightning from the card outwards. It jumps every few frames.
static void drawBolts(f32 x, f32 y, int count, int frame, u32 color, f32 strength) {
    int i;
    int k;

    for (i = 0; i < count; i++) {
        int seed = 100 * (frame / 4) + 20 * i;
        f32 angle = 2.0f * PI * (i + scatter(seed)) / count;
        f32 oldX = x + 90.0f * cos(angle);
        f32 oldY = y + 115.0f * sin(angle);

        for (k = 1; k <= BOLT_PARTS; k++) {
            f32 reach = 90.0f + 46.0f * k;
            f32 bend = angle + 0.45f * (scatter(seed + k) - 0.5f);
            f32 newX = x + reach * cos(bend);
            f32 newY = y + reach * sin(bend);
            f32 left = strength * (1.0f - 0.1f * k);

            drawLine(oldX, oldY, newX, newY, 5.0f, fade(color, 0.35f * left));
            drawLine(oldX, oldY, newX, newY, 1.4f, fade(0xFFFFFF00, left));
            oldX = newX;
            oldY = newY;
        }
    }
}

static void drawStar(f32 x, f32 y, f32 reach, u32 rgba) {
    Vec2f points[4];
    int i;

    for (i = 0; i < 2; i++) {
        f32 across = i == 0 ? reach : 0.16f * reach;
        f32 down = i == 0 ? 0.16f * reach : reach;

        points[0].x = x - across;
        points[2].x = x + across;
        points[1].x = points[3].x = x;
        points[0].y = points[2].y = y;
        points[1].y = y + down;
        points[3].y = y - down;
        screenDraw_quad(points, rgba);
    }
}

// Sparks that fly off a blow and fall
static void drawBurst(f32 x, f32 y, int since, int count, CARD_KIND kind) {
    int i;

    if (since < 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        f32 life = 34.0f + 40.0f * scatter(5 * i);
        f32 way = since / life;
        f32 angle = 2.0f * PI * scatter(5 * i + 1);
        f32 reach = (120.0f + 330.0f * scatter(5 * i + 2)) * easeOut(way);
        f32 size = 5.0f + 9.0f * scatter(5 * i + 3);
        f32 alpha = 1.0f - way * way;
        u32 color = kind == CARD_LEGEND || kind == CARD_FOIL ? getLight(CARD_LEGEND, 16 * i) : getLight(kind, 0);
        f32 sparkX;
        f32 sparkY;

        if (way >= 1.0f) {
            continue;
        }
        sparkX = x + reach * cos(angle);
        sparkY = y + reach * sin(angle) + 130.0f * way * way;
        if (i % 3 == 0) {
            drawStar(sparkX, sparkY, 1.7f * size, fade(mix(color, 0xFFFFFF00, 0.7f), alpha));
        } else {
            cardDraw_glow(sparkX, sparkY, size, fade(mix(color, 0xFFFFFF00, 0.3f), alpha));
        }
    }
}

// They go on as long as the card shows: embers rise for an In-Form, stars drift for an All-Star, gold falls for a
// Legend.
static void drawAir(CARD_KIND kind, int frame, f32 strength) {
    int count = kind == CARD_LEGEND ? 46 : 26;
    int i;

    for (i = 0; i < count; i++) {
        f32 way = frame * (0.004f + 0.007f * scatter(4 * i)) + scatter(4 * i + 1);
        f32 x = 640.0f * scatter(4 * i + 2) + 16.0f * sin(0.04f * frame + i);
        f32 size = 4.0f + 6.0f * scatter(4 * i + 3);
        f32 alpha;

        way -= (int)way;
        alpha = strength * sin(PI * way);
        if (kind == CARD_IN_FORM) {
            cardDraw_glow(x, 470.0f - 500.0f * way, 1.3f * size, fade(i % 3 == 0 ? 0xFFE08000 : 0xFF7A1800, alpha));
        } else if (kind == CARD_ALL_STAR) {
            drawStar(x, 460.0f * scatter(4 * i + 1) + 30.0f * way, 1.6f * size,
                     fade(i % 2 == 0 ? 0xFFFFFF00 : 0x8CC0FF00, alpha));
        } else if (i % 4 == 0) {
            drawStar(x, 480.0f * way - 16.0f, 2.0f * size, fade(0xFFF6D000, alpha));
        } else {
            // A piece of gold paper that turns while it falls
            screenDraw_rect(x, 480.0f * way - 16.0f, 2.0f + size * __fabs(sin(0.12f * frame + i)), size,
                            fade(i % 4 == 1 ? 0xFFF3B800 : 0xF2B42C00, 2.0f * alpha));
        }
    }
}

// ---- The climb ----

static int getBlowCount(CARD_KIND kind) {
    return kind - CARD_FOIL;
}

// The frame of a blow of the climb, from 0 on
static int getBlowFrame(int blow) {
    return blow * STEP_FRAMES + (blow >= getBlowCount(CARD_ALL_STAR) ? DARK_FRAMES : 0);
}

int cardFanfare_getClimbFrames(CARD_KIND kind) {
    return getBlowFrame(getBlowCount(kind) - 1) + STEP_FRAMES;
}

static void playHigher(int sound, f32 height) {
    SND_VOICEID voice = playModsMenuSound(sound);

    sndFXCtrl14(voice, SND_MIDICTRL_PITCHBEND, PITCH_CENTER + (int)((PITCH_TOP - PITCH_CENTER) * clamp(height)));
}

int cardFanfare_updateClimb(const Card* card, int timer) {
    CARD_KIND kind = (CARD_KIND)card->kind;
    int i;

    for (i = 0; i < getBlowCount(kind); i++) {
        if (timer == getBlowFrame(i) + 1) {
            playHigher(MENU_SFX_MINIGAME_START, 0.5f * i);
            if (i > 0) {
                playModsMenuSound(MENU_SFX_MINIGAME_END);
            }
            return 14 + 12 * i;
        }
    }
    if (kind == CARD_LEGEND) {
        int dark = timer - getBlowFrame(2) + DARK_FRAMES;

        // Two heartbeats in the dark
        if (dark == 20 || dark == 44) {
            playModsMenuSound(MENU_SFX_TALLY_TICK);
            return 8;
        }
    }
    return 0;
}

void cardFanfare_drawClimb(const Card* card, int place, const CardPose* pose, int timer, int frame) {
    CARD_KIND kind = (CARD_KIND)card->kind;
    CARD_KIND shown = CARD_FOIL; // how high it climbed
    CardPose moved = *pose;
    int dark = kind == CARD_LEGEND ? timer - getBlowFrame(2) + DARK_FRAMES : -1;
    BOOL isDark = dark >= 0 && dark < DARK_FRAMES;
    int since = NO_BLOW;
    f32 power;
    f32 pulse;
    u32 color;
    int i;

    for (i = 0; i < getBlowCount(kind); i++) {
        if (timer >= getBlowFrame(i)) {
            since = timer - getBlowFrame(i);
            shown = (CARD_KIND)(CARD_IN_FORM + i);
        }
    }
    power = shown - CARD_FOIL;
    pulse = clamp(1.0f - since / 24.0f);
    moved.turn = PI;
    drawDark(0.93f);
    if (isDark) {
        // Only the card is left, and its heart beats twice.
        int beat = dark >= 44 ? dark - 44 : dark - 20;
        f32 glow = beat >= 0 ? clamp(1.0f - beat / 18.0f) : 0.0f;

        moved.height *= 0.86f + 0.05f * glow;
        cardDraw_glow(moved.x, moved.y, 190.0f, fade(0xFFFFFF00, 0.45f * glow));
        cardDraw_card(card, place, &moved, frame, 0);
        drawDark(0.86f - 0.5f * glow);
        return;
    }
    moved.x += (3.0f + 4.0f * power) * pulse * sin(1.9f * since);
    moved.y += (2.0f + 3.0f * power) * pulse * sin(2.6f * since);
    moved.tilt = 0.03f * power * pulse * sin(1.5f * since);
    moved.height *= 1.0f + 0.12f * power * pulse;
    color = getLight(shown, frame);
    if (shown >= CARD_ALL_STAR) {
        drawBeams(shown == CARD_LEGEND ? 8 : 5, frame, color, 0.8f);
    }
    if (shown == CARD_LEGEND) {
        drawPrism(moved.x, moved.y, frame, 0.6f + 0.4f * pulse);
    } else {
        cardDraw_rays(moved.x, moved.y, 560.0f, 0.008f * power * frame,
                      fade(color, 0.35f + 0.08f * power + 0.3f * pulse));
    }
    cardDraw_glow(moved.x, moved.y, 200.0f + 40.0f * power + 90.0f * pulse, fade(getGlow(shown), 0.7f + 0.3f * pulse));
    for (i = 0; i < shown - CARD_FOIL; i++) {
        drawRing(moved.x, moved.y, since - 7 * i, 420.0f, color);
    }
    cardDraw_card(card, place, &moved, frame, 0);
    if (shown == CARD_LEGEND) {
        drawBolts(moved.x, moved.y, 5, frame, color, 0.35f + 0.65f * pulse);
        drawAir(CARD_LEGEND, frame, 0.6f);
    }
    drawBurst(moved.x, moved.y, since, 14 * (shown - CARD_FOIL), shown);
    drawFlash((0.45f + 0.18f * power) * (1.0f - since / (5.0f + 3.0f * power)));
}

// ---- The walkout ----

static int getRating(const Card* card) {
    StatTable stats;

    cardDraw_getStats(card, &stats);
    return cardBox_rate(card, &stats);
}

BOOL cardFanfare_hasWalkout(const Card* card) {
    return getRating(card) >= WALKOUT_RATING;
}

int cardFanfare_getWalkoutFrames(void) {
    return WALKOUT_FRAMES;
}

// It slows down toward the end.
static int getCount(const Card* card, int since) {
    f32 way = 1.0f - clamp(since / (f32)COUNT_FRAMES);

    return getRating(card) - (int)((getRating(card) - COUNT_FROM) * way * way);
}

int cardFanfare_updateWalkout(const Card* card, int timer) {
    int count = timer - COUNT_START;

    if (timer == CLUE_START || timer == CLUE_START + CLUE_FRAMES) {
        playHigher(MENU_SFX_MINIGAME_START, timer == CLUE_START ? 0.0f : 0.5f);
        return 16;
    }
    if (count == COUNT_FRAMES) {
        playHigher(MENU_SFX_MINIGAME_START, 1.0f);
        return 24;
    }
    if (count > 0 && count < COUNT_FRAMES && getCount(card, count) != getCount(card, count - 1)) {
        playHigher(MENU_SFX_TALLY_TICK, count / (f32)COUNT_FRAMES);
        return 2;
    }
    if (timer % FOOTSTEP_FRAMES == 0) {
        playModsMenuSound(MENU_SFX_TALLY_TICK);
        return 4;
    }
    return 0;
}

static void drawClue(const char* label, const char* text, CARD_KIND kind, int since) {
    f32 in = clamp(since / 7.0f);
    int i;

    if (since < 0) {
        return;
    }
    menuDraw_text(label, 320.0f, 352.0f, 11.0f, &labelText, MENU_TEXT_CENTER, 0.0f);
    // The word leaves its echo behind while it lands.
    for (i = 2; i >= 0; i--) {
        f32 size = 44.0f * (1.0f + (2.2f + 0.5f * i) * (1.0f - easeOut(in)) + 0.012f * i * since);

        if (i > 0 && since > 16) {
            continue;
        }
        screenDraw_setAlpha(i == 0 ? (int)(255.0f * in) : (int)(90.0f * clamp(1.0f - since / 16.0f)));
        menuDraw_text(text, 320.0f, 390.0f, size, &nameTexts[kind], MENU_TEXT_CENTER,
                      i == 0 && in >= 1.0f ? 600.0f : 0.0f);
    }
    screenDraw_setAlpha(255);
}

static void drawClues(const Card* card, int timer) {
    int count = timer - COUNT_START;
    char text[CARD_POSITIONS_LENGTH + 8];

    if (count >= 0) {
        // The last number lands like a word.
        menuFrame_writeNumber(text, getCount(card, count));
        drawClue("Overall", text, (CARD_KIND)card->kind, count < COUNT_FRAMES ? 40 : count - COUNT_FRAMES);
    } else if (timer >= CLUE_START + CLUE_FRAMES) {
        drawClue("Style", cardDraw_getStyleName(card), (CARD_KIND)card->kind, timer - CLUE_START - CLUE_FRAMES);
    } else {
        cardDraw_writePositions(card, text);
        drawClue("Position", text, (CARD_KIND)card->kind, timer - CLUE_START);
    }
}

// A corner of the tunnel. `size` is 1 at the way out and grows toward the players.
static void setCorner(Vec* point, int corner, f32 size) {
    setPoint(point, TUNNEL_X + (corner == 0 || corner == 3 ? -TUNNEL_WIDTH : TUNNEL_WIDTH) * size,
             TUNNEL_Y + (corner < 2 ? -TUNNEL_HEIGHT : TUNNEL_HEIGHT) * size);
}

// One wall, or the ceiling or the floor, between two places
static void drawWall(int corner, f32 from, f32 to, u32 far, u32 near) {
    Vec points[4];
    u32 colors[4];

    setCorner(&points[0], corner, from);
    setCorner(&points[1], corner, to);
    setCorner(&points[2], (corner + 1) % 4, to);
    setCorner(&points[3], (corner + 1) % 4, from);
    colors[0] = colors[3] = far;
    colors[1] = colors[2] = near;
    screenDraw_shape(points, colors, NULL);
}

// The way out to the field, full of light and flashing cameras. Lamps go on one after the other as the player passes.
static void drawTunnel(CARD_KIND kind, f32 walker, int timer, int frame) {
    static const u32 walls[4] = { 0x1A203200, 0x232B4200, 0x3A445E00, 0x232B4200 };
    u32 light = getLight(kind, frame);
    int i;
    int k;

    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, 0x020308FF);
    screenDraw_rect(TUNNEL_X - TUNNEL_WIDTH, TUNNEL_Y - TUNNEL_HEIGHT, 2.0f * TUNNEL_WIDTH, 2.0f * TUNNEL_HEIGHT,
                    fade(mix(light, 0xFFFFFF00, 0.55f), 1.0f));
    for (i = 0; i < 4; i++) {
        drawWall(i, 1.0f, TUNNEL_NEAR, fade(mix(light, walls[i], 0.6f), 1.0f),
                 fade(mix(walls[i], 0x02030800, 0.9f), 1.0f));
    }
    for (i = 0; i < ARCHES; i++) {
        f32 size = 1.25f + 0.32f * i * (1.0f + 0.3f * i);
        f32 lit = clamp((walker - 0.85f * size) * 5.0f);
        u32 lamp = fade(mix(0x0C101C00, mix(light, 0xFFFFFF00, 0.5f), lit), 0.5f + 0.45f * lit);

        for (k = 0; k < 4; k++) {
            if (k != 2) {
                drawWall(k, size, size * 1.07f, lamp, lamp);
            }
        }
        if (lit > 0.0f) {
            // On the floor
            drawWall(2, size * 0.93f, size * 1.2f, fade(light, 0.0f), fade(light, 0.3f * lit));
            cardDraw_glow(TUNNEL_X, TUNNEL_Y - TUNNEL_HEIGHT * size, 34.0f * size,
                          fade(mix(light, 0xFFFFFF00, 0.4f), 0.45f * lit));
        }
    }
    cardDraw_glow(TUNNEL_X, TUNNEL_Y, 160.0f + 12.0f * sin(0.11f * frame), fade(mix(light, 0xFFFFFF00, 0.3f), 0.8f));
    if (kind == CARD_LEGEND) {
        drawPrism(TUNNEL_X, TUNNEL_Y, frame, 0.3f);
    } else {
        cardDraw_rays(TUNNEL_X, TUNNEL_Y, 480.0f, 0.005f * frame, fade(light, 0.18f));
    }
    for (i = 0; i < 9; i++) {
        int since = (timer + 11 * i) % 31;
        int seed = 40 * ((timer + 11 * i) / 31) + 7 * i;

        if (since < 7) {
            drawStar(TUNNEL_X + 1.7f * TUNNEL_WIDTH * (scatter(seed) - 0.5f),
                     TUNNEL_Y - 0.7f * TUNNEL_HEIGHT * scatter(seed + 1), 24.0f - 3.0f * since, fade(0xFFFFFF00, 1.0f));
        }
    }
}

void cardFanfare_drawWalkout(const Card* card, int place, int timer, int frame) {
    CARD_KIND kind = (CARD_KIND)card->kind;
    f32 way = clamp(timer / (f32)WALKOUT_FRAMES);
    f32 size = 0.95f / (1.0f - 0.75f * way);
    f32 step = PI * timer / FOOTSTEP_FRAMES;
    u32 light = getLight(kind, frame);
    f32 floor = TUNNEL_Y + TUNNEL_HEIGHT * size;
    CardPose walker;
    Vec points[4];
    u32 colors[4];
    int i;

    drawTunnel(kind, size, timer, frame);
    cardDraw_setPose(&walker, TUNNEL_X + 1.8f * size * sin(step), 0.0f, 66.0f * size);
    walker.y = floor - 0.46f * walker.height - 0.03f * walker.height * __fabs(sin(step));
    walker.tilt = 0.035f * sin(step);

    // Its shadow falls toward the players.
    setPoint(&points[0], TUNNEL_X - 17.0f * size, floor - 2.0f * size);
    setPoint(&points[1], TUNNEL_X - 44.0f * size, floor + 60.0f * size);
    setPoint(&points[2], TUNNEL_X + 44.0f * size, floor + 60.0f * size);
    setPoint(&points[3], TUNNEL_X + 17.0f * size, floor - 2.0f * size);
    colors[0] = colors[3] = fade(DARKNESS, 0.85f);
    colors[1] = colors[2] = fade(DARKNESS, 0.0f);
    screenDraw_shape(points, colors, NULL);

    cardDraw_glow(walker.x, walker.y, 0.72f * walker.height, fade(mix(light, 0xFFFFFF00, 0.6f), 0.85f));
    cardDraw_silhouette(card, place, &walker);
    // Mist on the floor
    for (i = 0; i < 10; i++) {
        f32 drift = 0.0016f * frame * (1.0f + scatter(i)) + scatter(i + 20);

        drift -= (int)drift;
        cardDraw_glow(760.0f * drift - 60.0f, 400.0f + 40.0f * scatter(i + 40), 90.0f + 50.0f * scatter(i + 60),
                      fade(mix(light, 0xFFFFFF00, 0.5f), 0.16f * sin(PI * drift)));
    }
    // The clues are easier to read on something dark.
    setPoint(&points[0], 0.0f, 300.0f);
    setPoint(&points[1], 0.0f, 390.0f);
    setPoint(&points[2], 640.0f, 390.0f);
    setPoint(&points[3], 640.0f, 300.0f);
    colors[0] = colors[3] = fade(DARKNESS, 0.0f);
    colors[1] = colors[2] = fade(DARKNESS, 0.75f);
    screenDraw_shape(points, colors, NULL);
    screenDraw_rect(0.0f, 390.0f, 640.0f, 58.0f, fade(DARKNESS, 0.75f));
    if (timer >= CLUE_START) {
        drawClues(card, timer);
    }
    drawDark(1.0f - timer / 20.0f);
    drawFlash((timer - WALKOUT_FRAMES + 10) / 9.0f);
}

// ---- While it turns around, and after that ----

int cardFanfare_getTurnFrames(CARD_KIND kind) {
    return kind == CARD_LEGEND ? 104 : kind == CARD_ALL_STAR ? 78 : 58;
}

// It comes to rest after some more turns, and even faster for a better kind. A Legend first falls far back.
void cardFanfare_poseTurn(CARD_KIND kind, int timer, CardPose* pose) {
    f32 way = clamp(timer / (f32)cardFanfare_getTurnFrames(kind));
    f32 left = 1.0f - way;

    pose->turn = PI * (1 + 2 * getBlowCount(kind)) * left * left * (3.0f - 2.0f * left);
    pose->height *= 1.0f + 0.25f * way;
    if (kind == CARD_LEGEND) {
        pose->height *= 1.0f - 0.72f * sin(PI * easeOut(way));
    }
}

void cardFanfare_drawBehind(CARD_KIND kind, const CardPose* pose, int since, int frame, f32 strength) {
    u32 color = getLight(kind, frame);
    f32 pulse = since < 0 ? 0.0f : clamp(1.0f - since / 40.0f);
    int i;

    if (kind >= CARD_ALL_STAR) {
        drawBeams(kind == CARD_LEGEND ? 8 : 5, frame, color, 0.9f * strength);
    }
    if (kind == CARD_LEGEND) {
        drawPrism(pose->x, pose->y, frame, (0.65f + 0.35f * pulse) * strength);
    } else if (kind >= CARD_IN_FORM) {
        cardDraw_rays(pose->x, pose->y, 560.0f, 0.007f * frame, fade(color, (0.45f + 0.4f * pulse) * strength));
    }
    cardDraw_glow(pose->x, pose->y, 230.0f + 120.0f * pulse, fade(getGlow(kind), 0.8f * strength));
    for (i = 0; i < (kind == CARD_FOIL ? 1 : kind); i++) {
        drawRing(pose->x, pose->y, since - 9 * i, kind == CARD_FOIL ? 170.0f : 430.0f, getLight(kind, frame + 20 * i));
    }
}

void cardFanfare_drawInFront(CARD_KIND kind, const CardPose* pose, int since, int frame, f32 strength) {
    if (kind >= CARD_IN_FORM) {
        drawAir(kind, frame, strength);
    }
    drawBurst(pose->x, pose->y, since,
              kind == CARD_LEGEND     ? 90
              : kind == CARD_ALL_STAR ? 54
              : kind == CARD_IN_FORM  ? 36
                                      : 22,
              kind);
    if (kind == CARD_LEGEND) {
        drawBurst(pose->x, pose->y, since - 26, 50, kind);
        if (since < 34) {
            drawBolts(pose->x, pose->y, 6, frame, getLight(kind, frame), since < 0 ? 0.8f : 1.0f - since / 34.0f);
        }
    }
}

void cardFanfare_drawName(CARD_KIND kind, f32 y, int since) {
    f32 size = kind == CARD_LEGEND ? 54.0f : kind == CARD_ALL_STAR ? 44.0f : 38.0f;
    f32 in = easeOut(since / 10.0f);
    f32 shake = since > 10 && since < 26 ? 0.35f * (26 - since) * sin(1.8f * since) : 0.0f;
    int i;

    for (i = kind == CARD_LEGEND ? 3 : 1; i >= 0; i--) {
        f32 echo = i * (0.12f + 0.012f * since);
        f32 alpha = i == 0 ? 1.0f : 0.4f * clamp(1.0f - (since - 8) / 26.0f);

        if (alpha > 0.0f) {
            screenDraw_setAlpha((int)(255.0f * alpha * clamp(since / 4.0f)));
            menuDraw_text(cardDraw_getKindName(kind), 320.0f + shake, y, size * (3.2f - 2.2f * in + echo),
                          &nameTexts[kind], MENU_TEXT_CENTER, 0.0f);
        }
    }
    screenDraw_setAlpha(255);
}

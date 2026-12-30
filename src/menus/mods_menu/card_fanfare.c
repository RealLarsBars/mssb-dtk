#include "menus/mods_menu/card_fanfare.h"
#include "main/mods/card_box.h"
#include "main/mods/menu_draw.h"
#include "main/mods/screen_draw.h"
#include "math.h"
#include "menus/mods_menu/big_letters.h"
#include "menus/mods_menu/mods_menu.h"

#define STEP_FRAMES 46
#define DARK_FRAMES 62    // the lights go out before a Legend

// For the greatest Legends the dark takes longer: the light breaks out of the card, falls back into it, and then the
// whole screen shatters.
#define BREAK_FRAMES 176
#define CRACK_START 30
#define CRACK_STEP 30  // between the heartbeats that break it further
#define CRACK_STEPS 4
#define COLLAPSE_START 146
#define SILENCE_START 164
#define CRACKS 11
#define CRACK_PARTS 6
#define SHARD_COLUMNS 8
#define SHARD_ROWS 6
#define SHARD_FRAMES 52
#define WARP_LINES 60
#define HALO_PARTS 36
#define FIREWORK_FRAMES 44 // from one to the next
#define FIREWORK_SPARKS 22

#define DARKNESS 0x02030800
#define FIRST_COLOR 0xFFCF6000 // of a home run, where every climb starts
#define RING_PARTS 28
#define RING_FRAMES 30
#define BOLT_PARTS 7
#define NO_BLOW 1000
#define PRISM_RAYS 20
#define NAME_IN_FRAMES 10
#define PITCH_CENTER 0x2000
#define PITCH_TOP 0x3FFF

static const MenuTextStyle nameTexts[CARD_KIND_COUNT] = {
    { 0xFFFFFFFF, 0xC8D2E0FF, TRUE, TRUE }, { 0xFFFFFFFF, 0x6EDCFFFF, TRUE, TRUE },
    { 0xFFF0B0FF, 0xFF8A14FF, TRUE, TRUE }, { 0xFFFFFFFF, 0x4A9CFFFF, TRUE, TRUE },
    { 0xFFFFFFFF, 0xFFD25AFF, TRUE, TRUE },
};

// The Legends with the animation of their own
static const u8 greatest[] = {
    0, 1,                   // Bowser
    2, 3,                   // DK
    4, 5,                   // Petey
    6, 7, 8,                // Birdo
    9, 10,                  // Yoshi
    12, 13, 14, 15,         // King Boo
    16,                     // Boo
    20, 21, 22, 24, 25, 26, 28, // Hammer Bros
    50, 51,                 // Wario
    74, 75,                 // Bowser Jr.
    87,                     // Monty Mole
    92,                     // Red Toad
};

static BOOL isGreatest(const Card* card) {
    int i;

    if (card->kind != CARD_LEGEND) {
        return FALSE;
    }
    for (i = 0; i < ARRAY_COUNT(greatest); i++) {
        if (greatest[i] == card->number) {
            return TRUE;
        }
    }
    return FALSE;
}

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

static u32 getGold(int i) {
    static const u32 golds[] = { 0xFFE27000, 0xFFB01400, 0xFF780A00, 0xFFC83200 };

    return golds[i % ARRAY_COUNT(golds)];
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

// The rays of a Legend, each in its own color, or all in gold
static void drawPrism(f32 x, f32 y, int frame, f32 alpha, BOOL isGold) {
    int i;

    for (i = 0; i < PRISM_RAYS; i++) {
        f32 middle = 2.0f * PI / PRISM_RAYS * i + (i % 2 == 0 ? 0.009f : -0.006f) * frame;
        f32 width = 0.06f + 0.05f * scatter(i) + 0.02f * sin(0.07f * frame + 2 * i);
        u32 color = isGold ? getGold(i) : getLight(CARD_LEGEND, 16 * i + frame);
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

// ---- The greatest Legends ----

static void playHigher(int sound, f32 height) {
    SND_VOICEID voice = playModsMenuSound(sound);

    sndFXCtrl14(voice, SND_MIDICTRL_PITCHBEND, PITCH_CENTER + (int)((PITCH_TOP - PITCH_CENTER) * clamp(height)));
}

// Light that breaks out of the card. `reach` is how far, from 0 to 1. The cracks stay where they are.
static void drawCracks(f32 x, f32 y, f32 reach, f32 strength) {
    int i;
    int k;

    for (i = 0; i < CRACKS; i++) {
        f32 angle = 2.0f * PI * (i + 0.7f * scatter(300 + i)) / CRACKS;
        f32 oldX = x + 3.0f * cos(angle);
        f32 oldY = y + 3.0f * sin(angle);
        f32 length = reach * CRACK_PARTS * (0.75f + 0.25f * scatter(320 + i));

        for (k = 0; k < CRACK_PARTS && k < length; k++) {
            f32 part = clamp(length - k);
            f32 far = 74.0f * (k + 1);
            f32 bend = angle + 0.5f * (scatter(400 + CRACK_PARTS * i + k) - 0.5f);
            f32 newX = oldX + (x + far * cos(bend) - oldX) * part;
            f32 newY = oldY + (y + far * sin(bend) - oldY) * part;
            f32 width = 1.9f - 0.24f * k;

            drawLine(oldX, oldY, newX, newY, 4.5f * width, fade(0xFF8A1400, 0.25f * strength));
            drawLine(oldX, oldY, newX, newY, 1.8f * width, fade(0xFFC83200, 0.6f * strength));
            drawLine(oldX, oldY, newX, newY, 0.6f * width, fade(0xFFFFE600, strength));
            if (k % 2 == 1 && part >= 1.0f) {
                // A branch
                f32 side = bend + (i % 2 == 0 ? 0.8f : -0.8f);

                drawLine(newX, newY, newX + 46.0f * cos(side), newY + 46.0f * sin(side), 0.7f * width,
                         fade(0xFFD66400, 0.8f * strength));
            }
            oldX = newX;
            oldY = newY;
        }
    }
}

// Sparks from everywhere that fall into the card, faster and faster
static void drawPull(f32 x, f32 y, int frame, f32 strength) {
    int i;

    for (i = 0; i < 40; i++) {
        f32 way = frame * (0.012f + 0.012f * scatter(3 * i)) + scatter(3 * i + 1);
        f32 angle = 2.0f * PI * scatter(3 * i + 2) + 0.9f * way;
        f32 far;
        f32 tail;

        way -= (int)way;
        far = 420.0f * (1.0f - way * way);
        tail = far + 14.0f + 60.0f * way;
        drawLine(x + far * cos(angle), y + far * sin(angle), x + tail * cos(angle), y + tail * sin(angle), 1.6f,
                 fade(getGold(i), strength * way));
    }
}

// The screen as broken glass that flies at the players
static void drawShards(f32 x, f32 y, int since) {
    f32 way = since / (f32)SHARD_FRAMES;
    int i;
    int k;

    if (since < 0 || since >= SHARD_FRAMES) {
        return;
    }
    for (i = 0; i < SHARD_COLUMNS * SHARD_ROWS; i++) {
        f32 centerX = (i % SHARD_COLUMNS + 0.2f + 0.6f * scatter(7 * i + 500)) * 640.0f / SHARD_COLUMNS;
        f32 centerY = (i / SHARD_COLUMNS + 0.2f + 0.6f * scatter(7 * i + 501)) * 448.0f / SHARD_ROWS;
        f32 speed = 0.6f + 2.4f * scatter(7 * i + 502);
        f32 grow = 1.0f + 1.6f * speed * way * way;
        f32 turn = 2.0f * PI * scatter(7 * i + 506) + 6.0f * (scatter(7 * i + 503) - 0.5f) * way;
        f32 flip = cos(9.0f * (scatter(7 * i + 504) - 0.5f) * way);
        f32 shine = __fabs(flip) * scatter(7 * i + 505);
        f32 left = 1.0f - way * way;
        Vec points[4];
        u32 colors[4];

        centerX += (centerX - x) * speed * easeOut(way) * 1.3f;
        centerY += (centerY - y) * speed * easeOut(way) * 1.3f + 160.0f * way * way;
        for (k = 0; k < 4; k++) {
            f32 corner = turn + 0.6f * PI * k + 0.9f * scatter(7 * i + 510 + k);
            f32 size = (34.0f + 26.0f * scatter(7 * i + 520 + k)) * grow;

            setPoint(&points[k], centerX + size * flip * cos(corner), centerY + size * sin(corner));
            colors[k] = fade(k < 2 ? mix(0xFFB84000, 0xFFFFFF00, shine) : 0xA8641000,
                             (k < 2 ? 0.9f : 0.25f) * left);
        }
        points[3] = points[2]; // most glass breaks into triangles
        colors[3] = colors[2];
        screenDraw_shape(points, colors, NULL);
        drawLine(points[0].x, points[0].y, points[1].x, points[1].y, 1.2f, fade(0xFFFFFF00, left));
    }
}

// Light that rushes past, out of the card
static void drawWarp(f32 x, f32 y, int frame, f32 strength) {
    int i;

    for (i = 0; i < WARP_LINES; i++) {
        f32 way = frame * (0.011f + 0.014f * scatter(3 * i + 700)) + scatter(3 * i + 701);
        f32 angle = 2.0f * PI * (i + scatter(3 * i + 702)) / WARP_LINES;
        f32 from;
        f32 to;
        Vec points[4];
        u32 colors[4];
        f32 width;

        way -= (int)way;
        way *= way;
        from = 90.0f + 400.0f * way;
        to = from + 20.0f + 190.0f * way;
        width = 0.004f + 0.006f * scatter(i + 900);
        setPoint(&points[0], x + from * cos(angle), y + from * sin(angle));
        setPoint(&points[1], x + to * cos(angle - width), y + to * sin(angle - width));
        setPoint(&points[2], x + to * cos(angle + width), y + to * sin(angle + width));
        points[3] = points[0];
        colors[0] = colors[3] = fade(getGold(i), 0.0f);
        colors[1] = colors[2] = fade(i % 5 == 0 ? 0xFFFFFF00 : getGold(i), strength * clamp(5.0f * way));
        screenDraw_shape(points, colors, NULL);
    }
}

// Two rings around the card that turn against each other
static void drawHalo(f32 x, f32 y, int frame, f32 size, f32 strength) {
    int ring;
    int i;

    for (ring = 0; ring < 2; ring++) {
        f32 reach = size * (ring == 0 ? 172.0f : 204.0f);
        f32 spin = (ring == 0 ? 0.012f : -0.008f) * frame;

        for (i = 0; i < HALO_PARTS; i++) {
            f32 angle = spin + 2.0f * PI / HALO_PARTS * i;
            f32 next = angle + 2.0f * PI / HALO_PARTS * (ring == 0 ? 1.0f : 0.55f);
            u32 color = fade(getGold(i / 3), strength * (0.6f + 0.4f * sin(3.0f * angle + 0.1f * frame)));

            drawLine(x + reach * cos(angle), y + reach * sin(angle), x + reach * cos(next), y + reach * sin(next),
                     ring == 0 ? 1.6f : 3.0f, color);
            if (ring == 0 && i % 6 == 0) {
                drawStar(x + reach * cos(angle), y + reach * sin(angle), 15.0f * size, fade(0xFFFFE600, strength));
            }
        }
    }
}

// They go off to the left and right of the card.
static void drawFireworks(int since, f32 strength) {
    int number;
    int i;

    for (number = MAX(0, since / FIREWORK_FRAMES - 1); number <= since / FIREWORK_FRAMES; number++) {
        f32 way = (since - number * FIREWORK_FRAMES) / (1.9f * FIREWORK_FRAMES);
        f32 x = number % 2 == 0 ? 50.0f + 90.0f * scatter(number + 40) : 500.0f + 90.0f * scatter(number + 40);
        f32 y = 70.0f + 130.0f * scatter(number + 60);
        u32 color = getLight(CARD_LEGEND, 16 * number);

        if (since < 0 || way >= 1.0f) {
            continue;
        }
        cardDraw_glow(x, y, 90.0f, fade(color, 0.6f * strength * clamp(1.0f - 5.0f * way)));
        for (i = 0; i < FIREWORK_SPARKS; i++) {
            f32 angle = 2.0f * PI / FIREWORK_SPARKS * i;
            f32 reach = (i % 2 == 0 ? 120.0f : 76.0f) * easeOut(way);
            f32 tail = reach * (0.55f + 0.4f * way);
            f32 fall = 46.0f * way * way;
            f32 left = strength * (1.0f - way * way);

            drawLine(x + tail * cos(angle), y + tail * sin(angle) + 0.7f * fall, x + reach * cos(angle),
                     y + reach * sin(angle) + fall, 1.3f, fade(i % 2 == 0 ? color : 0xFFE9A800, 0.7f * left));
            drawStar(x + reach * cos(angle), y + reach * sin(angle) + fall, 7.0f, fade(0xFFFFFF00, left));
        }
    }
}

// From when the lights go out to the last blow
static void drawBreak(const Card* card, int place, const CardPose* pose, int timer, int frame) {
    CardPose moved = *pose;
    int steps = timer < CRACK_START ? 0 : MIN(CRACK_STEPS, (timer - CRACK_START) / CRACK_STEP + 1);
    int beat = timer - CRACK_START - CRACK_STEP * (steps - 1);
    f32 pulse = steps > 0 ? clamp(1.0f - beat / 20.0f) : 0.0f;
    f32 collapse = clamp((timer - COLLAPSE_START) / (f32)(SILENCE_START - COLLAPSE_START));
    f32 reach = steps > 0 ? (steps - 1 + easeOut(beat / 9.0f)) / CRACK_STEPS : 0.0f;
    f32 power = reach * (1.0f - collapse);

    if (timer >= SILENCE_START) {
        // Nothing but one spark is left.
        f32 left = clamp((BREAK_FRAMES - timer) / (f32)(BREAK_FRAMES - SILENCE_START));

        drawDark(1.0f);
        drawStar(pose->x, pose->y, 26.0f + 60.0f * left, 0xFFFFFFFF);
        cardDraw_glow(pose->x, pose->y, 40.0f, 0xFFE9A8C0);
        return;
    }
    moved.turn = PI;
    moved.x += 5.0f * reach * sin(1.9f * timer) * (0.35f + pulse);
    moved.y += 4.0f * reach * sin(2.7f * timer) * (0.35f + pulse);
    moved.tilt = 0.05f * reach * pulse * sin(1.5f * timer);
    moved.height *= (0.86f + 0.12f * reach + 0.06f * pulse) * (1.0f - collapse * collapse);
    cardDraw_rays(moved.x, moved.y, 560.0f, 0.02f * frame, fade(0xFFB43200, 0.5f * power * (0.5f + 0.5f * pulse)));
    cardDraw_glow(moved.x, moved.y, 170.0f + 110.0f * reach + 50.0f * pulse, fade(0xFFD27800, power * (0.55f + 0.45f * pulse)));
    if (steps >= 2) {
        drawPull(moved.x, moved.y, timer, clamp(0.4f * steps - 0.4f));
    }
    cardDraw_card(card, place, &moved, frame, 0);
    drawDark(0.8f * (1.0f - reach) * (1.0f - 0.5f * pulse));
    drawCracks(moved.x, moved.y, reach * (1.0f - collapse), 0.75f + 0.25f * pulse);
    if (steps == CRACK_STEPS) {
        drawFlash(0.5f * pulse * pulse);
    }
}

// Returns for how many frames to rumble
static int updateBreak(int timer) {
    int step = (timer - CRACK_START) / CRACK_STEP;

    if (timer >= CRACK_START && step < CRACK_STEPS && (timer - CRACK_START) % CRACK_STEP == 0) {
        playHigher(MENU_SFX_TALLY_TICK, step / (f32)CRACK_STEPS);
        if (step >= 2) {
            playHigher(MENU_SFX_SCORE_UPDATE, 0.5f * (step - 1));
        }
        return 8 + 5 * step;
    }
    return 0;
}

// ---- The climb ----

static int getBlowCount(CARD_KIND kind) {
    return kind - CARD_FOIL;
}

static int getDarkFrames(const Card* card) {
    return isGreatest(card) ? BREAK_FRAMES : DARK_FRAMES;
}

// The frame of a blow of the climb, from 0 on
static int getBlowFrame(const Card* card, int blow) {
    return blow * STEP_FRAMES + (blow >= getBlowCount(CARD_ALL_STAR) ? getDarkFrames(card) : 0);
}

int cardFanfare_getClimbFrames(const Card* card) {
    return getBlowFrame(card, getBlowCount((CARD_KIND)card->kind) - 1) + STEP_FRAMES;
}

int cardFanfare_updateClimb(const Card* card, int timer) {
    CARD_KIND kind = (CARD_KIND)card->kind;
    int i;

    for (i = 0; i < getBlowCount(kind); i++) {
        if (timer == getBlowFrame(card, i) + 1) {
            playHigher(MENU_SFX_MINIGAME_START, 0.5f * i);
            if (i > 0) {
                playModsMenuSound(MENU_SFX_MINIGAME_END);
            }
            return 14 + 12 * i;
        }
    }
    if (kind == CARD_LEGEND) {
        int dark = timer - getBlowFrame(card, 2) + getDarkFrames(card);

        if (isGreatest(card)) {
            return updateBreak(dark);
        }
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
    int dark = kind == CARD_LEGEND ? timer - getBlowFrame(card, 2) + getDarkFrames(card) : -1;
    BOOL isDark = dark >= 0 && dark < getDarkFrames(card);
    int since = NO_BLOW;
    f32 power;
    f32 pulse;
    u32 color;
    int i;

    for (i = 0; i < getBlowCount(kind); i++) {
        if (timer >= getBlowFrame(card, i)) {
            since = timer - getBlowFrame(card, i);
            shown = (CARD_KIND)(CARD_IN_FORM + i);
        }
    }
    power = shown - CARD_FOIL;
    pulse = clamp(1.0f - since / 24.0f);
    moved.turn = PI;
    drawDark(0.93f);
    if (isDark && isGreatest(card)) {
        drawBreak(card, place, pose, dark, frame);
        return;
    }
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
    color = shown == CARD_LEGEND && isGreatest(card) ? getGold(1) : getLight(shown, frame);
    if (shown >= CARD_ALL_STAR) {
        drawBeams(shown == CARD_LEGEND ? 8 : 5, frame, color, 0.8f);
    }
    if (shown == CARD_LEGEND) {
        drawPrism(moved.x, moved.y, frame, 0.6f + 0.4f * pulse, isGreatest(card));
        if (isGreatest(card)) {
            drawWarp(moved.x, moved.y, frame, 1.0f);
            drawHalo(moved.x, moved.y, frame, easeOut(since / 20.0f), 0.9f);
        }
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
    if (shown == CARD_LEGEND && isGreatest(card)) {
        drawShards(moved.x, moved.y, since);
    }
    drawFlash((0.45f + 0.18f * power) * (1.0f - since / (5.0f + 3.0f * power)));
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

int cardFanfare_updateShow(const Card* card, int since) {
    if (isGreatest(card) && since > 0 && since % FIREWORK_FRAMES == 0) {
        playModsMenuSound(MENU_SFX_MINIGAME_END);
        return 5;
    }
    return 0;
}

void cardFanfare_drawBehind(const Card* card, const CardPose* pose, int since, int frame, f32 strength) {
    CARD_KIND kind = (CARD_KIND)card->kind;
    u32 color = isGreatest(card) ? getGold(1) : getLight(kind, frame);
    f32 pulse = since < 0 ? 0.0f : clamp(1.0f - since / 40.0f);
    int i;

    if (kind >= CARD_ALL_STAR) {
        drawBeams(kind == CARD_LEGEND ? 8 : 5, frame, color, 0.9f * strength);
    }
    if (kind == CARD_LEGEND) {
        drawPrism(pose->x, pose->y, frame, (0.65f + 0.35f * pulse) * strength, isGreatest(card));
        if (isGreatest(card)) {
            drawWarp(pose->x, pose->y, frame, strength);
            drawHalo(pose->x, pose->y, frame, 1.0f + 0.25f * pulse, strength);
            drawFireworks(since, strength);
        }
    } else if (kind >= CARD_IN_FORM) {
        cardDraw_rays(pose->x, pose->y, 560.0f, 0.007f * frame, fade(color, (0.45f + 0.4f * pulse) * strength));
    }
    cardDraw_glow(pose->x, pose->y, 230.0f + 120.0f * pulse, fade(getGlow(kind), 0.8f * strength));
    for (i = 0; i < (kind == CARD_FOIL ? 1 : kind); i++) {
        drawRing(pose->x, pose->y, since - 9 * i, kind == CARD_FOIL ? 170.0f : 430.0f,
                 isGreatest(card) ? getGold(i) : getLight(kind, frame + 20 * i));
    }
}

void cardFanfare_drawInFront(const Card* card, const CardPose* pose, int since, int frame, f32 strength) {
    CARD_KIND kind = (CARD_KIND)card->kind;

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
            drawBolts(pose->x, pose->y, 6, frame, isGreatest(card) ? getGold(2) : getLight(kind, frame), since < 0 ? 0.8f : 1.0f - since / 34.0f);
        }
    }
}

void cardFanfare_drawName(CARD_KIND kind, f32 y, int since) {
    f32 size = kind == CARD_LEGEND ? 56.0f : kind == CARD_ALL_STAR ? 46.0f : 40.0f;
    f32 shake = since > NAME_IN_FRAMES && since < 26 ? 0.35f * (26 - since) * sin(1.8f * since) : 0.0f;

    screenDraw_setAlpha((int)(255.0f * clamp(since / 4.0f)));
    bigLetters_draw(cardDraw_getKindName(kind), 320.0f + shake, y, size * (3.2f - 2.2f * easeOut(since / (f32)NAME_IN_FRAMES)), &nameTexts[kind]);
    screenDraw_setAlpha(255);
}

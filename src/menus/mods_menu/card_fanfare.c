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
#define SHINE_RAYS 26
#define FLAMES 96
#define CARD_FLAMES 84
#define BANK_BULBS 12 // of one of the two banks of stadium lights
#define BANK_X 78.0f
#define BANK_Y 66.0f
#define FLYING_STARS 14
#define FLYING_STAR_FRAMES 60
#define ORBITS 3
#define ORBIT_PARTS 20
#define FOIL_BARS 7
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

// A soft ray of light out of a point. `width` is an angle, at its end.
static void drawRay(f32 x, f32 y, f32 angle, f32 width, f32 length, u32 color, f32 strength) {
    f32 middle = 0.4f * length;
    f32 along = 0.62f * length;
    f32 across = 0.8f * width * length;
    Vec points[4];
    u32 colors[4];
    int i;

    for (i = 0; i < 4; i++) {
        f32 far = middle + (i == 0 || i == 3 ? -along : along);
        f32 side = (i < 2 ? -across : across) * (i == 0 || i == 3 ? 0.45f : 1.0f);

        setPoint(&points[i], x + far * cos(angle) - side * sin(angle), y + far * sin(angle) + side * cos(angle));
        colors[i] = fade(color, strength);
    }
    screenDraw_shape(points, colors, cardPictures_getGlow());
}

static void drawDark(f32 alpha) {
    screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, fade(DARKNESS, alpha));
}

static void drawFlash(f32 alpha) {
    if (alpha > 0.0f) {
        alpha = clamp(alpha);
        screenDraw_setLight(TRUE);
        screenDraw_rect(0.0f, 0.0f, 640.0f, 448.0f, fade(0xFFF6E600, alpha * alpha));
        screenDraw_setLight(FALSE);
    }
}

// Rays of light in two layers that turn against each other, no two alike
void cardFanfare_drawShine(f32 x, f32 y, int frame, u32 color, f32 strength) {
    int i;

    screenDraw_setLight(TRUE);
    for (i = 0; i < SHINE_RAYS; i++) {
        BOOL isWide = i % 3 == 0;
        f32 middle = 2.0f * PI * (i + 0.8f * scatter(i + 1000)) / SHINE_RAYS + (isWide ? 0.004f : -0.0065f) * frame;
        f32 width = isWide ? 0.1f + 0.08f * scatter(i + 1040) : 0.018f + 0.03f * scatter(i + 1040);
        f32 length = 330.0f + 230.0f * scatter(i + 1080);
        f32 bright = (isWide ? 0.3f : 0.55f) * (0.7f + 0.3f * sin(0.05f * frame + 2.3f * i));

        drawRay(x, y, middle, 1.8f * width, 1.2f * length, color, 1.6f * bright * strength);
    }
    screenDraw_setLight(FALSE);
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
        colors[1] = colors[2] = fade(mix(color, 0xFFFFFF00, 0.3f), 0.6f * (1.0f - way));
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

        drawRay(x, y, middle, 1.9f * width, 640.0f, color, alpha);
    }
}

// Spotlights from below that sweep over the screen and meet behind the card
static void drawBeams(int count, int frame, u32 color, f32 strength) {
    int i;

    for (i = 0; i < count; i++) {
        f32 foot = 640.0f * (i + 0.5f) / count;
        f32 lean = (320.0f - foot) * 0.7f + 150.0f * sin(0.028f * frame + 1.9f * i);
        int side;

        for (side = -1; side <= 1; side += 2) {
            Vec points[4];
            u32 colors[4];

            setPoint(&points[0], foot, 460.0f);
            setPoint(&points[1], foot + lean, -30.0f);
            setPoint(&points[2], foot + lean + 66.0f * side, -30.0f);
            setPoint(&points[3], foot + 12.0f * side, 460.0f);
            colors[0] = fade(mix(color, 0xFFFFFF00, 0.4f), 0.6f * strength);
            colors[1] = colors[2] = colors[3] = fade(color, 0.0f);
            screenDraw_shape(points, colors, NULL);
        }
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
            screenDraw_setLight(FALSE);
            screenDraw_rect(x, 480.0f * way - 16.0f, 2.0f + size * __fabs(sin(0.12f * frame + i)), size,
                            fade(i % 4 == 1 ? 0xFFF3B800 : 0xF2B42C00, 2.0f * alpha));
            screenDraw_setLight(TRUE);
        }
    }
}

// ---- An In-Form is on fire ----

static u32 getFire(f32 way) {
    return way < 0.35f ? mix(0xFFD88000, 0xFF8A1C00, way / 0.35f) : mix(0xFF8A1C00, 0xB4180600, (way - 0.35f) / 0.65f);
}

static void setGlowBox(Vec* points, f32 x, f32 y, f32 halfWidth, f32 halfHeight) {
    setPoint(&points[0], x - halfWidth, y - halfHeight);
    setPoint(&points[1], x - halfWidth, y + halfHeight);
    setPoint(&points[2], x + halfWidth, y + halfHeight);
    setPoint(&points[3], x + halfWidth, y - halfHeight);
}

// One tongue of fire that rises, gets thinner and goes out
static void drawFlame(int i, f32 x, f32 y, f32 height, f32 size, int frame, f32 strength) {
    f32 way = frame * (0.014f + 0.012f * scatter(3 * i + 1200)) + scatter(3 * i + 1201);
    Vec points[4];
    u32 colors[4];

    way -= (int)way;
    setGlowBox(points, x + 11.0f * sin(0.09f * frame + 1.7f * i) * way, y - height * way, size * (0.95f - 0.7f * way), size * (1.35f - 0.5f * way));
    colors[0] = colors[1] = colors[2] = colors[3] = fade(getFire(way), strength * clamp(6.0f * way) * (1.0f - way));
    screenDraw_shape(points, colors, cardPictures_getGlow());
}

// Walls of fire to the left and right, and flames that lick out from behind the card
static void drawFire(const CardPose* pose, int frame, f32 strength) {
    f32 width = 0.36f * pose->height * __fabs(cos(pose->turn));
    int i;

    for (i = 0; i < FLAMES; i++) {
        f32 x = 660.0f * (i + scatter(i + 1300)) / FLAMES - 10.0f;
        f32 side = __fabs(x - 320.0f) / 320.0f;

        drawFlame(i, x, 462.0f, 90.0f + 270.0f * side * side * (0.6f + 0.4f * scatter(i + 1400)), 46.0f + 36.0f * side, frame,
                  0.8f * strength);
    }
    for (i = 0; i < CARD_FLAMES; i++) {
        f32 across = 2.0f * scatter(i + 1500) - 1.0f;
        f32 y = i % 2 == 0 ? pose->y - 0.42f * pose->height : pose->y + (0.9f * scatter(i + 1600) - 0.4f) * pose->height;

        if (i % 2 != 0) {
            across = across < 0.0f ? -1.0f : 1.0f; // along the sides
        }
        drawFlame(i + 100, pose->x + across * width, y, 80.0f + 50.0f * scatter(i + 1700), 36.0f, frame, 0.75f * strength);
    }
}

// ---- An All-Star plays at night, under the lights ----

// The lights of a stadium in the two upper corners. Each bank goes on with a flash; `since` is NO_BLOW once they are on.
static void drawStadiumLights(const CardPose* pose, int since, int frame, f32 strength) {
    int bank;
    int i;

    for (bank = 0; bank < 2; bank++) {
        f32 side = bank == 0 ? -1.0f : 1.0f;
        f32 x = bank == 0 ? BANK_X : 640.0f - BANK_X;
        int age = since - 12 * bank;
        f32 bright = age < 0 ? 0.0f : strength * (1.0f + 0.8f * clamp(1.0f - age / 14.0f));

        if (age >= 0 && age < 10 && age % 4 == 2) {
            bright *= 0.35f; // it flickers as it goes on
        }
        for (i = 0; i < 3; i++) {
            // A cone of light on the card and what is around it
            f32 aim = 60.0f * sin(0.016f * frame + 2.1f * i + bank);
            Vec points[4];
            u32 colors[4];

            setPoint(&points[0], x - 40.0f, BANK_Y + side * 8.0f);
            setPoint(&points[1], pose->x + aim - 60.0f - 46.0f * i, 470.0f);
            setPoint(&points[2], pose->x + aim + 60.0f + 46.0f * i, 470.0f);
            setPoint(&points[3], x + 40.0f, BANK_Y - side * 8.0f);
            colors[0] = colors[3] = fade(0xBCD8FF00, 0.26f * bright);
            colors[1] = colors[2] = fade(0x3C78FF00, 0.02f * bright);
            screenDraw_shape(points, colors, NULL);
        }
        cardDraw_glow(x, BANK_Y, 150.0f, fade(0x4A90FF00, 0.8f * bright));
        for (i = 0; i < BANK_BULBS; i++) {
            f32 bulbX = x + 25.0f * (i % 4 - 1.5f);
            f32 bulbY = BANK_Y + 20.0f * (i / 4 - 1.0f) - side * 5.0f * (i % 4 - 1.5f);

            cardDraw_glow(bulbX, bulbY, 19.0f, fade(0xA8CCFF00, bright));
            cardDraw_glow(bulbX, bulbY, 9.0f, fade(0xFFFFFF00, bright));
        }
        drawStar(x, BANK_Y, 120.0f + 10.0f * sin(0.11f * frame + bank), fade(0xC8E0FF00, 0.4f * bright));
    }
}

static void drawFivePoints(f32 x, f32 y, f32 reach, f32 angle, u32 rgba) {
    int i;

    for (i = 0; i < 5; i++) {
        f32 tip = angle + 0.4f * PI * i;
        Vec2f points[4];

        points[0].x = x;
        points[0].y = y;
        points[1].x = x + 0.42f * reach * cos(tip - 0.2f * PI);
        points[1].y = y + 0.42f * reach * sin(tip - 0.2f * PI);
        points[2].x = x + reach * cos(tip);
        points[2].y = y + reach * sin(tip);
        points[3].x = x + 0.42f * reach * cos(tip + 0.2f * PI);
        points[3].y = y + 0.42f * reach * sin(tip + 0.2f * PI);
        screenDraw_quad(points, rgba);
    }
}

// Stars that fly out from behind the card
static void drawFlyingStars(f32 x, f32 y, int since) {
    int i;

    for (i = 0; i < FLYING_STARS && since >= 0; i++) {
        f32 way = (since - 9 * (i % 2)) / (f32)FLYING_STAR_FRAMES;
        f32 angle = 2.0f * PI * i / FLYING_STARS + 0.5f * way;
        f32 reach = 90.0f + 330.0f * easeOut(way);

        if (way > 0.0f && way < 1.0f) {
            drawFivePoints(x + reach * cos(angle), y + reach * sin(angle), i % 2 == 0 ? 22.0f : 15.0f, 3.0f * way + i,
                           fade(i % 2 == 0 ? 0xFFFFFF00 : 0x5AA0FF00, 0.9f * (1.0f - way * way)));
        }
    }
}

// The cameras of the crowd
static void drawCameras(int frame, f32 strength) {
    int i;

    for (i = 0; i < 9; i++) {
        int time = frame + 17 * i;
        f32 way = time % 38 / 9.0f;
        int seed = 40 * i + time / 38 % 40;

        if (way < 1.0f) {
            f32 x = 640.0f * scatter(seed + 1800);
            f32 y = 330.0f + 104.0f * scatter(seed + 2300);

            cardDraw_glow(x, y, 26.0f, fade(0xA8CCFF00, strength * (1.0f - way)));
            drawStar(x, y, 17.0f, fade(0xFFFFFF00, strength * (1.0f - way)));
        }
    }
}

// ---- Ribbons of light that fly around the card of a Legend, half of the time behind it ----

static void drawOrbits(const CardPose* pose, int frame, BOOL isGold, BOOL isFront, f32 strength) {
    int ribbon;
    int i;

    for (ribbon = 0; ribbon < ORBITS; ribbon++) {
        f32 lean = PI * (ribbon - 1) / 3.2f;
        f32 oldX = 0.0f;
        f32 oldY = 0.0f;

        for (i = 0; i <= ORBIT_PARTS; i++) {
            f32 angle = 0.075f * frame + 2.0f * PI / ORBITS * ribbon - 0.1f * i;
            f32 across = 0.86f * pose->height * cos(angle);
            f32 down = 0.2f * pose->height * sin(angle);
            f32 x = pose->x + across * cos(lean) - down * sin(lean);
            f32 y = pose->y + across * sin(lean) + down * cos(lean);
            f32 left = 1.0f - i / (f32)ORBIT_PARTS;
            u32 color = isGold ? getGold(ribbon) : getLight(CARD_LEGEND, 27 * ribbon + 2 * i + frame);

            if ((sin(angle) > 0.0f) == isFront) {
                if (i == 0) {
                    cardDraw_glow(x, y, 24.0f, fade(color, strength));
                    drawStar(x, y, 22.0f, fade(0xFFFFFF00, strength));
                } else {
                    drawLine(oldX, oldY, x, y, 5.0f * left, fade(color, 0.5f * strength * left));
                    drawLine(oldX, oldY, x, y, 1.6f * left, fade(mix(color, 0xFFFFFF00, 0.7f), strength * left));
                }
            }
            oldX = x;
            oldY = y;
        }
    }
}

// ---- A foil throws its colors on everything around it ----

static void drawFoilBars(f32 x, f32 y, int since, f32 strength) {
    f32 way = since / 70.0f;
    int i;

    for (i = 0; i < FOIL_BARS && way >= 0.0f && way < 1.0f; i++) {
        f32 place = x + 130.0f * (i - FOIL_BARS / 2) * (0.35f + easeOut(way));
        u32 color = getLight(CARD_LEGEND, 80 * i / FOIL_BARS + since);
        f32 bright = 0.75f * strength * clamp(8.0f * way) * (1.0f - way);
        int half;

        // Each fades to both of its sides.
        for (half = -1; half <= 1; half += 2) {
            Vec points[4];
            u32 colors[4];

            setPoint(&points[0], place + 90.0f, y - 300.0f);
            setPoint(&points[1], place - 90.0f, y + 300.0f);
            setPoint(&points[2], place - 90.0f + 48.0f * half, y + 300.0f);
            setPoint(&points[3], place + 90.0f + 48.0f * half, y - 300.0f);
            colors[0] = colors[1] = fade(color, bright);
            colors[2] = colors[3] = fade(color, 0.0f);
            screenDraw_shape(points, colors, NULL);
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
        screenDraw_setLight(TRUE);
        drawStar(pose->x, pose->y, 26.0f + 60.0f * left, 0xFFFFFFFF);
        cardDraw_glow(pose->x, pose->y, 40.0f, 0xFFE9A8C0);
        screenDraw_setLight(FALSE);
        return;
    }
    moved.turn = PI;
    moved.x += 5.0f * reach * sin(1.9f * timer) * (0.35f + pulse);
    moved.y += 4.0f * reach * sin(2.7f * timer) * (0.35f + pulse);
    moved.tilt = 0.05f * reach * pulse * sin(1.5f * timer);
    moved.height *= (0.86f + 0.12f * reach + 0.06f * pulse) * (1.0f - collapse * collapse);
    cardFanfare_drawShine(moved.x, moved.y, 2 * frame, 0xFFB43200, power * (0.5f + 0.5f * pulse));
    screenDraw_setLight(TRUE);
    cardDraw_glow(moved.x, moved.y, 170.0f + 110.0f * reach + 50.0f * pulse, fade(0xFFD27800, power * (0.55f + 0.45f * pulse)));
    if (steps >= 2) {
        drawPull(moved.x, moved.y, timer, clamp(0.4f * steps - 0.4f));
    }
    screenDraw_setLight(FALSE);
    cardDraw_card(card, place, &moved, frame, 0);
    drawDark(0.8f * (1.0f - reach) * (1.0f - 0.5f * pulse));
    screenDraw_setLight(TRUE);
    drawCracks(moved.x, moved.y, reach * (1.0f - collapse), 0.75f + 0.25f * pulse);
    screenDraw_setLight(FALSE);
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
            playHigher(MENU_SFX_CONFIRM, 0.5f * i);
            if (i > 0) {
                playModsMenuSound(MENU_SFX_SCORE_UPDATE);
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

// What is around the card of a kind. `since` counts from its last blow.
static void drawWorld(const Card* card, CARD_KIND kind, const CardPose* pose, int since, int frame, f32 strength) {
    BOOL isGold = isGreatest(card);

    screenDraw_setLight(TRUE);
    switch (kind) {
    case CARD_IN_FORM:
        drawFire(pose, frame, strength);
        break;
    case CARD_ALL_STAR:
        drawStadiumLights(pose, since, frame, strength);
        drawCameras(frame, strength);
        break;
    case CARD_LEGEND:
        drawPrism(pose->x, pose->y, frame, strength, isGold);
        if (isGold) {
            drawWarp(pose->x, pose->y, frame, strength);
        } else {
            drawBeams(8, frame, getLight(CARD_LEGEND, frame), 0.7f * strength);
        }
        drawOrbits(pose, frame, isGold, FALSE, strength);
        break;
    default:
        break;
    }
    screenDraw_setLight(FALSE);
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
        screenDraw_setLight(TRUE);
        cardDraw_glow(moved.x, moved.y, 220.0f, fade(0xC8D8FF00, 0.7f * glow));
        screenDraw_setLight(FALSE);
        cardDraw_card(card, place, &moved, frame, 0);
        drawDark(0.86f - 0.5f * glow);
        return;
    }
    moved.x += (3.0f + 4.0f * power) * pulse * sin(1.9f * since);
    moved.y += (2.0f + 3.0f * power) * pulse * sin(2.6f * since);
    moved.tilt = 0.03f * power * pulse * sin(1.5f * since);
    moved.height *= 1.0f + 0.12f * power * pulse;
    color = shown == CARD_LEGEND && isGreatest(card) ? getGold(1) : getLight(shown, frame);
    drawWorld(card, shown, &moved, since, frame, 0.75f + 0.25f * pulse);
    screenDraw_setLight(TRUE);
    cardDraw_glow(moved.x, moved.y, 200.0f + 40.0f * power + 90.0f * pulse, fade(getGlow(shown), 0.45f + 0.35f * pulse));
    if (shown == CARD_ALL_STAR) {
        drawFlyingStars(moved.x, moved.y, since);
    }
    for (i = 0; i < shown - CARD_FOIL; i++) {
        drawRing(moved.x, moved.y, since - 7 * i, 420.0f, color);
    }
    screenDraw_setLight(FALSE);
    cardDraw_card(card, place, &moved, frame, 0);
    screenDraw_setLight(TRUE);
    if (shown == CARD_LEGEND) {
        drawOrbits(&moved, frame, isGreatest(card), TRUE, 1.0f);
        drawBolts(moved.x, moved.y, 5, frame, color, 0.35f + 0.65f * pulse);
        drawAir(CARD_LEGEND, frame, 0.6f);
    }
    drawBurst(moved.x, moved.y, since, 14 * (shown - CARD_FOIL), shown);
    screenDraw_setLight(FALSE);
    if (shown == CARD_LEGEND && isGreatest(card)) {
        drawShards(moved.x, moved.y, since);
    }
    drawFlash((0.6f + 0.2f * power) * (1.0f - since / (8.0f + 4.0f * power)));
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
        playModsMenuSound(MENU_SFX_SCORE_UPDATE);
        return 5;
    }
    return 0;
}

void cardFanfare_drawBehind(const Card* card, const CardPose* pose, int since, int frame, f32 strength) {
    CARD_KIND kind = (CARD_KIND)card->kind;
    f32 pulse = since < 0 ? 0.0f : clamp(1.0f - since / 40.0f);
    int i;

    if (kind == CARD_FOIL) {
        drawDark(0.7f * strength * clamp(since / 5.0f)); // the colors need some dark
    }
    drawWorld(card, kind, pose, NO_BLOW, frame, strength);
    screenDraw_setLight(TRUE);
    if (isGreatest(card)) {
        drawHalo(pose->x, pose->y, frame, 1.0f + 0.25f * pulse, strength);
        drawFireworks(since, strength);
    } else if (kind == CARD_ALL_STAR) {
        drawFlyingStars(pose->x, pose->y, since);
    } else if (kind == CARD_FOIL) {
        drawFoilBars(pose->x, pose->y, since, strength);
    }
    cardDraw_glow(pose->x, pose->y, 220.0f + 130.0f * pulse, fade(getGlow(kind), (0.4f + 0.4f * pulse) * strength));
    for (i = 0; i < (kind == CARD_FOIL ? 1 : kind); i++) {
        drawRing(pose->x, pose->y, since - 9 * i, kind == CARD_FOIL ? 170.0f : 430.0f,
                 isGreatest(card) ? getGold(i) : getLight(kind, frame + 20 * i));
    }
    screenDraw_setLight(FALSE);
}

// What comes with a usual card: a ring in its color, with some sparks if it is a better one
void cardFanfare_drawPop(f32 x, f32 y, int since, int sparks, u32 color) {
    int i;

    screenDraw_setLight(TRUE);
    drawRing(x, y, since, 30.0f + 14.0f * sparks, color);
    for (i = 0; i < sparks; i++) {
        f32 way = since / (26.0f + 16.0f * scatter(i + 60));
        f32 angle = 2.0f * PI * (i + scatter(i + 80)) / sparks;
        f32 reach = 90.0f + 110.0f * easeOut(way) * (0.6f + 0.4f * scatter(i + 90));

        if (way > 0.0f && way < 1.0f) {
            drawStar(x + 0.85f * reach * cos(angle), y + 1.15f * reach * sin(angle), 13.0f * (1.0f - way) + 4.0f, fade(mix(color, 0xFFFFFF00, 0.5f), 1.0f - way));
        }
    }
    screenDraw_setLight(FALSE);
}

void cardFanfare_drawInFront(const Card* card, const CardPose* pose, int since, int frame, f32 strength) {
    CARD_KIND kind = (CARD_KIND)card->kind;

    screenDraw_setLight(TRUE);
    if (kind >= CARD_IN_FORM) {
        drawAir(kind, frame, strength);
    }
    if (kind == CARD_LEGEND) {
        drawOrbits(pose, frame, isGreatest(card), TRUE, strength);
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
    screenDraw_setLight(FALSE);
}

void cardFanfare_drawName(CARD_KIND kind, f32 y, int since) {
    f32 size = kind == CARD_LEGEND ? 56.0f : kind == CARD_ALL_STAR ? 46.0f : 40.0f;
    f32 shake = since > NAME_IN_FRAMES && since < 26 ? 0.35f * (26 - since) * sin(1.8f * since) : 0.0f;

    screenDraw_setAlpha((int)(255.0f * clamp(since / 4.0f)));
    bigLetters_draw(cardDraw_getKindName(kind), 320.0f + shake, y, size * (3.2f - 2.2f * easeOut(since / (f32)NAME_IN_FRAMES)), &nameTexts[kind]);
    screenDraw_setAlpha(255);
}

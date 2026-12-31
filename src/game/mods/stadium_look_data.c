#include "game/mods/stadium_looks.h"
#include "mssbTypes.h"

#define WHOLE_RANGE 0.0f, 1.0f

const StadiumClouds stadiumClouds[LOOK_STADIUM_COUNT] = {
    { 1, 8, -1.0f, 20.0f, 1.0f }, // Mario Stadium
    { 1, 8, 4.0f, 28.0f, 1.0f },  // Bowser's Castle
    { 36, 5, 0.0f, 40.0f, 1.0f }, // Wario Palace
    { 1, 8, -2.0f, 24.0f, 1.0f }, // Yoshi Park
    { 1, 8, 4.0f, 27.0f, 1.0f },  // Peach Garden
    { 37, 8, 9.0f, 45.0f, 1.0f }, // DK Jungle
    { 7, 3, -1.0f, 22.0f, 1.0f }, // Pianta Pinthouse
    { 18, 3, 1.0f, 22.0f, 1.0f }, // Hammer Bros. Toolshed
    { 0 },                        // Luigi's Mansion has one look
    { 5, 6, 1.0f, 31.0f, 0.68f }, // Toadsworth's Ballyard
    { 5, 6, 5.0f, 57.0f, 0.93f }, // Dry Bones Boneyard
};

static const LookPaint warioNight[] = {
    { 26, PAINT_GLOWS, WHOLE_RANGE, 0.6f, { 0.0f }, { 0.4f, 0.24f, 0.08f } }, // windows and towers lit from inside
    { 6, PAINT_GLOWS, WHOLE_RANGE, 0.6f, { 0.0f }, { 0.4f, 0.24f, 0.08f } },
    { 25, PAINT_GLOWS, WHOLE_RANGE, 0.6f, { 0.0f }, { 0.4f, 0.24f, 0.08f } },
    { 27, PAINT_GLOWS, WHOLE_RANGE, 0.6f, { 0.0f }, { 0.4f, 0.24f, 0.08f } },
};

static const LookPaint yoshiNight[] = {
    { 72, PAINT_GLOWS, WHOLE_RANGE, 0.4f, { 0.0f }, { 0.6f, 0.4f, 0.15f } }, // the houses' windows
};

// Autumn
static const LookPaint yoshiSecond[] = {
    { 3, 0, WHOLE_RANGE, 0.45f, { 0.784f, 0.644f, 0.231f }, { 0.0f } }, // the grass
    { 5, 0, WHOLE_RANGE, 0.45f, { 0.784f, 0.644f, 0.231f }, { 0.0f } },
    { 6, 0, WHOLE_RANGE, 0.45f, { 0.784f, 0.644f, 0.231f }, { 0.0f } },
    { 21, 0, WHOLE_RANGE, 1.0f, { 0.0f }, { 0.0f } },
    { 26, 0, WHOLE_RANGE, 1.0f, { 0.0f }, { 0.0f } },
    { 81, 0, WHOLE_RANGE, 1.0f, { 0.0f }, { 0.0f } },
    { PAINT_ALL,
      PAINT_IF_GREEN | PAINT_VARIES,
      WHOLE_RANGE,
      0.0f,
      { 1.76f, 0.75f, 0.18f },
      { 1.8f, 1.12f, 0.27f } }, // leaves
};

static const LookPaint peachNight[] = {
    { 38, PAINT_GLOWS, 0.0f, 0.42f, 0.0f, { 0.0f }, { 1.4f, 0.9f, 0.35f } }, // the castle's windows
};

// Cherry blossom
static const LookPaint peachSecond[] = {
    { 90, 0, WHOLE_RANGE, 0.0f, { 2.4f, 1.38f, 1.75f }, { 0.186f, 0.12f, 0.144f } },
    { 91, 0, WHOLE_RANGE, 0.0f, { 2.4f, 1.38f, 1.75f }, { 0.186f, 0.12f, 0.144f } },
    { 54, 0, WHOLE_RANGE, 0.0f, { 2.4f, 1.38f, 1.75f }, { 0.186f, 0.12f, 0.144f } },
};

static const LookPaint pinthouseNight[] = {
    { 28, PAINT_GLOWS | PAINT_IF_WARM, 0.6f, 1.0f, 0.95f, { 0.0f }, { 0.0f } }, // the signs, the boards and the bulbs
    { 31, PAINT_GLOWS, WHOLE_RANGE, 0.95f, { 0.0f }, { 0.0f } },
    { 40, PAINT_GLOWS, WHOLE_RANGE, 0.95f, { 0.0f }, { 0.0f } },
    { 47, PAINT_GLOWS, WHOLE_RANGE, 0.95f, { 0.0f }, { 0.0f } },
    { 34, PAINT_GLOWS, WHOLE_RANGE, 0.95f, { 0.0f }, { 0.0f } },
    { 4, PAINT_GLOWS, WHOLE_RANGE, 0.9f, { 0.0f }, { 0.0f } },
    { 5, PAINT_GLOWS, WHOLE_RANGE, 0.9f, { 0.0f }, { 0.0f } },
    { 46, PAINT_GLOWS, WHOLE_RANGE, 0.8f, { 0.0f }, { 0.0f } },
};

static const LookPaint toolshedNight[] = {
    { PAINT_ALL, PAINT_IF_WARM, 0.55f, 1.0f, 1.7f, { 0.0f }, { 0.0f } },
    { PAINT_ALL, 0, 0.7f, 1.0f, 0.0f, { 2.2f, 2.0f, 1.3f }, { 0.0f } },
};

// Ivy and elms in the fall
static const LookPaint ballyardSecond[] = {
    { 22, 0, WHOLE_RANGE, 0.0f, { 2.2f, 0.72f, 0.3f }, { 0.0f } },
    { 20, 0, WHOLE_RANGE, 0.0f, { 2.2f, 0.72f, 0.3f }, { 0.0f } },
    { 42, PAINT_IF_GREEN, WHOLE_RANGE, 0.0f, { 1.9f, 1.05f, 0.3f }, { 0.0f } },
};

static const LookPaint ballyardNight[] = {
    { 39, PAINT_GLOWS | PAINT_IF_WARM, 0.62f, 1.0f, 1.0f, { 0.0f }, { 0.0f } }, // the houses' windows
    { 40, PAINT_GLOWS | PAINT_IF_WARM, 0.62f, 1.0f, 1.0f, { 0.0f }, { 0.0f } },
    { 41, PAINT_GLOWS | PAINT_IF_WARM, 0.62f, 1.0f, 1.0f, { 0.0f }, { 0.0f } },
    { 33, PAINT_GLOWS | PAINT_IF_WARM, 0.55f, 1.0f, 1.0f, { 0.0f }, { 0.0f } }, // the club's
    { 4, PAINT_GLOWS, WHOLE_RANGE, 0.9f, { 0.0f }, { 0.0f } }, // the scoreboard and its clock
    { 30, PAINT_GLOWS, WHOLE_RANGE, 0.9f, { 0.0f }, { 0.0f } },
    { 31, PAINT_GLOWS, WHOLE_RANGE, 0.9f, { 0.0f }, { 0.0f } },
};

static const LookPaint boneyardNight[] = {
    { 24, PAINT_GLOWS, WHOLE_RANGE, 1.0f, { 0.0f }, { 0.0f } }, // the dragon's eyes
    { 4, PAINT_GLOWS, WHOLE_RANGE, 0.9f, { 0.0f }, { 0.0f } }, // the scoreboard
};

static const LookLight bowsersCastleNightLights[] = {
    { { -33.0f, 14.0f, 95.0f }, 26.0f, { 1.3f, 0.6f, 0.2f } },
    { { 33.0f, 14.0f, 95.0f }, 26.0f, { 1.3f, 0.6f, 0.2f } },
    { { -60.0f, 14.0f, 70.0f }, 26.0f, { 1.3f, 0.6f, 0.2f } },
    { { 60.0f, 14.0f, 70.0f }, 26.0f, { 1.3f, 0.6f, 0.2f } },
};

static const LookGlow bowsersCastleNightGlows[] = {
    { { -33.0f, 16.0f, 95.0f }, 4.5f, 0xFF8C33F2 },
    { { 33.0f, 16.0f, 95.0f }, 4.5f, 0xFF8C33F2 },
    { { -60.0f, 14.0f, 70.0f }, 4.5f, 0xFF8C33F2 },
    { { 60.0f, 14.0f, 70.0f }, 4.5f, 0xFF8C33F2 },
};

static const LookLight bowsersCastleSecondLights[] = {
    { { -40.0f, 0.0f, 18.0f }, 34.0f, { 2.2f, 0.8f, 0.15f } },
    { { 40.0f, 0.0f, 18.0f }, 34.0f, { 2.2f, 0.8f, 0.15f } },
    { { -36.0f, 0.0f, 80.0f }, 34.0f, { 2.2f, 0.8f, 0.15f } },
    { { 36.0f, 0.0f, 80.0f }, 34.0f, { 2.2f, 0.8f, 0.15f } },
};

static const LookLight warioPalaceNightLights[] = {
    { { -17.0f, 10.0f, 96.0f }, 30.0f, { 1.7f, 0.85f, 0.3f } },
    { { 17.0f, 10.0f, 96.0f }, 30.0f, { 1.7f, 0.85f, 0.3f } },
    { { -45.0f, 10.0f, 88.0f }, 30.0f, { 1.7f, 0.85f, 0.3f } },
    { { 45.0f, 10.0f, 88.0f }, 30.0f, { 1.7f, 0.85f, 0.3f } },
    { { -62.0f, 10.0f, 62.0f }, 30.0f, { 1.7f, 0.85f, 0.3f } },
    { { 62.0f, 10.0f, 62.0f }, 30.0f, { 1.7f, 0.85f, 0.3f } },
};

static const LookGlow warioPalaceNightGlows[] = {
    { { -17.0f, 14.0f, 96.0f }, 4.0f, 0xFF8C33F2 }, { { 17.0f, 14.0f, 96.0f }, 4.0f, 0xFF8C33F2 },
    { { -45.0f, 12.0f, 88.0f }, 4.0f, 0xFF8C33F2 }, { { 45.0f, 12.0f, 88.0f }, 4.0f, 0xFF8C33F2 },
    { { -62.0f, 12.0f, 62.0f }, 4.0f, 0xFF8C33F2 }, { { 62.0f, 12.0f, 62.0f }, 4.0f, 0xFF8C33F2 },
};

static const LookLight yoshiParkNightLights[] = {
    { { -50.0f, 3.0f, 55.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
    { { -40.0f, 3.0f, 78.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
    { { -24.0f, 3.0f, 92.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
    { { -8.0f, 3.0f, 99.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
    { { 8.0f, 3.0f, 99.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
    { { 24.0f, 3.0f, 92.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
    { { 40.0f, 3.0f, 78.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
    { { 50.0f, 3.0f, 55.0f }, 20.0f, { 1.0f, 0.72f, 0.3f } },
};

static const LookGlow yoshiParkNightGlows[] = {
    { { -50.0f, 4.0f, 55.0f }, 2.5f, 0xFFCC59F2 }, { { -40.0f, 4.0f, 78.0f }, 2.5f, 0xFFCC59F2 },
    { { -24.0f, 4.0f, 92.0f }, 2.5f, 0xFFCC59F2 }, { { -8.0f, 4.0f, 99.0f }, 2.5f, 0xFFCC59F2 },
    { { 8.0f, 4.0f, 99.0f }, 2.5f, 0xFFCC59F2 },   { { 24.0f, 4.0f, 92.0f }, 2.5f, 0xFFCC59F2 },
    { { 40.0f, 4.0f, 78.0f }, 2.5f, 0xFFCC59F2 },  { { 50.0f, 4.0f, 55.0f }, 2.5f, 0xFFCC59F2 },
};

static const LookLight peachGardenNightLights[] = {
    { { -47.0f, 7.0f, 70.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
    { { 47.0f, 7.0f, 70.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
    { { -29.0f, 7.0f, 86.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
    { { 29.0f, 7.0f, 86.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
    { { -9.0f, 7.0f, 88.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
    { { 9.0f, 7.0f, 88.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
    { { -55.0f, 7.0f, 50.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
    { { 55.0f, 7.0f, 50.0f }, 24.0f, { 1.35f, 0.8f, 0.35f } },
};

static const LookGlow peachGardenNightGlows[] = {
    { { -47.0f, 7.0f, 70.0f }, 3.0f, 0xFFB859E6 }, { { 47.0f, 7.0f, 70.0f }, 3.0f, 0xFFB859E6 },
    { { -29.0f, 7.0f, 86.0f }, 3.0f, 0xFFB859E6 }, { { 29.0f, 7.0f, 86.0f }, 3.0f, 0xFFB859E6 },
    { { -9.0f, 8.0f, 88.0f }, 3.0f, 0xFFB859E6 },  { { 9.0f, 8.0f, 88.0f }, 3.0f, 0xFFB859E6 },
    { { -55.0f, 7.0f, 50.0f }, 3.0f, 0xFFB859E6 }, { { 55.0f, 7.0f, 50.0f }, 3.0f, 0xFFB859E6 },
};

static const LookLight dkJungleNightLights[] = {
    { { -13.0f, 11.0f, 110.0f }, 30.0f, { 1.9f, 0.9f, 0.3f } },
    { { 13.0f, 11.0f, 110.0f }, 30.0f, { 1.9f, 0.9f, 0.3f } },
    { { -42.0f, 11.0f, 88.0f }, 30.0f, { 1.9f, 0.9f, 0.3f } },
    { { 50.0f, 11.0f, 98.0f }, 30.0f, { 1.9f, 0.9f, 0.3f } },
    { { -60.0f, 11.0f, 60.0f }, 30.0f, { 1.9f, 0.9f, 0.3f } },
    { { 62.0f, 11.0f, 64.0f }, 30.0f, { 1.9f, 0.9f, 0.3f } },
};

static const LookGlow dkJungleNightGlows[] = {
    { { -13.0f, 13.0f, 110.0f }, 4.0f, 0xFF8C33F2 }, { { 13.0f, 13.0f, 110.0f }, 4.0f, 0xFF8C33F2 },
    { { -42.0f, 10.0f, 88.0f }, 4.0f, 0xFF8C33F2 },  { { 50.0f, 12.0f, 98.0f }, 4.0f, 0xFF8C33F2 },
    { { -60.0f, 9.0f, 60.0f }, 4.0f, 0xFF8C33F2 },   { { 62.0f, 9.0f, 64.0f }, 4.0f, 0xFF8C33F2 },
    { { -22.0f, 5.0f, 70.0f }, 0.65f, 0xBFFF4CE6 },  { { -14.0f, 8.0f, 62.0f }, 0.65f, 0xBFFF4CE6 },
    { { -30.0f, 7.0f, 80.0f }, 0.65f, 0xBFFF4CE6 },  { { 8.0f, 6.0f, 75.0f }, 0.65f, 0xBFFF4CE6 },
    { { 18.0f, 9.0f, 68.0f }, 0.65f, 0xBFFF4CE6 },   { { 28.0f, 5.0f, 78.0f }, 0.65f, 0xBFFF4CE6 },
    { { 34.0f, 8.0f, 60.0f }, 0.65f, 0xBFFF4CE6 },   { { -5.0f, 10.0f, 84.0f }, 0.65f, 0xBFFF4CE6 },
    { { -38.0f, 6.0f, 58.0f }, 0.65f, 0xBFFF4CE6 },  { { 12.0f, 4.0f, 50.0f }, 0.65f, 0xBFFF4CE6 },
    { { -16.0f, 4.0f, 44.0f }, 0.65f, 0xBFFF4CE6 },
};

static const LookLight pinthouseNightLights[] = {
    { { 0.0f, 12.0f, 112.0f }, 60.0f, { 0.7f, 0.45f, 0.25f } },
    { { -50.0f, 8.0f, 60.0f }, 30.0f, { 0.6f, 0.4f, 0.2f } },
    { { 52.0f, 10.0f, 64.0f }, 34.0f, { 0.6f, 0.4f, 0.25f } },
};

static const LookGlow pinthouseNightGlows[] = {
    { { -60.0f, 34.0f, 1.0f }, 8.0f, 0xFFF2CCE6 },   { { -74.0f, 34.0f, 57.0f }, 8.0f, 0xFFF2CCE6 },
    { { -58.0f, 34.0f, 110.0f }, 8.0f, 0xFFF2CCE6 }, { { 60.0f, 34.0f, 1.0f }, 8.0f, 0xFFF2CCE6 },
    { { 74.0f, 34.0f, 53.0f }, 8.0f, 0xFFF2CCE6 },   { { 73.0f, 34.0f, 109.0f }, 8.0f, 0xFFF2CCE6 },
    { { -58.0f, 25.0f, 104.0f }, 1.5f, 0xFF5940F2 }, { { -53.1f, 23.0f, 104.5f }, 1.5f, 0xFFD94CF2 },
    { { -48.2f, 21.0f, 105.0f }, 1.5f, 0x66E673F2 }, { { -43.3f, 19.0f, 105.5f }, 1.5f, 0x66B2FFF2 },
    { { -38.4f, 21.0f, 106.0f }, 1.5f, 0xFF5940F2 }, { { -33.5f, 23.0f, 106.5f }, 1.5f, 0xFFD94CF2 },
    { { -28.6f, 25.0f, 107.0f }, 1.5f, 0x66E673F2 }, { { -23.7f, 23.0f, 107.5f }, 1.5f, 0x66B2FFF2 },
    { { -18.8f, 21.0f, 108.0f }, 1.5f, 0xFF5940F2 }, { { -13.9f, 19.0f, 108.5f }, 1.5f, 0xFFD94CF2 },
    { { -9.0f, 21.0f, 109.0f }, 1.5f, 0x66E673F2 },  { { -4.1f, 23.0f, 109.5f }, 1.5f, 0x66B2FFF2 },
    { { 0.8f, 25.0f, 110.0f }, 1.5f, 0xFF5940F2 },   { { 5.7f, 23.0f, 109.5f }, 1.5f, 0xFFD94CF2 },
    { { 10.6f, 21.0f, 109.0f }, 1.5f, 0x66E673F2 },  { { 15.5f, 19.0f, 108.5f }, 1.5f, 0x66B2FFF2 },
    { { 20.4f, 21.0f, 108.0f }, 1.5f, 0xFF5940F2 },  { { 25.3f, 23.0f, 107.5f }, 1.5f, 0xFFD94CF2 },
    { { 30.2f, 25.0f, 107.0f }, 1.5f, 0x66E673F2 },  { { 35.1f, 23.0f, 106.5f }, 1.5f, 0x66B2FFF2 },
    { { 40.0f, 21.0f, 106.0f }, 1.5f, 0xFF5940F2 },  { { 44.9f, 19.0f, 105.5f }, 1.5f, 0xFFD94CF2 },
    { { 49.8f, 21.0f, 105.0f }, 1.5f, 0x66E673F2 },  { { 54.7f, 23.0f, 104.5f }, 1.5f, 0x66B2FFF2 },
    { { 59.6f, 25.0f, 104.0f }, 1.5f, 0xFF5940F2 },
};

static const LookLight toolshedNightLights[] = {
    { { -45.0f, 4.0f, 80.0f }, 40.0f, { 1.6f, 0.7f, 0.2f } },
    { { 0.0f, 8.0f, 104.0f }, 42.0f, { 1.2f, 0.75f, 0.35f } },
    { { 40.0f, 6.0f, 92.0f }, 34.0f, { 0.9f, 0.65f, 0.35f } },
};

static const LookGlow toolshedNightGlows[] = {
    { { -59.0f, 5.0f, 63.0f }, 4.5f, 0xFF802680 }, { { -50.6f, 5.0f, 67.6f }, 4.5f, 0xFF802680 },
    { { -42.2f, 5.0f, 72.2f }, 4.5f, 0xFF802680 }, { { -33.8f, 5.0f, 76.8f }, 4.5f, 0xFF802680 },
    { { -25.4f, 5.0f, 81.4f }, 4.5f, 0xFF802680 },
};

// The street's lamps, the lanterns on the foul poles and the light under the roofs
static const LookLight ballyardNightLights[] = {
    { { -90.3f, 3.9f, 93.5f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { -78.2f, 3.9f, 103.8f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { -65.0f, 3.9f, 112.6f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { -51.8f, 3.9f, 119.2f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { 51.8f, 3.9f, 119.2f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { 65.0f, 3.9f, 112.6f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { 78.2f, 3.9f, 103.8f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { 90.3f, 3.9f, 93.5f }, 20.0f, { 1.2f, 0.8f, 0.4f } },
    { { -65.0f, 20.6f, 65.0f }, 16.0f, { 1.1f, 0.8f, 0.45f } },
    { { 64.7f, 20.6f, 64.7f }, 16.0f, { 1.1f, 0.8f, 0.45f } },
    { { -56.0f, 11.0f, 44.0f }, 30.0f, { 0.9f, 0.65f, 0.38f } },
    { { 56.0f, 11.0f, 44.0f }, 30.0f, { 0.9f, 0.65f, 0.38f } },
    { { -56.0f, 11.0f, 14.0f }, 30.0f, { 0.9f, 0.65f, 0.38f } },
    { { 56.0f, 11.0f, 14.0f }, 30.0f, { 0.9f, 0.65f, 0.38f } },
};

// The dragon's eyes, and fire under the tar
static const LookLight boneyardNightLights[] = {
    { { -15.4f, 21.7f, 119.0f }, 12.0f, { 1.0f, 0.85f, 0.3f } }, { { -17.7f, 21.7f, 130.0f }, 10.0f, { 1.0f, 0.85f, 0.3f } },
    { { -34.0f, 4.0f, 91.0f }, 15.0f, { 1.3f, 0.6f, 0.25f } },   { { -43.0f, 4.0f, 82.0f }, 15.0f, { 1.3f, 0.6f, 0.25f } },
    { { -52.5f, 4.0f, 72.0f }, 15.0f, { 1.3f, 0.6f, 0.25f } },
};

static const LookGlow boneyardNightGlows[] = {
    { { -15.4f, 21.7f, 121.0f }, 4.0f, 0xFFC83CC0 },
};

static const LookGlow ballyardNightGlows[] = {
    { { -90.3f, 5.0f, 93.5f }, 2.6f, 0xFFD28CF2 },
    { { -78.2f, 5.0f, 103.8f }, 2.6f, 0xFFD28CF2 },
    { { -65.0f, 5.0f, 112.6f }, 2.6f, 0xFFD28CF2 },
    { { -51.8f, 5.0f, 119.2f }, 2.6f, 0xFFD28CF2 },
    { { 51.8f, 5.0f, 119.2f }, 2.6f, 0xFFD28CF2 },
    { { 65.0f, 5.0f, 112.6f }, 2.6f, 0xFFD28CF2 },
    { { 78.2f, 5.0f, 103.8f }, 2.6f, 0xFFD28CF2 },
    { { 90.3f, 5.0f, 93.5f }, 2.6f, 0xFFD28CF2 },
    { { -65.0f, 20.6f, 65.0f }, 3.0f, 0xFFD28CF2 },
    { { 64.7f, 20.6f, 64.7f }, 3.0f, 0xFFD28CF2 },
};

const StadiumLook stadiumLooks[LOOK_STADIUM_COUNT][STADIUM_LOOK_COUNT - 1] = {
    {
        // Mario Stadium
        { 0 }, // the game has its own
        { 0x47429EFF,
          0xFF995CFF,
          0xFFB899FF,
          0x000000FF,
          0.85f,
          0.45f,
          0.95f,
          0.0f,
          { -70.0f, 28.0f, 230.0f },
          12.0f,
          0xFFD980FF,
          95.0f,
          0xFF994099,
          { 1.05f, 0.84f, 0.78f },
          { 1.08f, 0.92f, 0.82f },
          NULL,
          0,
          NULL,
          0,
          NULL,
          0 },
    },
    {
        // Bowser's Castle
        { 0x080A1FFF,
          0x21294CFF,
          0x4C5780FF,
          0xFF520AFF,
          0.7f,
          0.12f,
          0.36f,
          0.9f,
          { 75.0f, 120.0f, 230.0f },
          15.0f,
          0xCCE0FFFF,
          48.0f,
          0xCCE0FF80,
          { 0.62f, 0.72f, 1.15f },
          { 1.15f, 1.25f, 1.6f },
          bowsersCastleNightLights,
          ARRAY_COUNT(bowsersCastleNightLights),
          bowsersCastleNightGlows,
          ARRAY_COUNT(bowsersCastleNightGlows),
          NULL,
          0 },
        { 0x330303FF,
          0xF23D0DFF,
          0x80140AFF,
          0xFF610DFF,
          0.75f,
          0.1f,
          0.38f,
          0.0f,
          { 0.0f, 60.0f, 240.0f },
          0.0f,
          0x000000FF,
          130.0f,
          0xFF400D8C,
          { 1.15f, 0.62f, 0.5f },
          { 1.75f, 1.2f, 1.0f },
          bowsersCastleSecondLights,
          ARRAY_COUNT(bowsersCastleSecondLights),
          NULL,
          0,
          NULL,
          0 },
    },
    {
        // Wario Palace
        { 0x080A29FF,
          0x38336BFF,
          0x524780FF,
          0x000000FF,
          0.45f,
          0.45f,
          0.95f,
          1.0f,
          { -95.0f, 105.0f, 230.0f },
          13.0f,
          0xF2F2D9FF,
          41.6f,
          0xF2F2D980,
          { 0.4f, 0.42f, 0.72f },
          { 1.0f, 0.93f, 0.92f },
          warioPalaceNightLights,
          ARRAY_COUNT(warioPalaceNightLights),
          warioPalaceNightGlows,
          ARRAY_COUNT(warioPalaceNightGlows),
          warioNight,
          ARRAY_COUNT(warioNight) },
        { 0x1F6BD9FF,
          0xA8DBF7FF,
          0xFFFFFFFF,
          0x80CCFFFF,
          0.55f,
          0.45f,
          0.95f,
          0.0f,
          { 0.0f },
          0.0f,
          0,
          0.0f,
          0,
          { 1.1f, 1.12f, 1.12f },
          { 1.12f, 1.12f, 1.1f },
          NULL,
          0,
          NULL,
          0,
          NULL,
          0 },
    },
    {
        // Yoshi Park
        { 0x080D33FF,
          0x294C85FF,
          0x4C619EFF,
          0x000000FF,
          0.55f,
          0.45f,
          0.95f,
          1.0f,
          { 70.0f, 95.0f, 220.0f },
          13.0f,
          0xFFF5BFFF,
          41.6f,
          0xFFF5BF80,
          { 0.34f, 0.42f, 0.72f },
          { 0.8f, 0.92f, 0.95f },
          yoshiParkNightLights,
          ARRAY_COUNT(yoshiParkNightLights),
          yoshiParkNightGlows,
          ARRAY_COUNT(yoshiParkNightGlows),
          yoshiNight,
          ARRAY_COUNT(yoshiNight) },
        { 0x406BCCFF,
          0xFFC780FF,
          0xFFE0BDFF,
          0x000000FF,
          0.7f,
          0.45f,
          0.95f,
          0.0f,
          { 0.0f },
          0.0f,
          0,
          0.0f,
          0,
          { 1.08f, 0.95f, 0.8f },
          { 1.08f, 1.0f, 0.85f },
          NULL,
          0,
          NULL,
          0,
          yoshiSecond,
          ARRAY_COUNT(yoshiSecond) },
    },
    {
        // Peach Garden
        { 0x080824FF,
          0x383370FF,
          0x59528CFF,
          0x000000FF,
          0.4f,
          0.45f,
          0.95f,
          1.0f,
          { -80.0f, 95.0f, 220.0f },
          13.0f,
          0xFFF5E6FF,
          41.6f,
          0xFFF5E680,
          { 0.44f, 0.46f, 0.8f },
          { 0.86f, 0.86f, 1.0f },
          peachGardenNightLights,
          ARRAY_COUNT(peachGardenNightLights),
          peachGardenNightGlows,
          ARRAY_COUNT(peachGardenNightGlows),
          peachNight,
          ARRAY_COUNT(peachNight) },
        { 0x7399F2FF,
          0xFFCCDBFF,
          0xFFEDF5FF,
          0x000000FF,
          0.75f,
          0.45f,
          0.95f,
          0.0f,
          { 0.0f },
          0.0f,
          0,
          0.0f,
          0,
          { 1.12f, 1.0f, 1.05f },
          { 1.12f, 1.04f, 1.05f },
          NULL,
          0,
          NULL,
          0,
          peachSecond,
          ARRAY_COUNT(peachSecond) },
    },
    {
        // Dk Jungle
        { 0x050D21FF,
          0x1A384CFF,
          0x405C73FF,
          0x120D0DFF,
          0.45f,
          0.45f,
          0.95f,
          0.9f,
          { -70.0f, 85.0f, 220.0f },
          12.0f,
          0xE6FFEBFF,
          38.4f,
          0xE6FFEB80,
          { 0.5f, 0.66f, 0.95f },
          { 1.05f, 1.1f, 1.15f },
          dkJungleNightLights,
          ARRAY_COUNT(dkJungleNightLights),
          dkJungleNightGlows,
          ARRAY_COUNT(dkJungleNightGlows),
          NULL,
          0 },
        { 0x2E80E6FF,
          0xD9EDCCFF,
          0xFFFFF2FF,
          0x3D2B1FFF,
          0.5f,
          0.45f,
          0.95f,
          0.0f,
          { 0.0f },
          0.0f,
          0,
          0.0f,
          0,
          { 1.55f, 1.5f, 1.25f },
          { 1.85f, 1.75f, 1.4f },
          NULL,
          0,
          NULL,
          0,
          NULL,
          0 },
    },
    {
        // Pianta Pinthouse
        { 0x080A2BFF,
          0x593373FF,
          0x734C8CFF,
          0x000000FF,
          0.45f,
          0.45f,
          0.95f,
          1.0f,
          { -90.0f, 100.0f, 220.0f },
          11.0f,
          0xF2F2D9FF,
          35.2f,
          0xF2F2D980,
          { 0.46f, 0.44f, 0.72f },
          { 0.98f, 0.98f, 0.98f },
          pinthouseNightLights,
          ARRAY_COUNT(pinthouseNightLights),
          pinthouseNightGlows,
          ARRAY_COUNT(pinthouseNightGlows),
          pinthouseNight,
          ARRAY_COUNT(pinthouseNight) },
        { 0x4C4099FF,
          0xFF9452FF,
          0xFFB28CFF,
          0x000000FF,
          0.8f,
          0.45f,
          0.95f,
          0.0f,
          { 60.0f, 22.0f, 230.0f },
          12.0f,
          0xFFD980FF,
          95.0f,
          0xFF994099,
          { 1.05f, 0.82f, 0.76f },
          { 1.1f, 0.92f, 0.82f },
          NULL,
          0,
          NULL,
          0,
          NULL,
          0 },
    },
    {
        // Hammer Bros. Toolshed
        { 0x08091AFF,
          0x4C2624FF,
          0x6B3D38FF,
          0x000000FF,
          0.5f,
          0.45f,
          0.95f,
          0.9f,
          { 85.0f, 100.0f, 220.0f },
          11.0f,
          0xFFE6BFFF,
          35.2f,
          0xFFE6BF80,
          { 0.46f, 0.44f, 0.62f },
          { 1.0f, 0.95f, 0.9f },
          toolshedNightLights,
          ARRAY_COUNT(toolshedNightLights),
          toolshedNightGlows,
          ARRAY_COUNT(toolshedNightGlows),
          toolshedNight,
          ARRAY_COUNT(toolshedNight) },
        { 0x2973E0FF,
          0xBDE0F7FF,
          0xFFFFFFFF,
          0x99CCFFFF,
          0.7f,
          0.45f,
          0.95f,
          0.0f,
          { 0.0f },
          0.0f,
          0,
          0.0f,
          0,
          { 1.12f, 1.1f, 1.14f },
          { 1.05f, 1.08f, 1.05f },
          NULL,
          0,
          NULL,
          0,
          NULL,
          0 },
    },
    { { 0 }, { 0 } }, // Luigi's Mansion has one look
    {
        // Toadsworth's Ballyard
        { 0x070F2EFF,
          0x3B4470FF,
          0x6470A0FF,
          0x0A120AFF,
          0.6f,
          0.885f,
          0.94f,
          0.9f,
          { 80.0f, 95.0f, 220.0f },
          11.0f,
          0xFFF4D9FF,
          35.2f,
          0xFFF4D980,
          { 0.46f, 0.47f, 0.68f },
          { 1.0f, 0.97f, 0.9f },
          ballyardNightLights,
          ARRAY_COUNT(ballyardNightLights),
          ballyardNightGlows,
          ARRAY_COUNT(ballyardNightGlows),
          ballyardNight,
          ARRAY_COUNT(ballyardNight) },
        { 0x4F8FD6FF,
          0xE6E6D9FF,
          0xFFFFFFFF,
          0x5C6B33FF,
          0.8f,
          0.885f,
          0.94f,
          0.0f,
          { 0.0f },
          0.0f,
          0,
          0.0f,
          0,
          { 1.06f, 1.0f, 0.92f },
          { 1.06f, 1.0f, 0.9f },
          NULL,
          0,
          NULL,
          0,
          ballyardSecond,
          ARRAY_COUNT(ballyardSecond) },
    },
    {
        // Dry Bones Boneyard: a clear desert night, and noon
        { 0x080A24FF,
          0x3A2C5CFF,
          0x6470A0FF,
          0x140C12FF,
          0.0f,
          0.885f,
          0.94f,
          1.0f,
          { 90.0f, 90.0f, 220.0f },
          12.0f,
          0xFFF0D0FF,
          38.0f,
          0xFFE8C080,
          { 0.44f, 0.46f, 0.74f },
          { 0.96f, 0.95f, 0.96f },
          boneyardNightLights,
          ARRAY_COUNT(boneyardNightLights),
          boneyardNightGlows,
          ARRAY_COUNT(boneyardNightGlows),
          boneyardNight,
          ARRAY_COUNT(boneyardNight) },
        { 0x3C86D2FF,
          0xD8E4E2FF,
          0xFFFFFFFF,
          0xB87A50FF,
          0.0f,
          0.885f,
          0.94f,
          0.0f,
          { 0.0f },
          0.0f,
          0,
          0.0f,
          0,
          { 1.02f, 1.08f, 1.14f },
          { 1.02f, 1.05f, 1.06f },
          NULL,
          0,
          NULL,
          0,
          NULL,
          0 },
    },
};

#ifndef __GAME_MODS_STADIUM_LOOKS_H_
#define __GAME_MODS_STADIUM_LOOKS_H_

#include "main/mods/new_parks.h"
#include "mssbTypes.h"

// Other colors, light and sky for a stadium, painted over its file once that is loaded. Positions are in meters from
// home plate, with y up and z toward center field.

typedef struct LookLight {
    f32 position[3];
    f32 radius;
    f32 color[3]; // of the light on what is right next to it
} LookLight;

// A lamp or a flame, seen from afar.
typedef struct LookGlow {
    f32 position[3];
    f32 radius;
    u32 rgba;
} LookGlow;

// New colors for a texture: color * keep + brightness * tone + add
#define PAINT_ALL (-1)      // every texture that is mostly above the players
#define PAINT_IF_GREEN 0x01 // only the colors of leaves
#define PAINT_IF_WARM 0x02  // only yellow, orange and red
#define PAINT_GLOWS 0x04    // it is a light itself, so the light around it doesn't matter
#define PAINT_VARIES 0x08   // some textures get the second tone (add)
typedef struct LookPaint {
    s16 texture;
    u8 flags;
    f32 darkest; // the brightness of the colors to change
    f32 brightest;
    f32 keep;
    f32 tone[3];
    f32 add[3];
} LookPaint;

typedef struct StadiumLook {
    u32 skyTop;
    u32 skyEdge;
    u32 cloud;
    u32 skyBelow; // under the horizon
    f32 cloudAmount;
    f32 cloudDark; // brightness in the game's cloud picture where clouds begin and where they are solid
    f32 cloudBright;
    f32 stars;
    f32 sun[3]; // or the moon
    f32 sunRadius;
    u32 sunColor;
    f32 haloRadius; // 0: no sun and no moon
    u32 haloColor;
    f32 aroundLight[3];
    f32 fieldLight[3];
    const LookLight* lights;
    int lightCount;
    const LookGlow* glows;
    int glowCount;
    const LookPaint* paints;
    int paintCount;
} StadiumLook;

// The clouds in the picture that the stadium's own sky has.
typedef struct StadiumClouds {
    s16 texture;
    u8 repeats;  // around the whole sky
    f32 lowest;  // degrees above the horizon
    f32 highest; // where the picture ends, or where the clouds fade out
    f32 top;     // how far up the picture that is, 1 at its end
} StadiumClouds;

#define LOOK_STADIUM_COUNT (6 + NEW_PARK_COUNT)
extern const StadiumLook stadiumLooks[LOOK_STADIUM_COUNT][STADIUM_LOOK_COUNT - 1];
extern const StadiumClouds stadiumClouds[LOOK_STADIUM_COUNT];

// The look of the stadium that is loaded, NULL for the game's own.
const StadiumLook* stadiumLooks_get(void);
const StadiumClouds* stadiumLooks_getClouds(void);

// Paints a stadium file right after it was read, before the game sets up its pointers.
void stadiumLooks_paint(void* file);
void stadiumLooks_unload(void);

// Draw callbacks
void stadiumSky_draw(void* task);
void stadiumSky_drawGlows(void* task);

#endif // !__GAME_MODS_STADIUM_LOOKS_H_

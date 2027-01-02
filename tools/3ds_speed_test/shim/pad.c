// The 3DS's buttons as the first controller. The app or the test on a PC says what is held before each step.
#include "Dolphin/pad.h"
#include "../../../libs/Dolphin/src/pad/Padclamp.c"

int speedTest_isPlayed; // somebody plays the first team
unsigned speedTest_pad; // the GameCube's buttons << 16, the stick to the right & 255 << 8 and up & 255

u32 PADRead(PADStatus* status) {
    memset(status, 0, sizeof(*status) * PAD_MAX_CONTROLLERS);
    if (speedTest_isPlayed) {
        status->button = speedTest_pad >> 16;
        status->stickX = speedTest_pad >> 8, status->stickY = speedTest_pad;
        if (status->button & PAD_TRIGGER_L) status->triggerLeft = 255; // the 3DS's can't be pressed in part
        if (status->button & PAD_TRIGGER_R) status->triggerRight = 255;
    }
    return 0;
}

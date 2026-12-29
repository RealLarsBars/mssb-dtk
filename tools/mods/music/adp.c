/* Encodes 16-bit stereo sound at 48 kHz as the GameCube's streamed music (.adp): 28 samples per 32 bytes.
 * Every block tries each filter and shift, and keeps the one that sounds closest to the original. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLES 28

static int64_t clamp(int64_t v, int64_t low, int64_t high) { return v < low ? low : v > high ? high : v; }

static int64_t predict(int filter, int64_t a, int64_t b) {
    int64_t h = filter == 1 ? a * 0x3C : filter == 2 ? a * 0x73 - b * 0x34 : filter == 3 ? a * 0x62 - b * 0x37 : 0;
    return clamp((h + 0x20) >> 6, -0x200000, 0x1FFFFF);
}

static uint8_t encode(const int16_t* in, int64_t past[2], uint8_t* out) {
    double best = 1e30;
    int64_t bestPast[2] = {0, 0};
    uint8_t header = 0;
    for (int filter = 0; filter < 4; filter++) {
        for (int shift = 0; shift <= 12; shift++) {
            int64_t a = past[0], b = past[1];
            uint8_t nibbles[SAMPLES];
            double error = 0;
            for (int i = 0; i < SAMPLES && error < best; i++) {
                int64_t h = predict(filter, a, b), step = (int64_t)1 << (12 - shift + 6);
                int64_t want = ((int64_t)in[i * 2] << 6) - h;
                int64_t n = clamp((want >= 0 ? want + step / 2 : want - step / 2) / step, -8, 7);
                int64_t now = n * step + h;
                double d = (double)clamp(now >> 6, -32768, 32767) - in[i * 2];
                error += d * d;
                nibbles[i] = n & 15;
                b = a;
                a = now;
            }
            if (error < best) {
                best = error;
                bestPast[0] = a;
                bestPast[1] = b;
                header = filter << 4 | shift;
                memcpy(out, nibbles, SAMPLES);
            }
        }
    }
    past[0] = bestPast[0];
    past[1] = bestPast[1];
    return header;
}

int main(void) {
    int16_t in[SAMPLES * 2];
    int64_t left[2] = {0, 0}, right[2] = {0, 0};
    size_t got;
    while (memset(in, 0, sizeof in), (got = fread(in, 4, SAMPLES, stdin)) > 0) {
        uint8_t l[SAMPLES], r[SAMPLES], block[32];
        block[0] = block[2] = encode(in, left, l);
        block[1] = block[3] = encode(in + 1, right, r);
        for (int i = 0; i < SAMPLES; i++) block[4 + i] = l[i] | r[i] << 4;
        fwrite(block, 1, 32, stdout);
    }
    return 0;
}

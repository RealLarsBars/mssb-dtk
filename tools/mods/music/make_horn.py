"""The horn of Toadsworth's car in his Ballyard: writes the table of src/main/mods/car_horn.c. It is made here from scratch, as one
squeeze of a rubber bulb behind a brass reed: "ah-OO-gah".

Usage: python3 make_horn.py OUT.inc [LISTEN.wav]"""

import sys
import wave

import numpy as np
from scipy.signal import butter, lfilter

RATE, LENGTH, SILENCE = 8000, 0.78, 0.12  # Hz, seconds, seconds after it that the player needs to stop in time


def make():
    over = 8
    rate = RATE * over
    t = np.arange(int(LENGTH * rate)) / rate
    pitch = np.interp(t, (0, 0.13, 0.19, 0.24, 0.5, 0.6, 0.78), (232, 246, 330, 352, 344, 250, 214))
    pitch *= 1 + 0.012 * np.sin(2 * np.pi * 31 * t)
    phase = np.cumsum(pitch) / rate
    reed = sum(np.sin(2 * np.pi * k * phase + 0.4 * k) / k**0.75 for k in range(1, 11))
    reed += 0.35 * np.sign(np.sin(2 * np.pi * phase))
    loud = np.interp(t, (0, 0.02, 0.12, 0.17, 0.22, 0.5, 0.57, 0.62, 0.7, 0.78), (0, 0.75, 0.65, 0.4, 1, 0.9, 0.5, 0.72, 0.45, 0))
    bell = 0.45 * reed
    for middle, wide, gain in ((620, 260, 1.0), (1350, 500, 0.8), (2500, 700, 0.35)):
        b, a = butter(1, ((middle - wide / 2) / (rate / 2), (middle + wide / 2) / (rate / 2)), "band")
        bell = bell + gain * lfilter(b, a, reed)
    out = np.tanh(0.8 * bell * loud)
    b, a = butter(6, 3500 / (rate / 2))
    out = lfilter(b, a, out)[::over]
    out = np.concatenate([out / np.abs(out).max() * 0.92, np.zeros(int(SILENCE * RATE))])
    out = np.pad(out, (0, -len(out) % 16))
    return np.round(out * 32767).astype(int)


if __name__ == "__main__":
    samples = make()
    with open(sys.argv[1], "w") as f:
        f.write("// Written by tools/mods/music/make_horn.py.\n")
        for k in range(0, len(samples), 16):
            f.write(" ".join(f"{v}," for v in samples[k : k + 16]) + "\n")
    print(len(samples), "samples")
    if len(sys.argv) > 2:
        with wave.open(sys.argv[2], "wb") as w:
            w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE)
            w.writeframes(samples.astype("<i2").tobytes())

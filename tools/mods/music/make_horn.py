"""The horn of Toadsworth's car in his Ballyard: writes the table of src/main/mods/car_horn.c.

It is a recording of a small bulb horn: "Horn honk.wav", https://freesound.org/people/deleted_user_2104797/sounds/326069/.
License: Creative Commons 0 (public domain). Two quick toots from it are used, a bit closer together.

Usage: python3 make_horn.py RECORDING OUT.inc [LISTEN.wav]   (needs ffmpeg)"""

import subprocess
import sys
import wave

import numpy as np

RATE, SILENCE = 12000, 0.12  # Hz, and seconds after it that the player needs to stop in time
HONKS = ((0.0, 25.57, 25.75), (0.2, 25.81, 25.99))  # when each starts, and its part of the recording, in seconds
FADE = 0.02


def make(path):
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"], check=True, capture_output=True).stdout
    recording = np.frombuffer(raw, "<i2") / 32768
    out = np.zeros(int((HONKS[-1][0] + HONKS[-1][2] - HONKS[-1][1] + SILENCE) * RATE))
    for at, start, end in HONKS:
        honk = recording[int(start * RATE) : int(end * RATE)].copy()
        honk[-int(FADE * RATE) :] *= np.linspace(1, 0, int(FADE * RATE))
        out[int(at * RATE) :][: len(honk)] += honk
    out *= 0.95 / np.abs(out).max()
    out = np.pad(out, (0, -len(out) % 16))
    return np.round(out * 32767).astype(int)


if __name__ == "__main__":
    samples = make(sys.argv[1])
    with open(sys.argv[2], "w") as f:
        f.write("// Written by tools/mods/music/make_horn.py, from a public domain recording.\n")
        for k in range(0, len(samples), 16):
            f.write(" ".join(f"{v}," for v in samples[k : k + 16]) + "\n")
    print(len(samples), "samples")
    if len(sys.argv) > 3:
        with wave.open(sys.argv[3], "wb") as w:
            w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE)
            w.writeframes(samples.astype("<i2").tobytes())

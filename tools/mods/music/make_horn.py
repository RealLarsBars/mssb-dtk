"""The horn of Toadsworth's car in his Ballyard: writes the table of src/main/mods/car_horn.c.

It is a recording: "G37-02-Comedy Horns" by craigsmith, https://freesound.org/people/craigsmith/sounds/438607/, horns of cars of the
1920s and 1930s from the sound library of old Hollywood studios. License: Creative Commons 0 (public domain). Only two soft toots
from it are used, louder, and else as they are.

Usage: python3 make_horn.py RECORDING OUT.inc [LISTEN.wav]   (needs ffmpeg)"""

import subprocess
import sys
import wave

import numpy as np

RATE, START, END, SILENCE = 12000, 31.82, 32.92, 0.12  # Hz, then seconds; the player needs the silence after it to stop in time


def make(path):
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"], check=True, capture_output=True).stdout
    out = np.frombuffer(raw, "<i2")[int(START * RATE) : int(END * RATE)] / 32768
    fade = int(0.06 * RATE)
    out[-fade:] *= np.linspace(1, 0, fade)
    out = np.concatenate([out / np.abs(out).max() * 0.95, np.zeros(int(SILENCE * RATE))])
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

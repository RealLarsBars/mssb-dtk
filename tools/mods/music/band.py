"""The band around the organ, played by FluidSynth with the free FluidR3 sounds (MIT license)."""

import random
import struct
import subprocess
import tempfile
import wave
from pathlib import Path

import numpy as np

from organ import RATE

SOUNDS = Path("/usr/share/sounds/sf2/FluidR3_GM.sf2")
TICKS = 480

PIANO, BANJO, BASS, TUBA, TRUMPET, TROMBONE, CLARINET = 0, 105, 32, 58, 56, 57, 71
KIT = "kit"
KICK, STICK, SNARE, CLAP, HAT, OPEN_HAT, PEDAL_HAT, CRASH, RIDE, TAMBOURINE = 36, 37, 38, 39, 42, 46, 44, 49, 51, 54
LOW_TOM, MID_TOM, HIGH_TOM = 43, 47, 50


def _length(value):
    out = [value & 0x7F]
    while value := value >> 7:
        out.insert(0, value & 0x7F | 0x80)
    return bytes(out)


def _midi(parts, seconds):
    """parts: {instrument: [(start, length, key, loudness 0 to 1)]}, times in seconds."""
    events = []
    channels = [c for c in range(16) if c != 9]
    for instrument, notes in parts.items():
        channel = 9 if instrument == KIT else channels.pop(0)
        if instrument != KIT:
            events.append((0, 0, bytes([0xC0 | channel, instrument])))
        events.append((0, 0, bytes([0xB0 | channel, 91, 0])))  # the hall comes later, the same one for everybody
        events.append((0, 0, bytes([0xB0 | channel, 93, 0])))
        for start, length, key, loudness in notes:
            strength = max(1, min(127, round(127 * loudness)))
            events.append((round(start * 1000), 2, bytes([0x90 | channel, key, strength])))
            events.append((round((start + length) * 1000), 1, bytes([0x80 | channel, key, 0])))
    events.append((round(seconds * 1000), 3, b"\xff\x2f\x00"))
    track, now = bytearray(b"\x00\xff\x51\x03" + (TICKS * 1000).to_bytes(3, "big")), 0
    for at, _, data in sorted(events, key=lambda event: event[:2]):
        track += _length(at - now) + data
        now = at
    return b"MThd" + struct.pack(">IHHH", 6, 0, 1, TICKS) + b"MTrk" + struct.pack(">I", len(track)) + track


def play(parts, seconds):
    with tempfile.TemporaryDirectory() as folder:
        song, out = Path(folder, "song.mid"), Path(folder, "song.wav")
        song.write_bytes(_midi(parts, seconds + 0.5))
        subprocess.run(
            ["fluidsynth", "-niq", "-g", "0.5", "-R", "0", "-C", "0", "-r", str(RATE), "-F", str(out), str(SOUNDS), str(song)],
            check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )  # fmt: skip
        with wave.open(str(out)) as sound:
            data = np.frombuffer(sound.readframes(sound.getnframes()), "<i2").reshape(-1, 2).T / 32768
    size = int((seconds + 0.5) * RATE)
    return np.pad(data, ((0, 0), (0, max(0, size - data.shape[1]))))[:, :size]


class Humans:
    """Nobody plays exactly on the beat."""

    def __init__(self, seed=1):
        self.random = random.Random(seed)

    def __call__(self, notes, late=0.0, spread=0.006, touch=0.05):
        return [
            (max(0.0, at + late + self.random.gauss(0, spread)), length, key,
             max(0.05, loudness * (1 + self.random.gauss(0, touch))))
            for at, length, key, loudness in notes
        ]  # fmt: skip

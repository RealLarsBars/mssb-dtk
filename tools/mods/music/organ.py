"""A ballpark organ: tonewheels, a rotating speaker and an echoing stadium. Everything here is computed, not recorded."""

import numpy as np

RATE = 48000

# How high each drawbar sounds against the key, and how far out it is pulled (0 to 8).
FOOTAGES = (0.5, 1.5, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 8.0)
FULL = (6, 5, 8, 8, 6, 7, 4, 4, 6)
BRIGHT = (4, 2, 8, 7, 3, 6, 1, 2, 5)
MELLOW = (4, 0, 8, 5, 0, 2, 0, 0, 1)
HIGHEST = 6200.0  # like a real organ, higher tones fold back an octave


def play(notes, seconds, drawbars=BRIGHT, click=0.05):
    """notes: (start, length, key, loudness) in seconds and MIDI numbers. Returns mono sound."""
    out = np.zeros(int((seconds + 0.5) * RATE))
    levels = [10 ** ((bar - 8) * 3 / 20) if bar else 0.0 for bar in drawbars]
    noise = np.random.default_rng(7)
    for start, length, key, loudness in notes:
        count = int((length + 0.03) * RATE)
        at = int(start * RATE)
        count = min(count, len(out) - at)
        if count <= 0:
            continue
        # The wheels never stop turning, so the phase goes by the time in the song.
        time = (np.arange(count) + at) / RATE
        wave = np.zeros(count)
        for footage, level in zip(FOOTAGES, levels):
            if not level:
                continue
            pitch = 440.0 * 2 ** ((key - 69) / 12) * footage
            while pitch > HIGHEST:
                pitch /= 2
            wave += level * np.sin(2 * np.pi * pitch * time + key * footage)
        attack = min(count, int(0.004 * RATE))
        release = min(count, int(0.022 * RATE))
        shape = np.ones(count)
        shape[:attack] = np.linspace(0, 1, attack)
        shape[count - release :] *= np.linspace(1, 0, release)
        clicks = min(count, int(0.006 * RATE))
        wave[:clicks] += click * 8 * noise.standard_normal(clicks) * np.linspace(1, 0, clicks) ** 2
        out[at : at + count] += loudness * wave * shape
    return out


def _delayed(sound, delay):
    at = np.arange(len(sound)) - delay
    return np.interp(at, np.arange(len(sound)), sound, left=0.0, right=0.0)


def _split(sound, corner):
    spectrum = np.fft.rfft(sound)
    pitch = np.fft.rfftfreq(len(sound), 1 / RATE)
    low = 1 / (1 + (pitch / corner) ** 4)
    return np.fft.irfft(spectrum * low, len(sound)), np.fft.irfft(spectrum * (1 - low), len(sound))


def rotate(sound, speed=6.4, depth=1.0):
    """The rotating speaker: the horn comes closer and goes away again, once per turn."""
    sound = np.tanh(sound * 0.9 / (np.abs(sound).max() + 1e-9) * 1.4)
    low, high = _split(sound, 800.0)
    time = np.arange(len(sound)) / RATE
    ears = []
    for side in (0.0, np.pi * 0.6):
        turn = 2 * np.pi * speed * time + side
        slow_turn = 2 * np.pi * speed * 0.85 * time + side
        horn = _delayed(high, (0.0011 + 0.00030 * depth * np.sin(turn)) * RATE) * (1 + 0.28 * depth * np.cos(turn))
        drum = low * (1 + 0.12 * depth * np.cos(slow_turn))
        ears.append(horn + drum)
    return np.stack(ears)


def _convolve(sound, tail):
    size = 1 << int(np.ceil(np.log2(len(sound) + len(tail))))
    return np.fft.irfft(np.fft.rfft(sound, size) * np.fft.rfft(tail, size), size)[: len(sound)]


def echo(stereo, seconds, amount, slap=0.0):
    """A hall that rings for `seconds`. `slap` is the echo that comes back from the far stands."""
    random = np.random.default_rng(3)
    count = int(seconds * RATE)
    time = np.arange(count) / RATE
    out = []
    for side in range(2):
        tail = random.standard_normal(count) * 10 ** (-3 * time / seconds)
        tail[: int(0.018 * RATE)] = 0
        spectrum = np.fft.rfft(tail)
        pitch = np.fft.rfftfreq(count, 1 / RATE)
        tail = np.fft.irfft(spectrum * (pitch > 150) / (1 + (pitch / 3800) ** 2), count)
        tail /= np.sqrt((tail**2).sum())
        wet = _convolve(stereo[side], tail)
        if slap:
            for delay, level in ((0.165, 1.0), (0.31, 0.45)):
                wet += slap * level * _delayed(stereo[1 - side], int((delay + 0.012 * side) * RATE))
        out.append(stereo[side] + amount * wet)
    return np.stack(out)

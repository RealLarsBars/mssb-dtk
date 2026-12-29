#!/usr/bin/env python3
"""Record the mods' own music and pack it for the game.

    python tools/mods/music/make_music.py OUTPUT_DIR [NAME ...]

Writes a .wav and an .mp3 of every track to listen to, and music.dat for tools/mods/pack_code.py. With names, records only
those and leaves music.dat alone. The songs are in songs.py and are all in the public domain. The recordings are our own:
a computed organ (organ.py) and a band from a free sound set (band.py). Needs numpy, a C compiler, ffmpeg, and FluidSynth
with FluidR3 (Debian packages fluidsynth and fluid-soundfont-gm). The Maple Leaf Rag also needs music21, for its score.

music.dat is the tracks in the order of TRACKS, which is that of OWN_TRACK in include/main/mods/own_music.h. Each starts at
a multiple of 32 KB, as the disc drive wants. The sizes, one word per track, fill the first 32 KB.
"""

import subprocess
import sys
import wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

import band
import organ
import songs
from band import (BASS, CLAP, CLARINET, CRASH, HAT, HIGH_TOM, KICK, KIT, LOW_TOM, MID_TOM, OPEN_HAT, PEDAL_HAT, PIANO,
                  RIDE, SNARE, STICK, TAMBOURINE, TROMBONE, TRUMPET, TUBA)  # fmt: skip
from organ import RATE

SECTOR = 0x8000
MENU_LOUDNESS = -17.0  # the menus' own sounds have to come through
SWING = 2 / 3  # where the second half of a beat falls


# ---- Helpers ----


def swing(beat):
    whole = int(beat // 1)
    part = beat - whole
    return whole + (part * 2 * SWING if part <= 0.5 else SWING + (part - 0.5) * 2 * (1 - SWING))


def near(pitches, low):
    """The notes of a chord, close together from `low` up."""
    return sorted(low + (pitch - low) % 12 for pitch in pitches)


def seconds(notes, tempo, start=0.0, swung=False):
    out = []
    for at, length, key, loudness in notes:
        begin, end = (swing(at), swing(at + length)) if swung else (at, at + length)
        out.append((start + begin * 60 / tempo, (end - begin) * 60 / tempo, key, loudness))
    return out


def shift(notes, beats=0.0, keys=0, gain=1.0):
    return [(at + beats, length, key + keys, loudness * gain) for at, length, key, loudness in notes]


def lead(text, loudness=1.0, keys=0, short=0.92):
    notes, length = songs.melody(text)
    return [(at, size * short, key + keys, loudness) for at, size, key in notes], length


def harmonize(notes, chord_at, loudness=0.55):
    """Adds the chord note a third or so under each long note of a melody, the way organists play tunes."""
    out = list(notes)
    for at, length, key, strength in notes:
        _, pitches, _ = songs.chord(chord_at(at))
        below = [key - step for step in range(3, 10) if (key - step) % 12 in pitches]
        if below and length >= 0.4:
            out.append((at, length, below[0], strength * loudness))
    return out


def master(stereo, loudness, fade=0.0):
    """Brings a track to a loudness and keeps its peaks under the top. `loudness` is in dB of mean power."""
    pitch = np.fft.rfftfreq(stereo.shape[1], 1 / RATE)
    tone = 1.7 - 0.7 / (1 + (pitch / 3500) ** 2) - 0.22 * np.exp(-(np.log2(np.maximum(pitch, 1) / 380) ** 2))
    stereo = np.fft.irfft(np.fft.rfft(stereo) * tone * (pitch > 25), stereo.shape[1])  # less in the middle, more air
    block = RATE // 5
    count = stereo.shape[1] // block
    power = (stereo[:, : count * block].reshape(2, count, block) ** 2).mean(axis=(0, 2))
    loud = power[power > power.max() * 0.03].mean()
    stereo = stereo * 10 ** (loudness / 20) / np.sqrt(loud)
    # A limiter that looks 5 ms ahead
    peak = np.abs(stereo).max(axis=0)
    ahead = int(0.005 * RATE)
    blocks = int(np.ceil(len(peak) / ahead))
    peaks = np.pad(peak, (0, blocks * ahead - len(peak))).reshape(blocks, ahead).max(axis=1)
    peaks = np.maximum(np.maximum(peaks, np.roll(peaks, 1)), np.roll(peaks, -1))
    want = np.minimum(1.0, 0.89 / np.maximum(peaks, 1e-9))
    gain = np.empty_like(want)
    now = 1.0
    for i, value in enumerate(want):
        now = value if value < now else now + (value - now) * 0.06
        gain[i] = now
    at = (np.arange(len(peak)) / ahead) - 0.5
    stereo = np.clip(stereo * np.interp(at, np.arange(blocks), gain), -0.95, 0.95)
    if fade:
        size = int(fade * RATE)
        stereo[:, -size:] *= np.linspace(1, 0, size) ** 2
    return stereo


# ---- The band's parts ----


def two_beat(chords, beats, loudness=0.72):
    """Tuba: root on 1, fifth on 3."""
    out = []
    for bar, name in enumerate(chords):
        root, pitches, bass = songs.chord(name)
        first = 29 + (bass - 29) % 12
        fifth = pitches[2] if bass == root else root
        second = 29 + (fifth - 29) % 12
        if second > first + 7:
            second -= 12
        out += [(bar * beats, beats * 0.40, first, loudness), ((bar + 0.5) * beats, beats * 0.36, second, loudness * 0.9)]
    return out


def walk(chords, loudness=0.8):
    """A bass that walks four to the bar: chord notes, and a half step into the next root."""
    out = []
    at_key = 36
    for bar, name in enumerate(chords):
        _, pitches, bass = songs.chord(name)
        following = songs.chord(chords[(bar + 1) % len(chords)])[2]
        root = min((k for k in range(28, 50) if k % 12 == bass), key=lambda k: abs(k - at_key))
        up = root < 38
        target = min((k for k in range(28, 50) if k % 12 == following), key=lambda k: abs(k - (root + (7 if up else -5))))
        scale = [k for k in (range(root + 1, root + 13) if up else range(root - 1, root - 13, -1)) if k % 12 in pitches]
        into = target - 1 if target > scale[1] or target - 1 != scale[1] and up else target + 1
        out += [(bar * 4 + i, 0.88, key, loudness * (1.0 if i % 2 == 0 else 0.92))
                for i, key in enumerate((root, scale[0], scale[1], into))]  # fmt: skip
        at_key = target
    return out


def off_beats(chords, beats, low=53, loudness=0.42, hits=(1.0, 3.0), length=0.32):
    out = []
    for bar, name in enumerate(chords):
        for hit in hits:
            out += [(bar * beats + hit, length, key, loudness) for key in near(songs.chord(name)[1], low)]
    return out


def swing_kit(bars, loudness=0.6, ride=True, fills=True):
    out = []
    for bar in range(bars):
        at = bar * 4
        for beat, strength in ((0, 0.75), (1, 0.95), (1.5, 0.6), (2, 0.75), (3, 0.95), (3.5, 0.6)):
            out.append((at + beat, 0.2, RIDE if ride else HAT, loudness * strength * (0.7 if ride else 0.8)))
        for beat in (1, 3):
            out.append((at + beat, 0.2, PEDAL_HAT, loudness * 0.7))
            out.append((at + beat, 0.2, SNARE, loudness * (0.62 if ride else 0.5)))
        for beat in (0, 2):
            out.append((at + beat, 0.2, KICK, loudness * 0.85))
        if fills and bar % 8 == 7:
            for i, key in enumerate((SNARE, SNARE, HIGH_TOM, HIGH_TOM, MID_TOM, LOW_TOM)):
                out.append((at + 2 + i / 3, 0.2, key, loudness * (0.75 + 0.07 * i)))
            out.append((at + 4, 0.5, CRASH, loudness * 0.8))
    return out


def march_kit(bars, loudness=0.6):
    """2 beats per bar"""
    out = []
    for bar in range(bars):
        at = bar * 2
        out += [(at, 0.2, KICK, loudness), (at + 1, 0.2, KICK, loudness * 0.8)]
        out += [(at + 0.5, 0.2, SNARE, loudness * 0.7), (at + 1.5, 0.2, SNARE, loudness * 0.75)]
        out += [(at + i / 4, 0.1, HAT, loudness * (0.5 if i % 2 == 0 else 0.3)) for i in range(8)]
        if bar % 8 == 7:
            out += [(at + 1 + i / 8, 0.1, SNARE, loudness * (0.45 + 0.05 * i)) for i in range(8)]
            out.append((at + 2, 0.5, CRASH, loudness * 0.75))
    return out


def obbligato(chords, low, high, loudness=0.5, seed=5):
    """A clarinet that runs through the chords in eighth notes, always landing on a chord note on the beat."""
    human = np.random.default_rng(seed)
    out = []
    key, up = (low + high) // 2, True
    for bar, name in enumerate(chords):
        pitches = songs.chord(name)[1]
        if bar % 8 == 7:  # breathe
            out.append((bar * 4, 1.6, min((k for k in range(low, high) if k % 12 in pitches), key=lambda k: abs(k - key)), loudness))
            continue
        for eighth in range(8):
            if eighth in (0, 3, 6) and human.random() < 0.18:
                continue
            step = range(key + 1, high + 1) if up else range(key - 1, low - 1, -1)
            following = next((k for k in step if k % 12 in pitches), None)
            if following is None:
                up = not up
                step = range(key + 1, high + 1) if up else range(key - 1, low - 1, -1)
                following = next(k for k in step if k % 12 in pitches)
            if eighth % 2:  # between the beats: lean into the next note from a half step below
                after = following
                passing = after - 1 if up and after - key > 2 else after
                out.append((bar * 4 + eighth / 2, 0.42, passing, loudness * 0.8))
                key = passing if passing == after else key
            else:
                out.append((bar * 4 + eighth / 2, 0.45, following, loudness))
                key = following
            if human.random() < 0.12:
                up = not up
    return out


def button(beat, root, loudness=0.9):
    """Shave and a haircut, two bits: (melody, beats). `root` is the key of the tune's last note."""
    tune = [(0, 0.9, 0), (1, 0.42, -5), (1.5, 0.42, -5), (2, 0.9, -3), (3, 0.9, -5), (5, 0.8, -1), (6, 0.9, 0)]
    return [(beat + at, length, root + step, loudness) for at, length, step in tune]


# ---- Menu music ----

# How the ball game waltz goes in 4/4: the beats that a bar's 1, 2 or 3 notes come on, from plain to jazzy.
PLAIN = {1: ((0, 3.6),), 2: ((0, 2.8), (3, 0.9)), 3: ((0, 0.95), (1, 0.95), (2, 1.8))}
JAZZY = {1: ((-0.5, 4.0),), 2: ((0, 2.3), (2.5, 1.3)), 3: ((0, 0.9), (1.5, 0.9), (3, 0.95))}


def ball_game_in_four(style, keys, loudness=1.0, bars=songs.BALL_GAME):
    out = []
    for bar, text in enumerate(bars):
        notes = [note for note in songs.melody(text)[0]]
        rests = text.startswith("-")
        if len(notes) == 2 and rests:  # "for it's"
            spots = ((2, 0.9), (3, 0.9))
        elif len(notes) == 1 and rests:
            continue
        else:
            spots = (style if bar % 4 != 3 else PLAIN)[len(notes)] if notes else ()
        for (at, length), (_, _, key) in zip(spots, notes):
            out.append((max(0, bar * 4 + at), length, key + keys, loudness))
    return out


def menu_ball_game():
    """Take Me Out to the Ball Game as a swing tune: organ, then trumpet and clarinet, then everybody a step higher."""
    tempo = 184
    chords = songs.BALL_GAME_CHORDS
    intro, tag = 4, 12
    human = band.Humans(2)
    parts = {name: [] for name in (KIT, BASS, TUBA, PIANO, TRUMPET, CLARINET, TROMBONE)}
    keys = []

    def moved(name, keys_up):
        root, _, bass = songs.chord(name)
        names = "C C# D D# E F F# G G# A A# B".split()
        kind = name.partition("/")[0][len(name.partition("/")[0].rstrip("m67o")) :]
        slash = "" if bass == root else "/" + names[(bass + keys_up) % 12]
        return names[(root + keys_up) % 12] + kind + slash

    def at(bar):
        return bar * 4

    in_f = [moved(name, 5) for name in chords]
    in_g = [moved(name, 7) for name in chords]

    # In: the last line of the song over a drum pickup
    line = ball_game_in_four(PLAIN, 5, 0.95, songs.BALL_GAME[28:31])
    keys += line + shift(line, 0, -12, 0.6)
    parts[KIT] += [(i, 0.2, STICK, 0.7) for i in range(4)] + shift(swing_kit(3, 0.5, ride=False, fills=False), 4)
    parts[TUBA] += two_beat(in_f[28:31] + ["C7"], 4)
    parts[PIANO] += off_beats(in_f[28:31] + ["C7"], 4, 57)
    parts[KIT] += [(12 + i / 3, 0.2, key, 0.5 + 0.03 * i) for i, key in enumerate([SNARE] * 6 + [HIGH_TOM] * 3 + [LOW_TOM] * 3)]

    # First time: organ over a two-beat rhythm
    start = at(intro)
    line = ball_game_in_four(PLAIN, 5)
    keys += shift(harmonize(line, lambda beat: in_f[int(beat // 4) % 32]), start)
    parts[TUBA] += shift(two_beat(in_f, 4), start)
    parts[PIANO] += shift(off_beats(in_f, 4, 57), start)
    parts[KIT] += shift(swing_kit(32, 0.55, ride=False), start)

    # Second time: the trumpet has the tune and the clarinet runs around it. The organ only stabs.
    start = at(intro + 32)
    line = ball_game_in_four(JAZZY, 5, 0.82)
    parts[TRUMPET] += shift(line, start)
    parts[CLARINET] += shift(obbligato(in_f, 65, 86, 0.6), start)
    parts[BASS] += shift(walk(in_f), start)
    parts[PIANO] += shift(off_beats(in_f, 4, 57, 0.4, (1.5, 3.0)), start)
    keys += shift(off_beats(in_f, 4, 60, 0.42, (3.5,), 0.4), start)
    parts[KIT] += shift(swing_kit(32, 0.62), start)

    # Third time, a step higher: organ and trumpet together, trombone below
    start = at(intro + 64)
    line = ball_game_in_four(JAZZY, 7)
    keys += shift(harmonize(line, lambda beat: in_g[int(beat // 4) % 32]), start) + shift(line, start, 12, 0.3)
    parts[TRUMPET] += shift(line, start, 0, 0.8)
    parts[TROMBONE] += shift(
        [(bar * 4 + hit, length, near(songs.chord(name)[1], 50)[(bar + i) % 3], 0.7)
         for bar, name in enumerate(in_g) for i, (hit, length) in enumerate(((0, 2.4), (2.5, 1.3)))], start)  # fmt: skip
    parts[CLARINET] += shift(obbligato(in_g, 74, 91, 0.45, 11), start)
    parts[BASS] += shift(walk(in_g), start)
    parts[PIANO] += shift(off_beats(in_g, 4, 59, 0.44), start)
    parts[KIT] += shift(swing_kit(32, 0.72), start)

    # Out: "at the old ball game" twice more, and shave and a haircut
    start = at(intro + 96)
    last = songs.BALL_GAME[27:31]
    end_chords = [moved(name, 7) for name in ("A7", "D7", "G7", "C")]
    for again in range(2):
        line = ball_game_in_four(PLAIN, 7, 1.0, last)
        keys += shift(harmonize(line, lambda beat: end_chords[int(beat // 4) % 4]), start)
        parts[TRUMPET] += shift(line, start, 0, 0.8)
        parts[BASS] += shift(walk(end_chords), start)
        parts[PIANO] += shift(off_beats(end_chords, 4, 59, 0.44), start)
        parts[KIT] += shift(swing_kit(4, 0.72, fills=False), start)
        start += 16
    end = button(start, 67)
    keys += end + shift(end, 0, 12, 0.5) + [(start + 6, 1.6, key, 0.7) for key in (59, 62, 71, 74)]
    for name, down in ((TRUMPET, 0), (CLARINET, -12), (TROMBONE, 12), (TUBA, 24)):
        parts[name] += shift(end, 0, 12 - down if name == CLARINET else -down, 0.85)
    parts[KIT] += [(start + 5, 0.2, SNARE, 0.9), (start + 6, 0.2, SNARE, 0.95), (start + 6, 0.2, KICK, 0.95), (start + 6, 1, CRASH, 0.8)]

    total = swing(start + 8) * 60 / tempo + 1.2
    played = {name: human(seconds(notes, tempo, swung=True)) for name, notes in parts.items()}
    room = band.play(played, total)
    keyboard = organ.rotate(organ.play(human(seconds(keys, tempo, swung=True), touch=0.02), total))
    mix = 0.36 * keyboard / np.abs(keyboard).max() + 0.60 * room / np.abs(room).max()
    # The first two times have fewer players
    bar = 4 * 60 / tempo * RATE
    mix *= 10 ** (np.interp(np.arange(mix.shape[1]) / bar, (35, 36, 67, 68), (4.5, 2.0, 2.0, 0.0)) / 20)
    return master(organ.echo(mix, 1.1, 0.16), MENU_LOUDNESS)


def _maple_leaf():
    """The Maple Leaf Rag's notes, from the free score in the music21 library: (right hand, left hand, beats)."""
    from music21 import corpus

    score = corpus.parse("joplin/maple_leaf_rag")
    hands = []
    total = 0.0
    for part in score.parts[:2]:
        part = part.expandRepeats() if part.hasMeasures() else part
        notes = []
        for note in part.flatten().stripTies(matchByPitch=True).notes:
            for pitch in note.pitches:
                notes.append((float(note.offset), float(note.quarterLength), pitch.midi, 0.8))
        hands.append(notes)
        total = max(total, max(at + length for at, length, _, _ in notes))
    return hands[0], hands[1], total


def menu_maple_leaf():
    """Scott Joplin's Maple Leaf Rag of 1899, for organ, piano, tuba and drums."""
    tempo = 88
    human = band.Humans(4)
    right, left, beats = _maple_leaf()
    top = {}
    for note in right:
        if note[0] not in top or note[2] > top[note[0]][2]:
            top[note[0]] = note
    low = [note for note in left if note[2] < 48]
    bottom = {}
    for note in low:
        if note[0] not in bottom or note[2] < bottom[note[0]][2]:
            bottom[note[0]] = note
    section = 32.0  # 16 bars
    parts = {KIT: [], TUBA: [], PIANO: [], CLARINET: [], TRUMPET: []}
    parts[TUBA] = [(at, min(length, 0.45), key + 12 if key < 29 else key, 0.75) for at, length, key, _ in bottom.values()]
    parts[PIANO] = [(at, length, key, 0.55) for at, length, key, _ in left + right]
    parts[KIT] = shift(march_kit(int(beats // 2), 0.5), right[0][0] // 1 if right[0][0] > 1 else 0.5 if left[0][0] == 0 else 0)
    for note in top.values():  # every other section has horns on top of the tune
        part = int(note[0] // section) % 4
        if part == 1:
            parts[CLARINET].append((note[0], note[1] * 0.9, note[2], 0.6))
        elif part == 3:
            parts[TRUMPET].append((note[0], note[1] * 0.85, note[2] - 12 if note[2] > 84 else note[2], 0.6))
    keys = [(at, length * 0.9, key, 0.8) for at, length, key, _ in right]
    total = beats * 60 / tempo + 1.6
    room = band.play({name: human(seconds(notes, tempo), spread=0.004) for name, notes in parts.items()}, total)
    keyboard = organ.rotate(organ.play(seconds(keys, tempo), total))
    mix = 0.36 * keyboard / np.abs(keyboard).max() + 0.60 * room / np.abs(room).max()
    return master(organ.echo(mix, 1.1, 0.16), MENU_LOUDNESS)


# ---- The stadium organ alone ----


def organ_track(keys, tempo, beats, swung=False, drawbars=organ.BRIGHT, kit=(), tail=1.7, loudness=-14.5):
    total = beats * 60 / tempo + tail
    sound = organ.rotate(organ.play(seconds(keys, tempo, swung=swung), total, drawbars))
    sound = 0.45 * sound / np.abs(sound).max()
    if kit:
        room = band.play({KIT: seconds(list(kit), tempo, swung=swung)}, total)
        sound = sound + 0.42 * room / np.abs(room).max()
    return master(organ.echo(sound, 1.9, 0.34, slap=0.5), loudness, fade=0.6)


def with_chords(text, chords, beats, keys=0, hits=(0.5, 1.5), low=52, pickup=0.0, pedal=True):
    """A tune with the left hand and the pedals under it. `chords` has one per bar of `beats`."""
    tune, length = lead(text)
    chord_at = lambda at: chords[min(len(chords) - 1, max(0, int((at - pickup) // beats)))]
    out = harmonize(tune, chord_at)
    out += shift(off_beats(chords, beats, low, 0.4, hits, 0.3), pickup)
    if pedal:
        out += shift([(at, size, key, 0.8) for at, size, key, _ in two_beat(chords, beats)], pickup)
    return shift(out, 0, keys), length


def menu_medley():
    """The ballpark organist's favorites: Camptown Races, the Can-Can, Yankee Doodle and the William Tell finale."""
    tempo = 126
    keys, at = [], 0.0
    keys += [(0, 0.45, 67, 0.9), (0.5, 0.45, 69, 0.9), (1, 0.45, 71, 0.9), (1.5, 0.45, 74, 0.9), (2, 1.8, 65, 0.8), (2, 1.8, 71, 0.8), (2, 1.8, 74, 0.9), (2, 1.8, 77, 0.9), (2, 1.8, 43, 0.9)]  # fmt: skip
    at = 4.0
    drums = [(2 + i / 4, 0.1, SNARE, 0.3 + 0.05 * i) for i in range(8)]
    yankee = "C G7 C G7 C F G7 C".split()
    for text, chords, up in (
        (songs.CAMPTOWN, songs.CAMPTOWN_CHORDS, 5),
        (songs.CAMPTOWN, songs.CAMPTOWN_CHORDS, 7),
        (songs.CAN_CAN, songs.CAN_CAN_CHORDS, 0),
        (songs.CAN_CAN, songs.CAN_CAN_CHORDS, 2),
        (songs.YANKEE_DOODLE, yankee, -2),
        (songs.YANKEE_DOODLE, yankee, 0),
        (songs.WILLIAM_TELL, songs.WILLIAM_TELL_CHORDS, 5),
        (songs.WILLIAM_TELL, songs.WILLIAM_TELL_CHORDS, 7),
    ):
        low = 52 if up >= 0 else 54
        notes, length = with_chords(text, chords, 2, up, low=low)
        keys += shift(notes, at)
        drums += shift(march_kit(int(length // 2), 0.5), at)
        at += length
    end = [(at + 0.5 * beat, 0.5 * length, key, loud) for beat, length, key, loud in button(0, 79)]
    keys += end + shift(end, 0, -12, 0.7) + [(at + 3, 0.9, key, 0.8) for key in (43, 59, 62, 71, 74)]
    drums += [(at + 2.5, 0.2, SNARE, 0.9), (at + 3, 0.2, SNARE, 0.9), (at + 3, 0.2, KICK, 0.9), (at + 3, 1, CRASH, 0.7)]
    return organ_track(keys, tempo, at + 4, kit=drums, loudness=MENU_LOUDNESS, tail=1.4)


def stretch():
    """Take Me Out to the Ball Game the way a ballpark sings it: a slow line to find the note, then the chorus."""
    tempo = 144  # include/game/mods/stretch.h has the times of the words
    chords = songs.BALL_GAME_CHORDS
    line, _ = lead(" ".join(songs.BALL_GAME[28:32]), 0.9)
    start = 12.0
    keys = harmonize(line, lambda at: ("D7", "G7", "C", "G7")[min(3, int(at // 3))])
    keys += [(bar * 3, 2.7, 29 + (songs.chord(name)[2] - 29) % 12, 0.8) for bar, name in enumerate(("D7", "G7", "C", "G7"))]
    keys += [(bar * 3, 2.7, key, 0.35) for bar, name in enumerate(("D7", "G7", "C", "G7")) for key in near(songs.chord(name)[1], 52)]
    tune, length = lead(" ".join(songs.BALL_GAME))
    tune = harmonize(tune, lambda at: chords[min(31, int(at // 3))])
    keys += shift(tune, start)
    for bar, name in enumerate(chords[:31]):
        bass = 29 + (songs.chord(name)[2] - 29) % 12
        keys.append((start + bar * 3, 0.85, bass, 0.85))
        for beat in (1, 2):
            keys += [(start + bar * 3 + beat, 0.4, key, 0.36) for key in near(songs.chord(name)[1], 52)]
    end = start + 96
    keys += [(end - 1, 0.3, 67, 0.9), (end - 1, 0.3, 71, 0.8), (end, 2.6, 60, 0.8), (end, 2.6, 64, 0.8), (end, 2.6, 67, 0.8), (end, 2.6, 72, 1.0), (end, 2.6, 76, 0.9), (end, 2.6, 36, 0.9)]  # fmt: skip
    # Claps on 2 and 3 from "root, root, root", and the crowd's favorite: one, two, three
    claps = [(start + bar * 3 + beat, 0.2, CLAP, 0.5) for bar in range(16, 24) for beat in (1, 2)]
    return organ_track(keys, tempo, end + 3, drawbars=organ.FULL, kit=claps + [(end, 0.5, CRASH, 0.5)], loudness=-15.0)


def rally_climb():
    """The chords that climb while everybody claps faster."""
    keys, claps = [], []
    for step in range(8):
        at = step
        for i in range(2):
            keys += [(at + i * 0.5, 0.36, 60 + step + k, 0.8) for k in (0, 4, 7, 12)]
        keys.append((at, 0.4, 36 + step, 0.9))
        claps += [(at, 0.1, CLAP, 0.7)] + ([(at + 0.5, 0.1, CLAP, 0.6)] if step >= 4 else [])
    keys += [(8, 1.4, key, 0.95) for key in (44, 60, 63, 68, 72, 75, 80)]
    return organ_track(keys, 150, 9.6, kit=claps)


def rally_clap():
    """Clap, clap, clap-clap-clap, clap-clap-clap-clap, let's go: played by the organ."""
    beats = [0, 1, 2, 2.5, 3, 4, 4.5, 5, 5.5, 6, 6.5]
    chords = [(60, 64, 67, 72)] * 5 + [(60, 65, 69, 72)] * 4 + [(59, 65, 67, 74), (60, 64, 67, 76)]
    keys, claps = [], []
    for at, notes in zip(beats, chords):
        keys += [(at, 0.34 if at < 6.5 else 1.2, key, 0.85) for key in notes] + [(at, 0.34, notes[0] - 24, 0.8)]
        claps.append((at, 0.1, CLAP, 0.8))
    return organ_track(keys, 138, 7.8, kit=claps)


def mountain_king():
    """Faster and faster"""
    tune, length = lead(songs.MOUNTAIN_KING, 0.9, 0, 0.6)
    second = shift(tune, length, 12)
    keys = tune + second + shift(second, 0, -12, 0.6)
    for beat in range(int(length)):
        for again in (0, 1):
            bar = beat // 4
            root = 45 if bar in (0, 2) else (47 if beat % 4 < 2 else 46) if bar == 1 else 48
            keys.append((length * again + beat, 0.4, root - 12 if beat % 2 == 0 else root, 0.7))
    keys = [(_faster(at), _faster(at + size) - _faster(at), key, loud) for at, size, key, loud in keys]
    end = _faster(32)
    keys += [(end, 1.2, key, 1.0) for key in (33, 57, 60, 64, 69, 72, 76, 81)]
    return organ_track(keys, 60, end + 1.2)


def _faster(beat):
    """Seconds at a beat when the tempo goes from 150 to 270 over 32 beats."""
    first, last, beats = 150 / 60, 270 / 60, 32
    rate = np.log(last / first) / beats
    return (1 - np.exp(-rate * beat)) / (rate * first)


def tune_track(text, chords, beats, tempo, keys=0, pickup=0.0, **options):
    notes, length = with_chords(text, chords.split(), beats, keys, pickup=pickup, **options)
    return organ_track(notes, tempo, length)


def funeral_march():
    tune, length = lead(songs.FUNERAL_MARCH, 0.9)
    keys = tune + shift(tune, 0, -12, 0.7)
    keys += [(beat, 0.9, key, 0.6) for beat in range(8) for key in ((36, 43, 51) if beat % 2 == 0 else (36, 44, 51))]
    return organ_track(keys, 96, length, drawbars=organ.MELLOW)


def three_blind_mice():
    return tune_track(songs.THREE_BLIND_MICE, "C C C", 4, 168, 5, hits=(1, 3))


# In the order of OWN_TRACK
TRACKS = {
    "menu_ball_game": menu_ball_game,
    "menu_maple_leaf": menu_maple_leaf,
    "menu_medley": menu_medley,
    "stretch": stretch,
    # Rallies
    "rally_climb": rally_climb,
    "rally_clap": rally_clap,
    "mountain_king": mountain_king,
    "william_tell": lambda: tune_track(songs.WILLIAM_TELL, " ".join(songs.WILLIAM_TELL_CHORDS), 2, 138, 5),
    "can_can": lambda: tune_track(songs.CAN_CAN, " ".join(songs.CAN_CAN_CHORDS), 2, 152),
    "first_call": lambda: tune_track(songs.FIRST_CALL, "C C C C C", 2, 104, hits=(), pedal=False),
    # New batters
    "camptown": lambda: tune_track(songs.CAMPTOWN[: songs.CAMPTOWN.index("C4:.75")].rstrip("| "), "C C G7 G7 C C G7 C", 2, 126, 5),
    "saints": lambda: tune_track(songs.SAINTS, "C C C C C C G7", 4, 216, 5, 3.0, hits=(1, 3)),
    "cucaracha": lambda: tune_track(songs.CUCARACHA, "F F C7 F", 4, 184, 2, 1.5, hits=(1, 3)),
    "yankee_doodle": lambda: tune_track(songs.YANKEE_DOODLE, "C G7 C G7 C F G7 C", 2, 126),
    "toreador": lambda: tune_track(songs.TOREADOR, "F F C7", 4, 132, 0, hits=(1, 3)),
    "entertainer": lambda: tune_track(songs.ENTERTAINER, "C F C G7 C", 2, 84, 0, 0.5),
    # Strikeouts
    "funeral_march": funeral_march,
    "three_blind_mice": three_blind_mice,
    # A new pitcher
    "weasel": lambda: tune_track(songs.POP_GOES_THE_WEASEL, "C C C C Dm C", 2, 132, 5, hits=(1,)),
}


def write(name, out):
    sound = TRACKS[name]()
    pcm = (sound.T * 32767).round().astype("<i2").tobytes()
    with wave.open(str(out / f"{name}.wav"), "wb") as file:
        file.setparams((2, 2, RATE, 0, "NONE", None))
        file.writeframes(pcm)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(out / f"{name}.wav"), "-b:a", "192k", str(out / f"{name}.mp3")], check=True)
    adp = subprocess.run([str(out / "adp")], input=pcm, stdout=subprocess.PIPE, check=True).stdout
    (out / f"{name}.adp").write_bytes(adp + bytes(-len(adp) % SECTOR))
    return name, sound.shape[1] / RATE


def main():
    out = Path(sys.argv[1])
    names = sys.argv[2:] or list(TRACKS)
    out.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O3", "-o", str(out / "adp"), str(Path(__file__).with_name("adp.c"))], check=True)
    with ProcessPoolExecutor(4) as pool:
        for name, length in pool.map(write, names, [out] * len(names)):
            print(f"{name}: {length:.1f} s")
    if len(names) == len(TRACKS):
        tracks = [(out / f"{name}.adp").read_bytes() for name in TRACKS]
        sizes = b"".join(len(track).to_bytes(4, "big") for track in tracks)
        (out / "music.dat").write_bytes(sizes.ljust(SECTOR, b"\0") + b"".join(tracks))


if __name__ == "__main__":
    main()

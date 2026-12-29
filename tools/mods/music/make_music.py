#!/usr/bin/env python3
"""Record the mods' own music and pack it for the game.

    python tools/mods/music/make_music.py OUTPUT_DIR [NAME ...]

Writes a .wav and an .mp3 of every track to listen to, and music.dat for tools/mods/pack_code.py. With names, records only
those and leaves music.dat alone. The songs are in songs.py and are all in the public domain. The recordings are our own:
a computed organ (organ.py), with claps and cymbals from a free sound set (band.py). Needs numpy, a C compiler, ffmpeg, and FluidSynth
with FluidR3 (Debian packages fluidsynth and fluid-soundfont-gm).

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
from band import CLAP, CRASH, KIT
from organ import RATE

SECTOR = 0x8000


# ---- Helpers ----


def near(pitches, low):
    """The notes of a chord, close together from `low` up."""
    return sorted(low + (pitch - low) % 12 for pitch in pitches)


def seconds(notes, tempo):
    return [(at * 60 / tempo, length * 60 / tempo, key, loudness) for at, length, key, loudness in notes]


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


# ---- The left hand and the pedals ----


def two_beat(chords, beats, loudness=0.72):
    """The pedals: root on 1, fifth on 3."""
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


def off_beats(chords, beats, low=53, loudness=0.42, hits=(1.0, 3.0), length=0.32):
    out = []
    for bar, name in enumerate(chords):
        for hit in hits:
            out += [(bar * beats + hit, length, key, loudness) for key in near(songs.chord(name)[1], low)]
    return out


# ---- The tracks ----


def organ_track(keys, tempo, beats, drawbars=organ.BRIGHT, kit=(), tail=1.7, loudness=-14.5):
    total = beats * 60 / tempo + tail
    sound = organ.rotate(organ.play(seconds(keys, tempo), total, drawbars))
    sound = 0.45 * sound / np.abs(sound).max()
    if kit:
        room = band.play({KIT: seconds(list(kit), tempo)}, total)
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


# What answers the singer in the bars with a long note, in C: bar number, then the notes
ANSWERS = {
    2: "-:1 B4:.5 D5:.5 F5:.5 D5:.5", 3: "-:1 F5:.5 D5:.5 B4:.5 G4:.5",
    6: "-:1 D5:.5 E5:.5 F5:.5 F#5:.5", 7: "G5:.5 F5:.5 E5:.5 D5:.5 B4:.5 G4:.5",
    11: "-:1 F5:.5 E5:.5 D5:.5 A4:.5", 18: "-:1 B4:.5 D5:.5 F5:.5 D5:.5", 22: "-:1 F5:.5 E5:.5 C5:.5 A4:.5",
    24: "-:1 A4+F5:.4 -:.6 A4+F5:.4", 25: "-:1 A4+F5:.4 -:.6 A4+F5:.4",
    28: "-:1 F#4+D5:.4 -:.6 F#4+D5:.4", 29: "-:1 F4+D5:.4 -:.6 F4+D5:.4",
    30: "-:1 E5:.5 G5:.5 A5:.5 B5:.5", 31: "G5:.5 E5:.5 D5:.5 C5:.5 B4:.5 G4:.5",
}  # fmt: skip


def ball_game(first=0, last=32, keys=0, loudness=1.0, longest=1.7):
    """The tune. Its long notes let go early, which leaves room for an answer and keeps it moving."""
    notes, _ = songs.melody(" ".join(songs.BALL_GAME[first:last]))
    return [(at, min(length * 0.92, longest), key + keys, loudness) for at, length, key in notes]


def answers(first=0, last=32, keys=0, loudness=0.6):
    out = []
    for bar in range(first, last):
        if bar in ANSWERS:
            out += shift(lead(ANSWERS[bar], loudness, keys, 0.85)[0], (bar - first) * 3)
    return out


def stretch():
    """Take Me Out to the Ball Game the way a ballpark sings it: one line to find the note, then the chorus."""
    tempo = 180  # include/game/mods/stretch.h has the times of the words
    chords = songs.BALL_GAME_CHORDS
    line, _ = lead(" ".join(songs.BALL_GAME[28:32]), 0.9)
    start = 12.0
    keys = harmonize(line, lambda at: ("D7", "G7", "C", "G7")[min(3, int(at // 3))])
    keys += [(bar * 3, 2.7, 29 + (songs.chord(name)[2] - 29) % 12, 0.8) for bar, name in enumerate(("D7", "G7", "C", "G7"))]
    keys += [(bar * 3, 2.7, key, 0.35) for bar, name in enumerate(("D7", "G7", "C", "G7")) for key in near(songs.chord(name)[1], 52)]
    tune = harmonize(ball_game(longest=2.2), lambda at: chords[min(31, int(at // 3))])
    keys += shift(tune + answers(0, 31, 0, 0.5), start)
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

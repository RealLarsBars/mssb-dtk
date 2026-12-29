"""The songs, written out by hand. All of them were published before 1909, so nobody owns them any more.

A melody is a string of notes with their lengths in beats: "C4:1 E4:.5 -:.5" (a rest is "-").
"""

import re

STEPS = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def key_of(name):
    match = re.fullmatch(r"([A-G])([#b]?)(-?\d)", name)
    return 12 * (int(match[3]) + 1) + STEPS[match[1]] + {"#": 1, "b": -1, "": 0}[match[2]]


def melody(text):
    """[(beat, length, key)] and the total length."""
    at, notes = 0.0, []
    for word in text.replace("|", " ").split():
        name, length = word.split(":")
        length = float(length)
        if name != "-":
            notes += [(at, length, key_of(one)) for one in name.split("+")]
        at += length
    return notes, at


KINDS = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "m7": (0, 3, 7, 10), "o": (0, 3, 6, 9), "6": (0, 4, 7, 9)}


def chord(name):
    """(root, notes, bass), each from 0 to 11."""
    name, _, bass = name.partition("/")
    match = re.fullmatch(r"([A-G][#b]?)(.*)", name)
    root = key_of(match[1] + "4") % 12
    return root, [(root + step) % 12 for step in KINDS[match[2]]], key_of(bass + "4") % 12 if bass else root


# Take Me Out to the Ball Game: Albert Von Tilzer and Jack Norworth, 1908. The chorus, one bar of 3 beats per item.
BALL_GAME = [
    "C4:2 C5:1", "A4:1 G4:1 E4:1", "G4:3", "D4:3", "C4:2 C5:1", "A4:1 G4:1 E4:1", "G4:3", "-:3",
    "A4:1 G#4:1 A4:1", "E4:1 F4:1 G4:1", "A4:2 F4:1", "D4:3", "A4:2 A4:1", "A4:1 B4:1 C5:1", "D5:1 B4:1 A4:1",
    "G4:1 E4:1 D4:1", "C4:2 C5:1", "A4:1 G4:1 E4:1", "G4:3", "D4:2 D4:1", "C4:2 D4:1", "E4:1 F4:1 G4:1", "A4:3",
    "-:1 A4:1 B4:1", "C5:3", "C5:3", "C5:1 B4:1 A4:1", "G4:1 F#4:1 G4:1", "A4:3", "B4:3", "C5:3", "C5:2 -:1",
]  # fmt: skip
BALL_GAME_CHORDS = (
    "C C G7 G7 C C G7 G7 A7 A7 Dm Dm D7 D7 G7 G7 C C G7 G7 C C7 F F F F#o C/G A7 D7 G7 C C"
).split()

CAMPTOWN = (  # Camptown Races: Stephen Foster, 1850. 2 beats per bar.
    "G4:.5 G4:.5 E4:.5 G4:.5 | A4:.5 G4:.5 E4:1 | E4:.5 D4:1.5 | E4:.5 D4:1.5 |"
    "G4:.5 G4:.5 E4:.5 G4:.5 | A4:.5 G4:.5 E4:1 | D4:.75 E4:.25 D4:1 | C4:2 |"
    "C4:.75 C4:.25 E4:.5 G4:.5 | C5:2 | A4:.75 A4:.25 C5:.5 A4:.5 | G4:2 |"
    "G4:.5 G4:.5 E4:.5 G4:.5 | A4:.5 G4:.5 E4:1 | D4:.5 E4:.25 F4:.25 E4:.5 D4:.5 | C4:2"
)
CAMPTOWN_CHORDS = "C C G7 G7 C C G7 C C C F C C C G7 C".split()

CAN_CAN = (  # Infernal Galop: Jacques Offenbach, 1858. 2 beats per bar.
    "C5:2 | D5:.5 F5:.5 E5:.5 D5:.5 | G5:1 G5:1 | G5:.5 A5:.5 E5:.5 F5:.5 |"
    "D5:1 D5:1 | D5:.5 F5:.5 E5:.5 D5:.5 | C5:.5 C6:.5 B5:.5 A5:.5 | G5:.5 F5:.5 E5:.5 D5:.5 |"
    "C5:2 | D5:.5 F5:.5 E5:.5 D5:.5 | G5:1 G5:1 | G5:.5 A5:.5 E5:.5 F5:.5 |"
    "D5:1 D5:1 | D5:.5 F5:.5 E5:.5 D5:.5 | C5:.5 G5:.5 D5:.5 E5:.5 | C5:1 C5:1"
)
CAN_CAN_CHORDS = "C G7 C C G7 G7 C G7 C G7 C C G7 G7 C C".split()

WILLIAM_TELL = (  # William Tell, the finale of the overture: Gioachino Rossini, 1829. 2 beats per bar.
    "G4:.25 G4:.25 G4:.5 G4:.25 G4:.25 G4:.5 | G4:.25 G4:.25 C5:.5 D5:.5 E5:.5 |"
    "G4:.25 G4:.25 G4:.5 G4:.25 G4:.25 C5:.5 | E5:.25 E5:.25 D5:.5 B4:.5 G4:.5 |"
    "G4:.25 G4:.25 G4:.5 G4:.25 G4:.25 G4:.5 | G4:.25 G4:.25 C5:.5 D5:.5 E5:.5 |"
    "C5:.25 E5:.25 G5:1 F5:.25 E5:.25 | D5:.5 C5:.5 E5:.5 C5:.5"
)
WILLIAM_TELL_CHORDS = "C C C G7 C C C/G C".split()

ENTERTAINER = (  # The Entertainer: Scott Joplin, 1902. 2 beats per bar, after 2 short notes that lead in.
    "D4:.25 D#4:.25 | E4:.25 C5:.5 E4:.25 C5:.5 E4:.25 C5:1.5 -:.25 C5:.25 D5:.25 D#5:.25 |"
    "E5:.25 C5:.25 D5:.25 E5:.5 B4:.25 D5:.5 | C5:1.5"
)
SAINTS = (  # When the Saints Go Marching In: a spiritual from the 1800s. 4 beats per bar, after 3 that lead in.
    "C4:1 E4:1 F4:1 | G4:4 | -:1 C4:1 E4:1 F4:1 | G4:4 | -:1 C4:1 E4:1 F4:1 | G4:2 E4:2 | C4:2 E4:2 | D4:4"
)
YANKEE_DOODLE = (  # From the 1700s. 2 beats per bar.
    "C5:.5 C5:.5 D5:.5 E5:.5 | C5:.5 E5:.5 D5:1 | C5:.5 C5:.5 D5:.5 E5:.5 | C5:1 B4:1 |"
    "C5:.5 C5:.5 D5:.5 E5:.5 | F5:.5 E5:.5 D5:.5 C5:.5 | B4:.5 G4:.5 A4:.5 B4:.5 | C5:1 C5:1"
)
CUCARACHA = (  # La Cucaracha: a Mexican folk song from the 1800s. 4 beats per bar, after 3 short notes that lead in.
    "C4:.5 C4:.5 C4:.5 | F4:1.5 A4:1 C4:.5 C4:.5 C4:.5 | F4:1.5 A4:2.5 |"
    "F4:1 F4:.5 E4:.5 E4:.5 D4:.5 D4:.5 | C4:2"
)
TOREADOR = (  # The Toreador Song from Carmen: Georges Bizet, 1875. 4 beats per bar.
    "C5:1 D5:.75 C5:.25 A4:1 A4:1 | A4:.75 G4:.25 A4:.75 Bb4:.25 A4:2 | Bb4:1 G4:.75 C5:.25 A4:2"
)
MOUNTAIN_KING = (  # In the Hall of the Mountain King: Edvard Grieg, 1875. 4 beats per bar.
    "A3:.5 B3:.5 C4:.5 D4:.5 E4:.5 C4:.5 E4:1 | D#4:.5 B3:.5 D#4:1 D4:.5 Bb3:.5 D4:1 |"
    "A3:.5 B3:.5 C4:.5 D4:.5 E4:.5 C4:.5 E4:.5 A4:.5 | G4:.5 E4:.5 C4:.5 E4:.5 G4:2"
)
FUNERAL_MARCH = (  # Frederic Chopin, 1839. 4 beats per bar.
    "C4:1 C4:.75 C4:.25 C4:1 Eb4:.75 D4:.25 | D4:.75 C4:.25 C4:.75 B3:.25 C4:2"
)
THREE_BLIND_MICE = "E4:1 D4:1 C4:2 | E4:1 D4:1 C4:2 | G4:1 F4:.67 F4:.33 E4:2"  # from 1609
POP_GOES_THE_WEASEL = (  # From the 1850s. In beats of 3 short notes.
    "C4:.67 C4:.33 D4:.67 D4:.33 | E4:.33 G4:.33 E4:.33 C4:.67 G3:.33 | C4:.67 C4:.33 D4:.67 F4:.33 | E4:1 C4:1 |"
    "A4:1 D4:.67 F4:.33 | E4:1 C4:1"
)
FIRST_CALL = (  # The bugle call that opens horse races, from the 1800s. 2 beats per bar.
    "G4:.25 C5:.25 | E5:.25 G5:.125 G5:.125 G5:.25 E5:.125 E5:.125 E5:.25 C5:.25 E5:.25 C5:.25 | G4:.75 G4:.25 C5:.25"
    " E5:.25 | G5:.25 G5:.125 G5:.125 E5:.25 G5:.25 C5:1.5"
)

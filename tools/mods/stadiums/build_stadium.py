#!/usr/bin/env python3
"""Builds a new stadium file.

    python tools/mods/stadiums/build_stadium.py pinthouse out.dat ZZZZ.dat

ZZZZ.dat is the one from your own copy of the game: the new parks borrow some of its pictures and
models, so the result must never be committed. Parts of it do as well: give them as FILE@OFFSET,
such as stadiums.bin@0x06CFD000, with the place in ZZZZ.dat where the part begins.
Needs numpy, Pillow and shapely 2.1."""

import argparse
import importlib

from game_files import GameFiles
from stadium_file import write_stadium


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("park")
    parser.add_argument("out")
    parser.add_argument("zzzz", nargs="+")
    parser.add_argument("--art", help="folder with Hammer-Bro-2D.png, the drawing for the Toolshed's grass. Without it the crest is only a saw blade")
    args = parser.parse_args()
    pieces = [(path, int(start or "0", 0)) for path, _, start in (v.partition("@") for v in args.zzzz)]
    game = GameFiles(pieces, args.art)
    park = importlib.import_module(args.park)
    builder, images = park.build(game)
    collision = park.build_collision()
    data, _ = write_stadium(builder.parts, images, collision, game.sun_textures("yoshi_park"), getattr(park, "FIRST", ()), len(getattr(park, "CROWD", ())), getattr(park, "STRIPS", False))
    with open(args.out, "wb") as f:
        f.write(data)
    triangles = sum(len(g) // 3 for p in builder.parts for g in p.groups.values())
    print(f"{args.out}: {len(data)} bytes, {triangles} triangles, {len(collision.triangles)} collision triangles")


if __name__ == "__main__":
    main()

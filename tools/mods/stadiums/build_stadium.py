#!/usr/bin/env python3
"""Builds a new stadium file.

    python tools/mods/stadiums/build_stadium.py pinthouse ZZZZ.dat out.dat [--start 0x06CFD000]

ZZZZ.dat is the one from your own copy of the game: the new parks borrow some of its pictures, so
the result must never be committed. --start is for a part of ZZZZ.dat that begins at that offset.
Needs numpy, Pillow and shapely 2.1."""

import argparse
import importlib

from game_files import GameFiles
from stadium_file import write_stadium


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("park")
    parser.add_argument("zzzz")
    parser.add_argument("out")
    parser.add_argument("--start", type=lambda v: int(v, 0), default=0)
    args = parser.parse_args()
    game = GameFiles(args.zzzz, args.start)
    park = importlib.import_module(args.park)
    builder, images = park.build(game)
    collision = park.build_collision()
    data, _ = write_stadium(builder.parts, images, collision, game.sun_textures("yoshi_park"), getattr(park, "FIRST", ()), len(getattr(park, "CROWD", ())))
    with open(args.out, "wb") as f:
        f.write(data)
    triangles = sum(len(g) // 3 for p in builder.parts for g in p.groups.values())
    print(f"{args.out}: {len(data)} bytes, {triangles} triangles, {len(collision.triangles)} collision triangles")


if __name__ == "__main__":
    main()

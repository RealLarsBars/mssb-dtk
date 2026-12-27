"""A character that src/game/mods/pinthouse.c moves point by point: the points at rest, which bones move each one,
and where the bones are at the keys of an animation."""

import struct

import numpy as np

REST_BITS, MOVE_BITS, LIVE_BITS = 12, 11, 12  # behind the point, in the numbers of the file
HEADER = struct.Struct(">4H4I")


class Rig:
    def __init__(self):
        self.points = {}  # a corner of the model as it was built -> (its place at rest, (bone, share), (bone, share))
        self.keys = []  # (time, {bone: 4 by 4 matrix})
        self.hand = None  # like the points

    def write(self, corners):
        """corners: all points of the models that use this, in the order of the file. Gives the data and where in it
        the points begin that get drawn."""
        points = [self.points[c] for c in corners] + [self.hand]
        # Bones that never move apart count as one.
        moves = {}
        for bone in sorted({bone for _, *shares in points for bone, share in shares if share > 0}):
            moves.setdefault(b"".join(np.round(m[bone], 4).tobytes() for _, m in self.keys), []).append(bone)
        number = {bone: i for i, bones in enumerate(moves.values()) for bone in bones}
        out = bytearray(HEADER.size)

        def align(size):
            out.extend(bytes(-len(out) % size))
            return len(out)
        points_at = align(4)
        for rest, (a, share), (b, _) in points:
            out.extend(struct.pack(">3h4B", *(int(round(v * (1 << REST_BITS))) for v in rest), number[a], number.get(b, 0), int(round(share * 255)), 0))
        times_at = align(4)
        out.extend(b"".join(struct.pack(">h", time) for time, _ in self.keys))
        bones_at = align(4)
        last = {}
        for _, matrices in self.keys:
            for i, bones in enumerate(moves.values()):
                m = matrices[bones[0]]
                turn = quaternion(m[:3, :3])
                if i in last and np.dot(last[i], turn) < 0:
                    turn = -turn
                last[i] = turn
                out.extend(struct.pack(">7h", *(int(round(v * 32767)) for v in turn), *(int(round(v * (1 << MOVE_BITS))) for v in m[:3, 3])))
        live_at = align(32)
        out.extend(bytes(6 * len(points)))
        align(32)
        HEADER.pack_into(out, 0, len(points), len(moves), len(self.keys), 0, points_at, times_at, bones_at, live_at)
        return bytes(out), live_at


def quaternion(m):
    """x, y, z, w of a rotation."""
    values, vectors = np.linalg.eigh(np.array((
        (m[0, 0] - m[1, 1] - m[2, 2], m[0, 1] + m[1, 0], m[0, 2] + m[2, 0], m[2, 1] - m[1, 2]),
        (m[0, 1] + m[1, 0], m[1, 1] - m[0, 0] - m[2, 2], m[1, 2] + m[2, 1], m[0, 2] - m[2, 0]),
        (m[0, 2] + m[2, 0], m[1, 2] + m[2, 1], m[2, 2] - m[0, 0] - m[1, 1], m[1, 0] - m[0, 1]),
        (m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1], m[0, 0] + m[1, 1] + m[2, 2]))))
    return vectors[:, values.argmax()]

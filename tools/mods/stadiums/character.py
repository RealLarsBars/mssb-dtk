"""Reads a character's model out of ZZZZ.dat and stands it in a pose, to put it into a stadium as a model that keeps its shape.

A character's file holds its textures, its bones, its geometry and the lists that say which bones move each point."""

import struct

import numpy as np

TEXTURE, VERTEX_FORMAT = 1, 2  # kinds of display state
POSITION, NORMAL, COLOR, UV = 1, 2, 3, 5
SKIN_POINT = 12  # bytes of a point with its normal


def turn_to(start, end):
    """The shortest rotation from one direction to another."""
    a, b = np.array(start, float) / np.linalg.norm(start), np.array(end, float) / np.linalg.norm(end)
    v, c = np.cross(a, b), np.dot(a, b)
    k = np.array(((0, -v[2], v[1]), (v[2], 0, -v[0]), (-v[1], v[0], 0)))
    return np.eye(3) + k + k @ k / (1 + c)


class Character:
    """Points are in the game's way: y down, looking toward -z. Bones go by the ids that all characters share."""

    def __init__(self, data):
        self.data = data
        self.textures, bones, geometry, skin = struct.unpack_from(">4I", data)
        self.joints, self.parents = {}, {}  # bone id -> where it is, and the id of the bone it hangs on
        self.order = []
        self._read_bones(bones, 0x20, None, np.eye(4))
        self._read_points(geometry)
        self._read_weights(skin)

    def _read_bones(self, base, at, parent, above):
        data = self.data
        while at:
            control, _, following, _, child, _, bone = struct.unpack_from(">5I2H", data, base + at)
            place = np.eye(4)
            if control:
                kind = data[base + control]
                x, y, z, w = struct.unpack_from(">4f", data, base + control + 16)
                if kind & 4:
                    place[:3, :3] = ((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
                                     (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
                                     (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)))
                if kind & 8:
                    place[:3, 3] = struct.unpack_from(">3f", data, base + control + 32)
            place = above @ place
            self.order.append(bone)
            self.joints[bone], self.parents[bone] = place[:3, 3], parent
            if child:
                self._read_bones(base, child, bone, place)
            at = following

    def _read_points(self, geometry):
        data = self.data
        model = geometry + struct.unpack_from(">I", data, geometry + struct.unpack_from(">I", data, geometry + 16)[0])[0]
        points, _, uvs, _, display = struct.unpack_from(">5I", data, model)
        at, count, quant, _ = struct.unpack_from(">IHBB", data, model + points)
        both = np.frombuffer(data, ">i2", count * 6, model + at).reshape(count, 6).astype(float)
        self.points = both[:, :3] / (1 << (quant & 15))
        self.normals = both[:, 3:] / np.maximum(np.linalg.norm(both[:, 3:], axis=1), 1)[:, None]
        at, count, quant, _ = struct.unpack_from(">IHBB", data, model + uvs)
        kind = (">u1", ">i1", ">u2", ">i2", ">f4")[quant >> 4]
        self.uvs = np.frombuffer(data, kind, count * 2, model + at).reshape(count, 2) / (1 << (quant & 15))
        self.triangles = []  # (texture, wrap s, wrap t), three points, three uvs
        _, states, count = struct.unpack_from(">IIH", data, model + display)
        texture, kinds = None, 0
        for i in range(count):
            kind, _, _, setting, at, size = struct.unpack_from(">BBHIII", data, model + states + 16 * i)
            if kind == TEXTURE and setting >> 13 & 7 == 0:  # the second one is a shine that goes over the first
                texture = (setting & 0x1FFF, setting >> 16 & 15, setting >> 20 & 15)
            elif kind == VERTEX_FORMAT:
                kinds = setting
            if at:
                self._read_shapes(model + at, size, kinds, texture)

    def _read_shapes(self, at, size, kinds, texture):
        fields = [(n, {2: "B", 3: "H"}[kinds >> 2 * n & 3]) for n in range(13) if kinds >> 2 * n & 3]
        corner = struct.Struct(">" + "".join(f for _, f in fields))
        names = [n for n, _ in fields]
        end = at + size
        while at < end:
            op = self.data[at] & 0xF8
            if op == 0:
                at += 1
                continue
            if op == 0x60:  # a setting of the graphics chip
                at += 5
                continue
            count = struct.unpack_from(">H", self.data, at + 1)[0]
            run = [dict(zip(names, corner.unpack_from(self.data, at + 3 + corner.size * i))) for i in range(count)]
            at += 3 + corner.size * count
            if op == 0x90:
                shapes = [run[i:i + 3] for i in range(0, count, 3)]
            elif op == 0x98:
                shapes = [(run[i + i % 2], run[i + 1 - i % 2], run[i + 2]) for i in range(count - 2)]
            elif op == 0xA0:
                shapes = [(run[0], run[i], run[i + 1]) for i in range(1, count - 1)]
            elif op == 0x80:
                shapes = [shape for a, c, d, e in zip(*(run[i::4] for i in range(4))) for shape in ((a, c, d), (a, d, e))]
            else:
                raise ValueError(f"unknown shape {op:#x}")
            for shape in shapes:
                points = [v[POSITION] for v in shape]
                if len(set(points)) == 3:
                    self.triangles.append((texture, points, [tuple(self.uvs[v[UV]]) if UV in v else (0.0, 0.0) for v in shape]))

    def _read_weights(self, skin):
        """How much each bone moves each point. Of the three kinds of lists, the first has one bone for each point,
        the second two, and the third is added up over several lists."""
        data = self.data
        ones, twos, sums, _ = struct.unpack_from(">3HB", data, skin)
        at_ones, at_twos, at_sums = struct.unpack_from(">3I", data, skin + 8)
        self.weights = np.zeros((len(self.points), len(self.order)))
        for i in range(ones):
            _, to, bone, count, skip = struct.unpack_from(">IIHHB", data, skin + at_ones + 0x40 * i + 0x30)
            first = (to + skip) // SKIN_POINT
            self.weights[first:first + count, bone] = 1
        for i in range(twos):
            _, share, to, bone, other, count, skip = struct.unpack_from(">IIIHHHB", data, skin + at_twos + 0x74 * i + 0x60)
            first = (to + skip) // SKIN_POINT
            shares = np.frombuffer(data, np.uint8, count * 2, skin + share).reshape(count, 2) / 256
            self.weights[first:first + count, bone] = shares[:, 0]
            self.weights[first:first + count, other] = shares[:, 1]
        for i in range(sums):
            _, points, _, share, bone, count = struct.unpack_from(">4I2H", data, skin + at_sums + 0x44 * i + 0x30)
            for k, point in enumerate(np.frombuffer(data, ">u2", count, skin + points)):
                self.weights[point, bone] += data[skin + share + k] / 256

    def share(self, bones):
        """How much of each point goes with these bones."""
        return self.weights[:, [self.order.index(b) for b in bones]].sum(1)

    def pose(self, turns):
        """The points and normals with some joints turned. turns: bone id -> rotation from the pose of the model,
        for that bone and what hangs on it."""
        turned, moved = {}, {}  # each bone's rotation, and where its joint has gone
        points, normals = np.zeros_like(self.points), np.zeros_like(self.normals)
        for i, bone in enumerate(self.order):
            parent = self.parents[bone]
            if parent is None:
                before, moved[bone] = np.eye(3), self.joints[bone]
            else:
                before = turned[parent]
                moved[bone] = moved[parent] + before @ (self.joints[bone] - self.joints[parent])
            turned[bone] = turns.get(bone, before)
            share = self.weights[:, i:i + 1]
            points += share * ((self.points - self.joints[bone]) @ turned[bone].T + moved[bone])
            normals += share * (self.normals @ turned[bone].T)
        whole = np.maximum(self.weights.sum(1), 1e-6)[:, None]  # points that nothing uses have no weights
        return points / whole, normals / np.maximum(np.linalg.norm(normals, axis=1), 1e-6)[:, None], moved

"""Reads the Hammer Bro, the Fire Bro, the Boomerang Bro or a Magikoopa out of ZZZZ.dat. Their heads are models of their own
that hang on a bone, unlike those of the Piantas."""

import struct

import numpy as np

from character import Character

HEAD_BONES = 62, 70  # of the Bros and of the Magikoopas


class Bro(Character):
    def __init__(self, data):
        geometry = struct.unpack_from(">I", data, 8)[0]
        count, table = struct.unpack_from(">2I", data, geometry + 12)
        models = {}
        for i in range(count):
            name = geometry + struct.unpack_from(">I", data, geometry + table + 8 * i + 4)[0]
            models[data[name:data.index(b"\0", name)]] = i
        body, head = (next(i for name, i in models.items() if name.endswith(part)) for part in (b"_body", b"_head"))
        self.frames = {}
        super().__init__(self._put_first(data, geometry + table, body))
        self.data = self._put_first(data, geometry + table, head)
        body = self.points, self.normals, self.uvs, self.triangles
        self._read_points(geometry)
        self._read_head(geometry)
        bone = next(b for b in HEAD_BONES if b in self.frames)
        turn, joint = self.frames[bone][:3, :3], self.frames[bone][:3, 3]
        first = len(body[0])
        head = np.zeros((len(self.points), len(self.order)))
        head[:, self.order.index(bone)] = 1
        self.weights = np.concatenate([self.weights, head])
        self.triangles = body[3] + [(texture, [p + first for p in points], uvs) for texture, points, uvs in self.triangles]
        self.points = np.concatenate([body[0], self.points @ turn.T + joint])
        self.normals = np.concatenate([body[1], self.normals @ turn.T / np.cbrt(np.linalg.det(turn))])

    @staticmethod
    def _put_first(data, table, model):
        """The file with this model as the first, which is the one that Character reads."""
        out = bytearray(data)
        out[table:table + 4] = data[table + 8 * model:table + 8 * model + 4]
        return bytes(out)

    def _read_head(self, geometry):
        """The points of the head come without normals between them, so those are made from the shapes."""
        model = geometry + struct.unpack_from(">I", self.data, geometry + struct.unpack_from(">I", self.data, geometry + 16)[0])[0]
        at, count, quant, _ = struct.unpack_from(">IHBB", self.data, model + struct.unpack_from(">I", self.data, model)[0])
        self.points = np.frombuffer(self.data, ">i2", count * 3, model + at).reshape(count, 3) / (1 << (quant & 15))
        self.normals = np.zeros((count, 3))
        _, corners = np.unique(np.round(self.points, 3), axis=0, return_inverse=True)  # the same place counts once
        sums = np.zeros((count, 3))
        for _, (a, b, c), _ in self.triangles:
            front = np.cross(self.points[b] - self.points[a], self.points[c] - self.points[a])
            for k in (a, b, c):
                sums[corners.ravel()[k]] += front
        self.normals = sums[corners.ravel()]
        self.normals /= np.maximum(np.linalg.norm(self.normals, axis=1), 1e-9)[:, None]

    def _read_bones(self, base, at, parent, above):
        data = self.data
        while at:
            control, _, following, _, child, _, bone = struct.unpack_from(">5I2H", data, base + at)
            if bone == 0xFFFF:
                bone = parent + 1  # the forearms have no number of their own
            place = np.eye(4)
            if control:
                kind = data[base + control]
                size = np.diag(struct.unpack_from(">3f", data, base + control + 4)) if kind & 1 else np.eye(3)
                x, y, z, w = struct.unpack_from(">4f", data, base + control + 16)
                if kind & 4:
                    place[:3, :3] = ((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
                                     (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
                                     (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)))
                place[:3, :3] = place[:3, :3] @ size
                if kind & 8:
                    place[:3, 3] = struct.unpack_from(">3f", data, base + control + 32)
            place = above @ place
            self.order.append(bone)
            self.joints[bone], self.parents[bone], self.frames[bone] = place[:3, 3], parent, place
            if child:
                self._read_bones(base, child, bone, place)
            at = following

"""Reads a character's model out of ZZZZ.dat and stands it in a pose, to put it into a stadium as a model that keeps its shape.

A character's file holds its textures, its bones, its geometry and the lists that say which bones move each point."""

import heapq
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


def rotation(x, y, z, w):
    return np.array(((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
                     (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
                     (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y))))


class Track:
    """How one bone turns and moves during an animation."""

    def __init__(self, data, at):
        _, keys, count, self.bone, quant, kind, _, _ = struct.unpack_from(">fIHHBBBB", data, at)
        size = 4 if quant >> 4 == 4 else 2 if quant >> 4 > 1 else 1
        self.keys = []
        for i in range(count):
            time, at = struct.unpack_from(">fI", data, keys + 12 * i)
            at += (3 * size if kind & 2 else 0) + (4 * size if kind & 0x20 else 0)  # the size of the bone comes first
            turn = np.array(struct.unpack_from(">4h", data, at), float)
            move = np.array(struct.unpack_from(">3h", data, at + 8)) / (1 << (quant & 15)) if kind & 1 else None
            self.keys.append((time, turn / np.linalg.norm(turn), move))

    def at(self, time):
        i = max(0, min(len(self.keys) - 2, sum(key[0] <= time for key in self.keys) - 1))
        (start, a, p), (end, b, q) = self.keys[i], self.keys[min(i + 1, len(self.keys) - 1)]
        share = min(1.0, max(0.0, (time - start) / (end - start))) if end > start else 0.0
        turn = a * (1 - share) + (b if a @ b >= 0 else -b) * share
        return turn / np.linalg.norm(turn), None if p is None else p * (1 - share) + q * share


def read_animation(data, number):
    """bone id -> Track. The numbers are those of CHARACTER_ANIM."""
    animations = struct.unpack_from(">I", data, 4)[0]
    _, tracks, count = struct.unpack_from(">IIH", data, animations + 12 * number)
    found = [Track(data, tracks + 16 * i) for i in range(count)]
    return {track.bone: track for track in found}


class Character:
    """Points are in the game's way: y down, looking toward -z. Bones go by the ids that all characters share."""

    def __init__(self, data):
        self.data = data
        self.textures, bones, geometry, skin = struct.unpack_from(">4I", data)
        self.joints, self.parents = {}, {}  # bone id -> where it is, and the id of the bone it hangs on
        self.places = {}  # bone id -> its place and rotation as a matrix, first of all bones together, then from its parent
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
                    place[:3, :3] = rotation(x, y, z, w)
                if kind & 8:
                    place[:3, 3] = struct.unpack_from(">3f", data, base + control + 32)
            alone, place = place, above @ place
            self.places[bone] = place, alone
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

    def simplify(self, count):
        """Leaves about so many triangles, for those who are only seen from far away. Points move onto a neighbor one
        by one, first those that change the shape the least. The seams of the pictures stay as they are."""
        places, same = np.unique(np.round(self.points, 5), axis=0, return_inverse=True)
        same = same.ravel()
        shapes = [[texture, [int(same[c]) for c in corners], list(uvs), list(corners)] for texture, corners, uvs in self.triangles]
        shapes = [t for t in shapes if len(set(t[1])) == 3]
        around = [set() for _ in places]
        errors = np.zeros((len(places), 4, 4))

        def plane(corners):
            a, b, c = places[corners]
            n = np.cross(b - a, c - a)
            size = np.linalg.norm(n)
            return (n / size if size else n), a, size
        for i, (_, corners, _, _) in enumerate(shapes):
            n, a, size = plane(corners)
            q = np.append(n, -n @ a)
            for c in corners:
                around[c].add(i)
                errors[c] += np.outer(q, q) * size
        # Leaves and skirts end somewhere: a plane that stands up on each edge without a neighbor keeps it in place.
        for i, (_, corners, _, _) in enumerate(shapes):
            for a, b in zip(corners, corners[1:] + corners[:1]):
                if len(around[a] & around[b]) == 1:
                    side = places[b] - places[a]
                    n = np.cross(plane(corners)[0], side)
                    n /= max(np.linalg.norm(n), 1e-9)
                    q = np.append(n, -n @ places[a])
                    for c in (a, b):
                        errors[c] += np.outer(q, q) * (side @ side) * 3

        def move(start, end):
            """What it costs to move a point onto another one, and the corners that takes, or None."""
            shared = around[start] & around[end]
            if not shared or len(shared) > 2:
                return None
            to = {}
            for i in shared:
                texture, corners, uvs, points = shapes[i]
                a, b = corners.index(start), corners.index(end)
                to[texture, uvs[a]] = uvs[b], points[b]
            for i in around[start] - shared:
                texture, corners, uvs, _ = shapes[i]
                if (texture, uvs[corners.index(start)]) not in to:
                    return None
                before, _, _ = plane(corners)
                after, _, size = plane([end if c == start else c for c in corners])
                if size < 1e-9 or before @ after < 0.3:
                    return None
            q = np.append(places[end], 1)
            return q @ (errors[start] + errors[end]) @ q + 1e-7 * np.linalg.norm(places[start] - places[end]), to
        alive = set(range(len(shapes)))
        queue = []

        def look(point):
            for end in {c for i in around[point] for c in shapes[i][1]} - {point}:
                for pair in ((point, end), (end, point)):
                    found = move(*pair)
                    if found:
                        heapq.heappush(queue, (found[0], *pair))
        for point in range(len(places)):
            look(point)
        while len(alive) > count and queue:
            cost, start, end = heapq.heappop(queue)
            found = move(start, end)
            if not found:
                continue
            if found[0] > cost * 1.001 + 1e-9:
                heapq.heappush(queue, (found[0], start, end))
                continue
            for i in list(around[start]):
                texture, corners, uvs, points = shapes[i]
                if end in corners:
                    alive.discard(i)
                    for c in corners:
                        around[c].discard(i)
                    continue
                k = corners.index(start)
                uvs[k], points[k] = found[1][texture, uvs[k]]
                corners[k] = end
                around[end].add(i)
            around[start] = set()
            errors[end] += errors[start]
            look(end)
        self.triangles = [(shapes[i][0], shapes[i][3], shapes[i][2]) for i in sorted(alive)]

    def share(self, bones):
        """How much of each point goes with these bones."""
        return self.weights[:, [self.order.index(b) for b in bones]].sum(1)

    def move(self, tracks, time):
        """What an animation does to each bone at some time, as matrices from the pose of the model."""
        whole = {}
        for bone in self.order:
            place = self.places[bone][1].copy()
            if bone in tracks:
                turn, move = tracks[bone].at(time)
                place[:3, :3] = rotation(*turn)
                if move is not None:
                    place[:3, 3] = move
            whole[bone] = place if self.parents[bone] is None else whole[self.parents[bone]] @ place
        return {bone: place @ np.linalg.inv(self.places[bone][0]) for bone, place in whole.items()}

    def turn(self, turns):
        """What turning some joints does to each bone: its rotation, and where its joint has gone. turns: bone id ->
        rotation from the pose of the model, for that bone and what hangs on it."""
        turned, moved = {}, {}
        for bone in self.order:
            parent = self.parents[bone]
            if parent is None:
                before, moved[bone] = np.eye(3), self.joints[bone]
            else:
                before = turned[parent]
                moved[bone] = moved[parent] + before @ (self.joints[bone] - self.joints[parent])
            turned[bone] = turns.get(bone, before)
        return turned, moved

    def pose(self, turns):
        """The points and normals with some joints turned as for turn(), and where the joints have gone."""
        turned, moved = self.turn(turns)
        points, normals = np.zeros_like(self.points), np.zeros_like(self.normals)
        for i, bone in enumerate(self.order):
            share = self.weights[:, i:i + 1]
            points += share * ((self.points - self.joints[bone]) @ turned[bone].T + moved[bone])
            normals += share * (self.normals @ turned[bone].T)
        whole = np.maximum(self.weights.sum(1), 1e-6)[:, None]  # points that nothing uses have no weights
        return points / whole, normals / np.maximum(np.linalg.norm(normals, axis=1), 1e-6)[:, None], moved

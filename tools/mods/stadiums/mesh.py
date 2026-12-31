"""Builds a stadium's models out of simple shapes, with the light baked into the vertex colors.

Positions are in game units (meters), y up; x is positive toward first base and z runs
from home plate to center field. The file writer turns y around, since the game's is down."""

import math
from collections import defaultdict

import numpy as np
import shapely
from shapely.ops import polygonize, unary_union

WHITE = (255, 255, 255)


# Where the bases of the game's own stadiums lie, home plate first, and the middle of their pitcher's plate. The runners' spots in
# the game's code (baseCoordsForRunning) go with these.
BASES = [(0.0, 0.0), (18.8, 19.46), (0.0, 38.8), (-18.8, 19.46)]
PITCHERS_PLATE = (0.0, 18.52)


class Part:
    """One model in the file: its triangles, grouped by texture."""

    def __init__(self, name, sky=False, shadow=False, turning=0.0, origin=None, copies=(), like=None, swap=None, scale=1.0, rig=None):
        """turning: this wide are its upright shapes with four corners, which the game turns toward the camera.
        origin: the point that the game turns the model around, and copies: where the model stands, both (x, y, z).
        A copy can also have a scale and an angle around the upright axis after that.
        Without them it stands once where it was built, and turns around its middle.
        like: the name of a part whose shapes this one uses instead of its own, and swap: which of that part's
        textures become which here. scale: how many times as large it is drawn.
        rig: how the game moves the points of the part named by like."""
        self.rig = rig
        self.like, self.swap, self.scale = like, swap or {}, scale
        self.name, self.sky, self.shadow, self.turning = name, sky, shadow, turning
        self.origin, self.copies = origin, copies
        self.groups = defaultdict(list)  # (texture, wrap s, wrap t) -> [(position, uv, color)]


class Builder:
    def __init__(self, sun, sun_color=(1.0, 0.95, 0.84), ambient=(0.70, 0.72, 0.78)):
        self.parts = []
        self.sun = np.array(sun, float) / np.linalg.norm(sun)
        self.sun_color, self.ambient = np.array(sun_color), np.array(ambient)

    def part(self, name, **flags):
        self.current = Part(name, **flags)
        self.parts.append(self.current)
        return self.current

    def light(self, normal, both_sides=False):
        d = float(np.dot(normal, self.sun))
        return self.ambient + self.sun_color * (abs(d) * 0.7 if both_sides else max(0.0, d)) * 0.5

    def triangle(self, tex, points, uvs, colors, wrap=(1, 1), normal=None):
        """colors: one (r, g, b[, a]) for each corner, used as they are. The game draws only the front of a
        triangle: normal says which side that is, and without one both sides are drawn."""
        corners = list(zip(points, uvs, colors))
        turned = [corners[0], corners[2], corners[1]]
        if normal is None:
            self._add(tex, corners, wrap)
            self._add(tex, turned, wrap)
            return
        a, c, d = (np.array(p, float) for p in points)
        self._add(tex, corners if np.dot(np.cross(c - a, d - a), normal) >= 0 else turned, wrap)

    def _add(self, tex, corners, wrap):
        for p, uv, c in corners:
            c = tuple(int(max(0, min(255, v))) for v in c)
            self.current.groups[(tex, *wrap)].append((tuple(p), tuple(uv), c if len(c) == 4 else c + (255,)))

    def quad(self, tex, a, b, c, d, uv=(0, 0, 1, 1), color=WHITE, dark=(1, 1), lit=True, alpha=255, wrap=(1, 1), normal=None, both_sides=False):
        """a, b along the bottom, c, d along the top (c above b). dark: brightness at the bottom and the top."""
        p = [np.array(v, float) for v in (a, b, c, d)]
        if normal is None:
            normal = np.cross(p[3] - p[0], p[1] - p[0])
            normal = normal / (np.linalg.norm(normal) or 1)
        light = self.light(np.array(normal, float)) if lit else np.ones(3)
        low = tuple(np.array(color) * light * dark[0]) + (alpha,)
        high = tuple(np.array(color) * light * dark[1]) + (alpha,)
        u0, v0, u1, v1 = uv  # v runs down from the top
        q = [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
        colors = [low, low, high, high]
        for i in ((0, 1, 2), (0, 2, 3)):
            self.triangle(tex, [p[k] for k in i], [q[k] for k in i], [colors[k] for k in i], wrap, None if both_sides else normal)

    def box(self, tex, center, size, yaw=0.0, tile=1.0, color=WHITE, dark=(0.75, 1), top=None, lit=True, back=True):
        """center is the middle of the bottom face; tile: meters that one texture covers. back: whether to draw the side toward -z."""
        w, h, l = size
        cy, sy = math.cos(yaw), math.sin(yaw)

        def at(x, y, z):
            return (center[0] + x * cy + z * sy, center[1] + y, center[2] - x * sy + z * cy)
        x, z = w / 2, l / 2
        for a, b, length in (((-x, -z), (x, -z), w), ((x, -z), (x, z), l), ((x, z), (-x, z), w), ((-x, z), (-x, -z), l))[0 if back else 1:]:
            # Seen from outside, the corners run right to left, so the normal is given.
            out = np.array(at((a[0] + b[0]) / 2, 0, (a[1] + b[1]) / 2)) - np.array(at(0, 0, 0))
            self.quad(tex, at(a[0], 0, a[1]), at(b[0], 0, b[1]), at(b[0], h, b[1]), at(a[0], h, a[1]),
                      (0, 0, max(length / tile, 0.25), max(h / tile, 0.25)), color, dark, lit, normal=out / np.linalg.norm(out))
        self.quad(top or tex, at(-x, h, -z), at(x, h, -z), at(x, h, z), at(-x, h, z), (0, 0, w / tile, l / tile), color, (dark[1],) * 2, lit, normal=(0, 1, 0))

    def bags(self, tex):
        """The pitcher's plate and the three bases, as large and in the same places as in the game's own stadiums."""
        x, z = PITCHERS_PLATE
        self.box(tex, (x, 0.2, z), (1.64, 0.07, 0.42), tile=1.64)
        for x, z in BASES[1:]:
            # A square that stands on its corner, with slanted edges around the top.
            rings = [[np.array((x + r * dx, y, z + r * dz)) for dx, dz in ((0, -1), (1, 0), (0, 1), (-1, 0))] for r, y in ((0.73, 0.0), (0.73, 0.12), (0.52, 0.22))]
            low, edge, top = rings
            for i in range(4):
                j = (i + 1) % 4
                out = (low[i] + low[j]) / 2 - (x, 0, z)
                out = out / np.linalg.norm(out)
                self.quad(tex, low[i], low[j], edge[j], edge[i], (0, 0.6, 1, 0.8), dark=(0.7, 0.95), normal=out)
                slant = out * 0.55 + (0, 0.83, 0)
                self.quad(tex, edge[i], edge[j], top[j], top[i], (0, 0.3, 1, 0.5), normal=slant)
            self.quad(tex, *top, normal=(0, 1, 0))

    def beam(self, tex, a, b, width, height=None, tile=2.0, color=WHITE, lit=True):
        """A square bar from a to b."""
        a, b = np.array(a, float), np.array(b, float)
        along = (b - a) / np.linalg.norm(b - a)
        side = np.cross(along, (0, 1, 0))
        side = np.array((1.0, 0, 0)) if np.linalg.norm(side) < 1e-6 else side / np.linalg.norm(side)
        up = np.cross(side, along)
        s, u = side * width / 2, up * (height or width) / 2
        ring = [s + u, -s + u, -s - u, s - u]
        length = np.linalg.norm(b - a)
        for i in range(4):
            p, q = ring[i], ring[(i + 1) % 4]
            n = p + q
            self.quad(tex, a + p, a + q, b + q, b + p, (0, 0, 0.5, length / tile), color, lit=lit, normal=n / np.linalg.norm(n))

    def lathe(self, tex, base, profile, sides=16, uv=(1, 1), color=WHITE, axis=(0, 1, 0), cap=None, cap_color=None, lit=True, alpha=255, arc=(0, 360)):
        """Turns a list of (radius, height) around an axis; v goes from the first point to the last one."""
        base, axis = np.array(base, float), np.array(axis, float) / np.linalg.norm(axis)
        e1 = np.cross(axis, (0, 0, 1.0) if abs(axis[2]) < 0.9 else (1.0, 0, 0))
        e1 /= np.linalg.norm(e1)
        e2 = np.cross(axis, e1)
        total = sum(math.dist(p, q) for p, q in zip(profile, profile[1:])) or 1
        full = arc[1] - arc[0] >= 360
        angles = [math.radians(arc[0] + (arc[1] - arc[0]) * i / sides) for i in range(sides + 1)]
        rows, run = [], 0
        for i, (r, h) in enumerate(profile):
            run += math.dist(profile[i - 1], profile[i]) if i else 0
            before, after = profile[max(0, i - 1)], profile[min(len(profile) - 1, i + 1)]
            slope = math.atan2(before[0] - after[0], after[1] - before[1]) if before != after else 0
            row = []
            for k, t in enumerate(angles):
                out = e1 * math.cos(t) + e2 * math.sin(t)
                normal = out * math.cos(slope) + axis * math.sin(slope)
                shade = self.light(normal) if lit else np.ones(3)
                row.append((base + out * r + axis * h, (uv[0] * k / sides, uv[1] * (1 - run / total)), tuple(np.array(color) * shade) + (alpha,)))
            rows.append(row)
        for low, high in zip(rows, rows[1:]):
            for k in range(sides):
                for tri in ((low[k], low[k + 1], high[k + 1]), (low[k], high[k + 1], high[k])):
                    if tri[0][0].tolist() != tri[1][0].tolist() and tri[1][0].tolist() != tri[2][0].tolist():
                        middle = angles[k] + (angles[1] - angles[0]) / 2
                        facing = e1 * math.cos(middle) + e2 * math.sin(middle)
                        rise = high[k][0] - low[k][0]
                        facing = np.cross(np.cross(rise, facing), rise)  # turned to stand square on the slope
                        self.triangle(tex, *zip(*tri), normal=facing if np.linalg.norm(facing) > 1e-9 else axis)
        if cap and full:
            self.disc(cap, base + axis * profile[-1][1], profile[-1][0], axis, sides, cap_color or color, lit)

    def disc(self, tex, center, radius, axis=(0, 1, 0), sides=16, color=WHITE, lit=True, spin=0.0):
        center, axis = np.array(center, float), np.array(axis, float) / np.linalg.norm(axis)
        up = np.array((0, 1.0, 0)) if abs(axis[1]) < 0.9 else np.array((0, 0, 1.0))
        right = np.cross(axis, up)
        right /= np.linalg.norm(right)
        up = np.cross(right, axis)
        c = tuple(np.array(color) * (self.light(axis) if lit else 1))

        def corner(k):
            t = 2 * math.pi * k / sides + spin
            return center + (right * math.cos(t) + up * math.sin(t)) * radius, (0.5 + 0.5 * math.cos(t), 0.5 - 0.5 * math.sin(t))
        for k in range(1, sides - 1):
            a, b, d = corner(0), corner(k), corner(k + 1)
            self.triangle(tex, (a[0], b[0], d[0]), (a[1], b[1], d[1]), (c, c, c), (0, 0), axis)

    def dome(self, tex, center, profile, sides=16, color=WHITE, mirrored=False):
        """Like a lathe with an upright axis, but with one picture laid over it from above."""
        reach, way = profile[0][0], -1 if mirrored else 1
        for (r0, h0), (r1, h1) in zip(profile, profile[1:]):
            slope = math.hypot(r0 - r1, h1 - h0) or 1
            for k in range(sides):
                corners = []
                for r, h, t in ((r0, h0, k), (r0, h0, k + 1), (r1, h1, k + 1), (r1, h1, k)):
                    s, c = math.sin(2 * math.pi * t / sides), math.cos(2 * math.pi * t / sides)
                    lit = np.array(color) * self.light(np.array((s * (h1 - h0), r0 - r1, c * (h1 - h0))) / slope)
                    corners.append(((center[0] + s * r, center[1] + h, center[2] + c * r), (0.5 + way * s * r / reach / 2, 0.5 - c * r / reach / 2), tuple(lit)))
                for i in ((0, 1, 2), (0, 2, 3)) if r1 else ((0, 1, 2),):
                    self.triangle(tex, *zip(*(corners[n] for n in i)), wrap=(0, 0), normal=(0, 1, 0))

    def card(self, tex, center, width, height, facing, uv=(0, 0, 1, 1), color=WHITE, wrap=(0, 0), lit=False):
        """A flat upright picture; center is the middle of its bottom edge, facing the way it looks (x, z)."""
        f = np.array((facing[0], 0, facing[1]), float)
        f /= np.linalg.norm(f)
        right = np.array((-f[2], 0, f[0])) * width / 2  # to the right for someone who looks at its front
        c = np.array(center, float)
        up = np.array((0, height, 0))
        self.quad(tex, c - right, c + right, c + right + up, c - right + up, uv, color, lit=lit, wrap=wrap, normal=f)

    def strip(self, tex, path, low, high, tile, uv_v=(0, 1), color=WHITE, dark=(1, 1), start=0.0, lit=True, wrap=(1, 1), lean=0.0, both_sides=False):
        """An upright band along a path of (x, z). It faces the left side of the path's direction seen
        from above with z up. tile: meters for one texture width; lean moves the top edge back."""
        u = start
        for (ax, az), (bx, bz) in zip(path, path[1:]):
            length = math.hypot(bx - ax, bz - az)
            nx, nz = -(bz - az) / length, (bx - ax) / length
            lo, hi = (low, low) if np.isscalar(low) else low, (high, high) if np.isscalar(high) else high
            u2 = u + length / tile
            self.quad(tex, (ax, lo[0], az), (bx, lo[1], bz), (bx - nx * lean, hi[1], bz - nz * lean), (ax - nx * lean, hi[0], az - nz * lean),
                      (u, uv_v[0], u2, uv_v[1]), color, dark, lit, wrap=wrap, normal=(nx, 0, nz), both_sides=both_sides)
            u = u2
        return u

    def band(self, tex, inner, outer, y_inner, y_outer, tile, color=WHITE, lit=True, dark=(1, 1), uv_v=None, wrap=(1, 1), under=False, both_sides=False):
        """A floor or roof between two paths with the same number of points; under shows its lower side."""
        u = 0.0
        for a, b, d, c in zip(inner, inner[1:], outer, outer[1:]):
            length = math.dist(a, b)
            depth = math.hypot(math.dist(a, d), y_outer - y_inner)
            pa, pb = np.array((a[0], y_inner, a[1])), np.array((b[0], y_inner, b[1]))
            pc, pd = np.array((c[0], y_outer, c[1])), np.array((d[0], y_outer, d[1]))
            n = np.cross(pb - pa, pd - pa)
            n = n / np.linalg.norm(n) * (1 if (n[1] > 0) != under else -1)
            v = uv_v or (0, depth / tile)
            self.quad(tex, pa, pb, pc, pd, (u, v[0], u + length / tile, v[1]), color, dark, lit, wrap=wrap, normal=n, both_sides=both_sides)
            u += length / tile

    def ground(self, regions, shadows, stripes=(), shadow_level=0.6):
        """Flat ground without any overlap: regions is a list of (polygon, texture, meters per texture, color, y),
        the first that covers a spot wins. In place of meters, (x, z, radius) lays one texture over a circle. shadows is an area; stripes is a list of (area, brightness)."""
        areas = [r[0] for r in regions]
        edges = unary_union([a.boundary for a in areas] + [shadows.boundary] + [s.boundary for s, _ in stripes])
        for face in polygonize(edges):
            spot = face.representative_point()
            region = next((r for r in regions if r[0].covers(spot)), None)
            if region is None:
                continue
            _, tex, tile, color, y = region
            level = shadow_level if shadows.covers(spot) else 1.0
            for area, brightness in stripes:
                if tex.startswith("grass") and area.covers(spot):
                    level *= brightness
            c = tuple(np.array(color) * self.light((0, 1, 0)) * level)
            for t in shapely.constrained_delaunay_triangles(face).geoms:
                pts = list(t.exterior.coords)[:3]
                if isinstance(tile, tuple):
                    uvs = [(0.5 + (x - tile[0]) / tile[2] / 2, 0.5 - (z - tile[1]) / tile[2] / 2) for x, z in pts]
                else:
                    uvs = [(x / tile, z / tile) for x, z in pts]
                if t.area > 1e-5:
                    self.triangle(tex, [(x, y, z) for x, z in pts], uvs, (c, c, c), normal=(0, 1, 0))

    def shadow_of(self, points):
        """The ground area shaded by the convex shape around some points."""
        s = self.sun
        flat = [(p[0] - s[0] / s[1] * p[1], p[2] - s[2] / s[1] * p[1]) for p in points]
        return shapely.MultiPoint(flat).convex_hull


def offset(path, distance):
    """Moves an open path to its right (away from a field that lies on its left), with mitered corners."""
    out = []
    for i, p in enumerate(path):
        normals = []
        for a, b in ([(path[i - 1], p)] if i else []) + ([(p, path[i + 1])] if i + 1 < len(path) else []):
            length = math.dist(a, b)
            normals.append(((b[1] - a[1]) / length, -(b[0] - a[0]) / length))
        n = np.mean(normals, 0)
        n = n / np.dot(n, n) if len(normals) == 2 else n
        out.append((p[0] + n[0] * distance, p[1] + n[1] * distance))
    return out


def resample(path, step):
    """Points along a path about every step meters, its corners included."""
    out = [path[0]]
    for a, b in zip(path, path[1:]):
        count = max(1, round(math.dist(a, b) / step))
        out += [(a[0] + (b[0] - a[0]) * k / count, a[1] + (b[1] - a[1]) * k / count) for k in range(1, count + 1)]
    return out

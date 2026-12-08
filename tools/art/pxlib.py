"""Tiny pixel-art helpers for the generated shop art (tools/art/shop_v2.py).

Shapes are sets of (x, y) pixels. `Spr.fill` shades a shape from the top-left
(light rim, base, shadow rim) and `Spr.outline` adds the 1 px dark outline.
Colours are plain RGB tuples; alpha is always 0 or 255.
"""
import math

from PIL import Image

OUT = (0x1C, 0x14, 0x24)  # outline colour used by the existing hats


def hx(s):
    s = s.lstrip("#")
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))


def ramp(*hexes):
    return [hx(h) for h in hexes]


# hue-shifted ramps: [deep, shadow, base, light, highlight]
RED = ramp("6e1030", "b81e3a", "ec3c3c", "ff7f5a", "ffd2a0")
DRED = ramp("4a0a26", "7e1230", "b81e3a", "ec3c3c", "ff7f5a")
BLUE = ramp("232d96", "145ad2", "2896fa", "5abefa", "bef0ff")
NAVY = ramp("16144a", "26288a", "3a44c4", "5c78ec", "a0c4ff")
GOLD = ramp("7a3c12", "e18c14", "fdd70a", "fffaa0", "ffffff")
WHITE = ramp("5a6aa0", "a0b4e4", "d6e0f4", "fdfdfc", "ffffff")
BLACK = ramp("100c1a", "241e36", "383050", "554a78", "8a80b0")
SILVER = ramp("363a5c", "68729a", "a4aec8", "dae2f0", "ffffff")
IVORY = ramp("6a4428", "b4845a", "e6c896", "fff0c8", "ffffff")
STRAW = ramp("6e3e18", "b87830", "e4b44e", "f6dc88", "fff8d0")
WOOD = ramp("421e16", "723a20", "a45c2c", "cc8646", "f0b878")
LWOOD = ramp("5a3018", "9a5a2a", "c88a48", "e8b46a", "fadc9a")
GREEN = ramp("124a38", "1c8038", "46b83a", "96e44e", "e0ffa0")
PINK = ramp("7a1a5a", "aa1e6e", "f03c8c", "ffa0cd", "ffe0f0")
ORANGE = ramp("762810", "cc4e1a", "fc8a1e", "ffc04a", "fff0a0")
PURPLE = ramp("341862", "5e2a9e", "8c48dc", "c08cff", "eed8ff")
TEAL = ramp("0e4a64", "1886a4", "28c0d4", "7ee8ee", "e0ffff")
GLASS = ramp("2a5e9e", "5aa0dc", "9cd4f6", "d2f2ff", "ffffff")
TERRA = ramp("5a1e16", "963a22", "cc5e34", "ec8c56", "ffc08a")
SKIN = ramp("6a3a2a", "b06a4a", "e6a07a", "f8c8a0", "fff0e0")
CREAM = ramp("7a5a50", "c0a088", "eadcc0", "fff6e4", "ffffff")
GRAY = ramp("2a2a40", "4a4c68", "6e728e", "989eb8", "d0d6e8")
DARK = ramp("0c0a14", "1a1626", "2a2438", "443a5a", "8a86b4")


def ellipse(cx, cy, rx, ry):
    pts = set()
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0:
                pts.add((x, y))
    return pts


def rect(x0, y0, x1, y1):
    """Inclusive rectangle."""
    return {(x, y) for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)}


def poly(points):
    """Filled polygon (pixel centres inside, even-odd)."""
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    pts = set()
    n = len(points)
    for y in range(int(min(ys)) - 1, int(max(ys)) + 2):
        for x in range(int(min(xs)) - 1, int(max(xs)) + 2):
            inside = False
            j = n - 1
            for i in range(n):
                xi, yi = points[i]
                xj, yj = points[j]
                if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
                    inside = not inside
                j = i
            if inside:
                pts.add((x, y))
    return pts


def rows(spans):
    """spans: {y: (x0, x1)} inclusive -> pixel set."""
    return {(x, y) for y, (a, b) in spans.items() for x in range(a, b + 1)}


def mirror_x(pts, w):
    return pts | {(w - 1 - x, y) for x, y in pts}


def shift(pts, dx, dy):
    return {(x + dx, y + dy) for x, y in pts}


def erode(pts, n=1):
    for _ in range(n):
        pts = pts - edge(pts)
    return pts


def edge(pts):
    return {(x, y) for x, y in pts
            if any((x + dx, y + dy) not in pts for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))}


class Spr:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.c = {}

    def inb(self, p):
        return 0 <= p[0] < self.w and 0 <= p[1] < self.h

    def put(self, x, y, col):
        if self.inb((x, y)):
            if col is None:
                self.c.pop((x, y), None)
            else:
                self.c[(x, y)] = col

    def flat(self, pts, col):
        for x, y in pts:
            self.put(x, y, col)

    def erase(self, pts):
        for p in pts:
            self.c.pop(p, None)

    def fill(self, pts, r, lt=2, sh=3, rim=None, dirn=(1, 1)):
        """Shade from the top-left: light rim (lt), base, shadow rim (sh).
        rim: colour for the shape's own edge (internal outline), or None."""
        dx, dy = dirn
        for (x, y) in pts:
            dl = next((k for k in range(1, lt + 1) if (x - k * dx, y - k * dy) not in pts), None)
            ds = next((k for k in range(1, sh + 1) if (x + k * dx, y + k * dy) not in pts), None)
            if ds is not None and (dl is None or ds < dl or (ds == dl)):
                col = r[1]
            elif dl is not None:
                col = r[3]
            else:
                col = r[2]
            self.put(x, y, col)
        if rim is not None:
            for p in edge(pts):
                self.put(p[0], p[1], rim)

    def fill_round(self, pts, r, cx, cy, rx, ry, cuts=(0.86, 0.58, 0.18), spec=False, rim=None):
        """Lambert shading of an ellipsoid (light from the top-left, toward the viewer).
        cuts: thresholds for highlight / light / base; below the last -> shadow."""
        L = (-0.52, -0.62, 0.59)
        for (x, y) in pts:
            nx = (x + 0.5 - cx - 0.5) / rx
            ny = (y + 0.5 - cy - 0.5) / ry
            nz = math.sqrt(max(0.0, 1 - nx * nx - ny * ny))
            i = nx * L[0] + ny * L[1] + nz * L[2]
            if spec and i > cuts[0]:
                col = r[4]
            elif i > cuts[1]:
                col = r[3]
            elif i > cuts[2]:
                col = r[2]
            else:
                col = r[1]
            self.put(x, y, col)
        if rim is not None:
            for p in edge(pts):
                self.put(p[0], p[1], rim)

    def fill_cyl(self, pts, r, cx, hw, cuts=(-0.45, 0.5), rim=None):
        """Vertical cylinder shading: light on the left, shadow on the right."""
        for (x, y) in pts:
            n = (x - cx) / hw
            col = r[3] if n < cuts[0] else r[1] if n > cuts[1] else r[2]
            self.put(x, y, col)
        if rim is not None:
            for p in edge(pts):
                self.put(p[0], p[1], rim)

    def grid(self, x0, y0, lines, keys):
        for j, line in enumerate(lines):
            for i, ch in enumerate(line):
                if ch == ".":
                    continue
                self.put(x0 + i, y0 + j, None if ch == "_" else keys[ch])

    def outline(self, col=OUT, holes=False):
        opaque = set(self.c)
        # outside = transparent pixels reachable from the border
        outside = set()
        if not holes:
            stack = [(x, y) for x in range(-1, self.w + 1) for y in (-1, self.h)]
            stack += [(x, y) for y in range(-1, self.h + 1) for x in (-1, self.w)]
            while stack:
                p = stack.pop()
                if p in outside or p in opaque:
                    continue
                if not (-1 <= p[0] <= self.w and -1 <= p[1] <= self.h):
                    continue
                outside.add(p)
                x, y = p
                stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
        for (x, y) in list(opaque):
            for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                n = (nx, ny)
                if n in opaque:
                    continue
                if holes or n in outside or not self.inb(n):
                    self.c[(x, y)] = col
                    break

    def mirror(self):
        """Copy the left half onto the right half (x -> w-1-x)."""
        for (x, y), col in list(self.c.items()):
            if x < self.w // 2:
                self.c[(self.w - 1 - x, y)] = col
        for (x, y) in list(self.c):
            if x >= self.w // 2 and (self.w - 1 - x, y) not in self.c:
                del self.c[(x, y)]

    def dup(self, dx, xmax=None):
        """Copy the pixels left of xmax (default w/2) shifted right by dx."""
        xmax = self.w // 2 if xmax is None else xmax
        for (x, y), col in list(self.c.items()):
            if x < xmax:
                self.put(x + dx, y, col)

    def image(self):
        im = Image.new("RGBA", (self.w, self.h), (0, 0, 0, 0))
        for (x, y), col in self.c.items():
            im.putpixel((x, y), col + (255,))
        return im


def lone_pixels(im):
    """Opaque pixels whose colour matches none of their 8 neighbours and
    that differ from all 4-neighbours (cheap 'noise' detector)."""
    w, h = im.size
    px = im.load()
    out = []
    for y in range(h):
        for x in range(w):
            p = px[x, y]
            if p[3] == 0:
                continue
            same = 0
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    if (dx or dy) and 0 <= x + dx < w and 0 <= y + dy < h and px[x + dx, y + dy] == p:
                        same += 1
            if same == 0:
                out.append((x, y))
    return out

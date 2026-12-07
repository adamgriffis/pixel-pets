#!/usr/bin/env python3
"""Generate the shop v2 art: new hats, toy icons, eyewear, neckwear, furniture.

    python3 tools/art/shop_v2.py            # write the pack sheets
    python3 tools/art/shop_v2.py --review DIR   # also write 8x review sheets
    python3 tools/art/shop_v2.py --preview FILE # also write the parent preview

The hat and item sheets are APPENDED to: the first 6 hats / 27 items are read
from the existing sheet (or from the original-width crop if the script has
already been run) and copied unchanged. All art is drawn procedurally with
tools/art/pxlib.py; colours are hue-shifted ramps with a 1 px dark outline.
"""
import argparse
import json
import math
import pathlib
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from pxlib import (OUT, Spr, ellipse, rect, poly, rows, mirror_x, shift, edge, erode, hx,  # noqa: E402
                   RED, DRED, BLUE, NAVY, GOLD, WHITE, BLACK, SILVER, IVORY, STRAW, WOOD, LWOOD,
                   GREEN, PINK, ORANGE, PURPLE, TEAL, GLASS, TERRA, SKIN, CREAM, GRAY, DARK, lone_pixels)

ROOT = pathlib.Path(__file__).resolve().parents[2]
PACKS = ROOT / "packs"

OLD_HATS = 6
OLD_ITEMS = 27


def curve(p0, p1, p2, r0, r1, steps=40):
    """Thick quadratic bezier: union of discs with radius r0 -> r1."""
    pts = set()
    for i in range(steps + 1):
        t = i / steps
        x = (1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0]
        y = (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1]
        r = r0 + (r1 - r0) * t
        pts |= ellipse(x, y, r, r)
    return pts


def star5(cx, cy, r_out, r_in, rot=-90):
    pts = []
    for i in range(10):
        r = r_out if i % 2 == 0 else r_in
        a = math.radians(rot + i * 36)
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return poly(pts)


# --------------------------------------------------------------------- hats
def hat_baseball_cap():
    s = Spr(24, 24)
    crown = {p for p in ellipse(11.5, 19.6, 8.7, 11.8) if p[1] <= 19}
    s.fill_round(crown, RED, 11.5, 17.0, 8.7, 10.6, spec=True)
    panel = {(x, y) for (x, y) in crown if 9 <= x <= 14 and y >= 12}
    s.fill_round(panel, WHITE, 11.5, 17.0, 8.7, 10.6)
    seam = {(10, 10), (10, 11), (9, 12), (8, 13), (8, 14), (8, 15), (8, 16), (8, 17), (8, 18)}
    s.flat(mirror_x(seam, 24), RED[1])
    s.flat(rect(11, 8, 12, 8), RED[2])
    s.put(11, 8, RED[3])
    visor = {p for p in ellipse(11.5, 18.4, 10.8, 5.1) if p[1] >= 19}
    s.fill(visor, DRED, lt=1, sh=1)
    s.flat({(x, 19) for x in range(24)} & visor, OUT)
    s.flat({(x, 20) for x in range(3, 21)}, RED[2])
    s.flat({(x, 20) for x in range(6, 12)}, RED[3])
    s.flat({(x, 21) for x in range(5, 19)}, DRED[2])
    s.outline()
    return s


def hat_wizard():
    s = Spr(24, 24)
    cone = set()
    spans = {}
    for y in range(3, 21):
        hw = 1.6 + (y - 3) * 0.39
        c = 11.5 - (max(0, 10 - y) ** 2) * 0.1
        spans[y] = (c, hw)
        for x in range(24):
            if abs(x - c) <= hw:
                cone.add((x, y))
    tip = ellipse(4.0, 3.5, 2.3, 2.3)
    for (x, y) in cone:
        c, hw = spans.get(y, (5, 1.5))
        n = (x - c) / hw
        s.put(x, y, NAVY[3] if n < -0.3 else NAVY[1] if n > 0.4 else NAVY[2])
    band = {p for p in cone if 17 <= p[1] <= 18}
    for (x, y) in band:
        c, hw = spans[y]
        n = (x - c) / hw
        s.put(x, y, GOLD[3] if n < -0.3 else GOLD[1] if n > 0.4 else GOLD[2])
    s.fill_round(tip, GOLD, 4.0, 3.5, 2.3, 2.3, rim=OUT)
    s.put(3, 3, GOLD[4])
    brim = ellipse(11.5, 21.0, 11.6, 2.6)
    s.fill_round(brim, NAVY, 11.5, 21.0, 11.6, 2.6)
    s.flat({p for p in edge(brim) if p[1] <= 19 and 5 <= p[0] <= 18}, OUT)
    # stars: one big, two small
    s.grid(9, 10, ["..y..",
                   ".yhy.",
                   "yyyyy",
                   ".yyd.",
                   ".y.d."], {"y": GOLD[2], "h": GOLD[4], "d": GOLD[1]})
    for cx, cy in ((15, 15), (8, 16), (10, 7)):
        s.flat({(cx, cy), (cx - 1, cy), (cx + 1, cy), (cx, cy - 1), (cx, cy + 1)}, GOLD[2])
        s.put(cx, cy, GOLD[4])
    s.outline()
    return s


def hat_pirate():
    s = Spr(24, 24)
    top = {0: 10, 1: 10, 2: 11, 3: 12, 4: 13, 5: 13, 6: 13, 7: 12, 8: 11, 9: 10, 10: 9, 11: 9}
    bot = {0: 16, 1: 18, 2: 20, 3: 21, 4: 22}
    left = set()
    for x, t in top.items():
        left |= {(x, y) for y in range(t, bot.get(x, 23) + 1)}
    body = mirror_x(left, 24)
    for (x, y) in body:
        s.put(x, y, BLACK[3] if y <= 14 and x < 12 else BLACK[2] if y <= 19 else BLACK[1])
    # gold trim just inside the top edge
    for x in range(24):
        ys = sorted(y for (px, y) in body if px == x)
        s.put(x, ys[0] + 1, GOLD[3] if x < 8 else GOLD[2] if x < 16 else GOLD[1])
    # dark band at the base
    s.flat({p for p in body if p[1] == 21}, BLACK[0])
    # gold coin emblem
    coin = ellipse(11.5, 16.0, 2.9, 2.9)
    s.fill_round(coin, GOLD, 11.5, 16.0, 2.9, 2.9, spec=False)
    s.flat(edge(coin), GOLD[0])
    s.flat({(11, 15), (12, 15), (11, 16), (12, 16)}, GOLD[1])
    s.put(10, 14, GOLD[4])
    s.outline()
    return s


def hat_chef():
    s = Spr(24, 24)
    puffs = [(11.5, 9.0, 6.4, 6.0), (5.8, 12.4, 4.6, 4.2), (17.2, 12.4, 4.6, 4.2)]
    for cx, cy, rx, ry in puffs[1:] + puffs[:1]:
        e = ellipse(cx, cy, rx, ry)
        s.fill_round(e, WHITE, cx, cy, rx, ry, spec=True)
    # folds where the puffs meet
    for x, y in ((6, 8), (7, 8), (16, 8), (17, 8), (8, 15), (15, 15)):
        s.put(x, y, WHITE[1])
    band = rect(5, 16, 18, 23)
    s.fill_cyl(band, WHITE, 11.5, 6.5, rim=OUT)
    for x in (8, 11, 15):
        for y in range(18, 22):
            s.put(x, y, WHITE[1])
    s.outline()
    return s


def hat_viking():
    s = Spr(24, 24)
    horn = curve((5.0, 15.5), (-1.0, 12.0), (1.8, 4.0), 3.3, 1.3)
    horn = {p for p in horn if 0 <= p[0] < 12}
    for (x, y) in horn:
        s.put(x, y, IVORY[3] if (x + 1, y) in horn and (x - 1, y) not in horn else IVORY[2])
    for (x, y) in horn:
        if (x + 1, y) not in horn or (x + 1, y + 1) not in horn:
            s.put(x, y, IVORY[1])
    s.flat({(x, y) for (x, y) in horn if y in (8, 12)}, IVORY[0])
    s.mirror()
    dome = {p for p in ellipse(11.5, 20.0, 8.4, 10.2) if p[1] <= 19}
    s.fill_round(dome, SILVER, 11.5, 18.0, 8.4, 9.0, spec=True, rim=OUT)
    ridge = rect(11, 10, 12, 18)
    s.flat(ridge, GOLD[2])
    s.flat({(11, y) for y in range(10, 19)}, GOLD[3])
    s.put(11, 11, GOLD[4])
    s.flat({(11, 10), (12, 10)}, OUT)
    band = rect(3, 18, 20, 23)
    s.fill_cyl(band, GOLD, 11.5, 8.5, rim=OUT)
    for x in (6, 11, 16):
        s.put(x, 20, GOLD[4]); s.put(x + 1, 20, GOLD[3]); s.put(x, 21, GOLD[3]); s.put(x + 1, 21, GOLD[1])
    s.outline()
    return s


def hat_straw():
    s = Spr(24, 24)
    brim = ellipse(11.5, 19.4, 11.6, 4.4)
    s.fill_round(brim, STRAW, 11.5, 18.0, 11.6, 5.0)
    crown = {p for p in ellipse(11.5, 18.0, 6.6, 9.0) if p[1] <= 18}
    s.fill_round(crown, STRAW, 11.5, 16.0, 6.6, 7.0, spec=True)
    s.flat({p for p in edge(crown) if p[1] < 18}, OUT)
    s.flat({(x, 19) for x in range(5, 19)}, OUT)
    ribbon = {p for p in crown if 15 <= p[1] <= 18}
    for (x, y) in ribbon:
        if (x, y) in edge(crown) and y < 18:
            continue
        s.put(x, y, PINK[3] if y == 15 else PINK[1] if y == 18 else PINK[2])
    # weave texture: short 2 px dashes
    for x, y in ((8, 12), (13, 11), (10, 13), (3, 20), (7, 21), (15, 21), (19, 20), (11, 22)):
        s.put(x, y, STRAW[1]); s.put(x + 1, y, STRAW[1])
    # small bow on the right of the band
    s.grid(15, 14, ["oo.oo",
                    "oaoao",
                    "opopo",
                    "oo.oo"], {"o": OUT, "a": PINK[3], "p": PINK[2]})
    s.put(17, 15, PINK[2]); s.put(17, 16, PINK[1])
    s.outline()
    return s


HATS = [("baseball_cap", hat_baseball_cap), ("wizard_hat", hat_wizard), ("pirate_hat", hat_pirate),
        ("chef_hat", hat_chef), ("viking_helmet", hat_viking), ("straw_hat", hat_straw)]


# --------------------------------------------------------------------- toys (16x16)
def toy_yarn_ball():
    s = Spr(16, 16)
    ball = ellipse(7.5, 7.8, 6.4, 6.4)
    s.fill_round(ball, PINK, 7.5, 7.8, 6.4, 6.4, cuts=(2, 0.95, 0.25))
    # wound strands: two families of arcs
    for (x, y) in ball:
        d1 = math.hypot(x - 14.0, y - 14.0)
        d2 = math.hypot(x - 0.0, y - 15.0)
        if abs(d1 - 6.5) < 0.5 or abs(d1 - 10.0) < 0.5:
            s.put(x, y, PINK[3] if s.c[(x, y)] != PINK[1] else PINK[2])
        elif abs(d2 - 9.5) < 0.5 and x > 6:
            s.put(x, y, PINK[3] if s.c[(x, y)] != PINK[1] else PINK[2])
    s.flat({(4, 4), (5, 4), (4, 5)}, PINK[4])
    # loose strand trailing along the floor
    s.flat({(12, 13), (13, 14), (14, 14), (15, 14)}, PINK[2])
    s.outline()
    return s


def toy_rope():
    s = Spr(16, 16)
    rope = rect(3, 8, 12, 10)
    knots = ellipse(3.0, 9.0, 3.4, 3.6) | ellipse(12.0, 9.0, 3.4, 3.6)
    for (x, y) in rope | knots:
        band = (x + y) % 4
        base = RED if band < 2 else CREAM
        top = min(yy for (xx, yy) in rope | knots if xx == x)
        bot = max(yy for (xx, yy) in rope | knots if xx == x)
        k = 3 if y <= top + 1 else 1 if y >= bot - 1 else 2
        s.put(x, y, base[k])
    # frayed tassels at both ends, resting on the floor
    s.flat({(0, 13), (1, 13), (1, 14), (0, 14), (2, 13), (2, 14)}, CREAM[2])
    s.flat({(13, 13), (14, 13), (15, 13), (13, 14), (14, 14), (15, 14)}, CREAM[1])
    s.outline()
    s.put(1, 7, CREAM[4])
    return s


def toy_rubber_duck():
    s = Spr(16, 16)
    body = ellipse(8.6, 10.6, 6.4, 4.0) | {(x, 14) for x in range(4, 14)}
    body = {p for p in body if p[1] <= 14}
    s.fill_round(body, GOLD, 8.6, 10.0, 6.4, 4.6)
    head = ellipse(5.6, 5.2, 3.6, 3.6)
    s.fill_round(head, GOLD, 5.6, 5.2, 3.6, 3.6, spec=True)
    s.flat({(13, 7), (14, 7), (14, 8)}, GOLD[2])  # tail tip
    s.outline()
    # beak, eye, wing
    s.grid(0, 5, ["ooo.",
                  "obbo",
                  "oddo",
                  ".oo."], {"o": OUT, "b": ORANGE[3], "d": ORANGE[1]})
    s.put(5, 4, OUT)
    s.grid(8, 9, [".oooo.",
                  "oyyyyo",
                  ".odddo",
                  "..ooo."], {"o": GOLD[0], "y": GOLD[3], "d": GOLD[1]})
    return s


def toy_blocks():
    s = Spr(16, 16)

    def block(x0, y0, r, mark):
        box = rect(x0, y0, x0 + 6, y0 + 6)
        s.flat(box, r[2])
        s.flat({(x, y0 + 1) for x in range(x0 + 1, x0 + 6)}, r[3])
        s.flat({(x0 + 1, y) for y in range(y0 + 1, y0 + 6)}, r[3])
        s.flat({(x0 + 5, y) for y in range(y0 + 2, y0 + 6)}, r[1])
        s.flat({(x, y0 + 5) for x in range(x0 + 2, x0 + 6)}, r[1])
        s.flat(edge(box), OUT)
        s.grid(x0 + 2, y0 + 2, mark, {"w": WHITE[3], "s": WHITE[1]})

    block(1, 8, RED, ["ww.", "w.w", ".ws"])
    block(8, 8, BLUE, ["ww.", "ww.", "..."])
    block(4, 2, GOLD, [".w.", "www", ".s."])
    return s


def toy_spinning_top():
    s = Spr(16, 16)
    body = ellipse(7.5, 7.6, 6.6, 3.4)
    cone = poly([(1.6, 8.0), (13.4, 8.0), (8.2, 14.4), (6.8, 14.4)])
    shape = body | cone
    for (x, y) in shape:
        r = RED if y <= 6 else GOLD if y <= 9 else BLUE
        n = (x - 7.5) / 6.5
        s.put(x, y, r[3] if n < -0.35 else r[1] if n > 0.45 else r[2])
    s.flat({(3, 6), (4, 5)}, RED[4])
    stem = rect(7, 1, 8, 4)
    s.flat(stem, WOOD[3])
    s.flat({(8, y) for y in range(1, 5)}, WOOD[2])
    s.outline()
    return s


def toy_car():
    s = Spr(16, 16)
    body = rect(1, 7, 14, 11) | rows({5: (4, 10), 6: (3, 11), 7: (1, 14)}) | rows({4: (5, 9)})
    s.fill(body, RED, lt=1, sh=1)
    s.flat({(x, 8) for x in range(2, 14)}, RED[3])
    s.put(2, 8, RED[4])
    s.outline()
    s.grid(5, 5, ["gg.gg", "gh.gg"], {"g": GLASS[2], "h": GLASS[4]})
    s.grid(4, 4, ["......."], {})
    s.put(13, 9, GOLD[3])
    for cx in (4, 11):
        w = ellipse(cx, 12.5, 2.4, 2.4)
        s.flat(w, DARK[2])
        s.flat(edge(w), OUT)
        s.put(cx, 12, GRAY[4]); s.put(cx - 1, 12, GRAY[3])
    return s


def toy_drum():
    s = Spr(16, 16)
    body = rect(2, 6, 13, 13) | ellipse(7.5, 13.0, 5.9, 1.6)
    s.fill_cyl(body, RED, 7.5, 6.0)
    # zigzag cords
    zz = {(x, 8 + (abs((x % 4) - 2) * 2) // 1) for x in range(2, 14)}
    zz = {(x, y) for x, y in zz if y <= 12}
    s.flat(zz, GOLD[2])
    s.flat({(x, 7) for x in range(2, 14)}, WHITE[1])
    s.flat({(x, 13) for x in range(2, 14)} | {(x, 12) for x in range(2, 14)}, WHITE[2])
    head = ellipse(7.5, 6.0, 6.0, 2.2)
    s.fill_round(head, CREAM, 7.5, 6.0, 6.0, 2.2, spec=True)
    s.outline()
    # one drumstick resting across the top
    s.grid(9, 1, ["...oo",
                  "..obo",
                  ".owoo",
                  "owo..",
                  "oo..."], {"o": OUT, "w": LWOOD[3], "b": LWOOD[4]})
    return s


def toy_robot():
    s = Spr(16, 16)
    head = rect(3, 3, 12, 8)
    s.fill(head, SILVER, lt=1, sh=1)
    body = rect(4, 9, 11, 13)
    s.fill(body, BLUE, lt=1, sh=1)
    legs = rect(4, 14, 6, 14) | rect(9, 14, 11, 14)
    s.flat(legs, GRAY[3])
    arms = rect(2, 10, 3, 12) | rect(12, 10, 13, 12)
    s.flat(arms, SILVER[2])
    s.flat({(7, 1), (8, 1), (7, 2), (8, 2)}, RED[2])
    s.put(7, 1, RED[4])
    s.outline()
    s.flat({(7, 2), (8, 2)}, OUT)
    s.flat({(7, 3), (8, 3)}, SILVER[2])
    s.flat({(5, 5), (6, 5), (9, 5), (10, 5)}, TEAL[3])
    s.flat({(5, 6), (6, 6), (9, 6), (10, 6)}, TEAL[1])
    s.flat({(6, 7), (7, 7), (8, 7), (9, 7)}, SILVER[0])
    s.flat({(6, 10), (7, 10), (8, 10), (9, 10)}, GOLD[2])
    s.flat({(7, 11), (8, 11)}, RED[2])
    s.flat({(x, 9) for x in range(4, 12)}, OUT)
    return s


def toy_beach_ball():
    s = Spr(16, 16)
    ball = ellipse(7.5, 7.8, 6.4, 6.4)
    cols = [RED, WHITE, BLUE, GOLD, GREEN]
    th = -0.55
    for (x, y) in ball:
        nx, ny = (x - 7.5) / 6.6, (y - 7.8) / 6.6
        rx = nx * math.cos(th) - ny * math.sin(th)
        ry = nx * math.sin(th) + ny * math.cos(th)
        q = math.sqrt(max(1e-6, 1 - ry * ry))
        seg = max(0, min(4, int((rx / q + 1) / 2 * 5)))
        r = cols[seg] if ry > -0.8 else WHITE
        i = -0.5 * nx - 0.6 * ny + 0.62 * math.sqrt(max(0, 1 - nx * nx - ny * ny))
        s.put(x, y, r[3] if i > 0.7 else r[2] if i > 0.05 else r[1])
    s.put(4, 4, WHITE[4]); s.put(5, 4, WHITE[4]); s.put(4, 5, WHITE[3])
    s.outline()
    return s


TOYS = [("yarn_ball", toy_yarn_ball), ("rope_toy", toy_rope), ("rubber_duck", toy_rubber_duck),
        ("toy_blocks", toy_blocks), ("spinning_top", toy_spinning_top), ("toy_car", toy_car),
        ("toy_drum", toy_drum), ("toy_robot", toy_robot), ("beach_ball", toy_beach_ball)]


# --------------------------------------------------------------------- eyewear (32x32)
# lens centres (7.5, 15.5) and (23.5, 15.5); everything mirror-symmetric.
LX, LY = 7.5, 15.5


def heart(cx, cy, w, h):
    """Heart about w wide, h tall, centred at (cx, cy)."""
    r = w / 4.0
    top = cy - h / 2 + r
    pts = ellipse(cx - r + 0.1, top, r + 0.25, r + 0.25) | ellipse(cx + r - 0.1, top, r + 0.25, r + 0.25)
    pts |= poly([(cx - w / 2 - 0.1, top + 0.2), (cx + w / 2 + 0.1, top + 0.2), (cx + 0.5, cy + h / 2 + 0.3),
                 (cx - 0.5, cy + h / 2 + 0.3)])
    return pts


def frame_glasses(outer, hole, r, bridge_col=None, arm=True, shade="round"):
    s = Spr(32, 32)
    ring = outer - hole
    if shade == "round":
        s.fill_round(ring, r, LX, LY, 6.6, 6.6)
    else:
        s.fill(ring, r, lt=2, sh=2)
    s.outline()
    s.dup(16)
    bc = bridge_col or r[2]
    s.grid(14, 13, ["oooo", "bbbb", "oooo"], {"o": OUT, "b": bc})
    s.put(15, 14, r[3])
    if arm:
        s.grid(0, 13, ["o", "b", "o"], {"o": OUT, "b": bc})
        s.grid(31, 13, ["o", "b", "o"], {"o": OUT, "b": bc})
    return s


def glint(s, pts):
    for x, y in pts:
        s.put(x, y, WHITE[4])
        s.put(x + 16, y, WHITE[4])


def eye_round():
    outer = ellipse(LX, LY, 6.6, 6.4)
    hole = ellipse(LX, LY, 4.7, 4.5)
    s = frame_glasses(outer, hole, NAVY)
    glint(s, [(5, 12), (4, 13)])
    return s


def eye_sunglasses():
    s = Spr(32, 32)
    lens = rows({11: (1, 14), 12: (1, 14), 13: (1, 14), 14: (1, 14), 15: (1, 14), 16: (1, 14),
                 17: (2, 13), 18: (3, 12), 19: (4, 11)})
    s.fill(lens, DARK, lt=1, sh=1)
    # diagonal glare streak
    s.flat({(4, 13), (5, 12), (4, 14), (5, 13), (6, 12), (8, 15), (9, 14)}, BLACK[3])
    s.flat({(4, 13), (5, 12)}, BLACK[4])
    s.outline()
    s.dup(16)
    # thick top bar across both lenses
    s.flat({(x, 11) for x in range(1, 31)}, RED[2])
    s.flat({(x, 11) for x in range(2, 14)} | {(x, 11) for x in range(18, 30)}, RED[3])
    s.flat({(x, 10) for x in range(0, 32)}, OUT)
    s.flat({(x, 12) for x in range(14, 18)}, OUT)
    s.put(0, 11, OUT); s.put(31, 11, OUT)
    return s


def eye_star():
    outer = star5(LX, LY + 0.6, 7.6, 3.9)
    hole = erode(outer, 2) & ellipse(LX, LY + 0.7, 4.2, 4.0)
    outer = {p for p in outer if 0 <= p[0] <= 15}
    s = frame_glasses(outer, hole, GOLD, arm=False, shade="flat")
    glint(s, [(6, 13)])
    return s


HEART14 = ["..XXX....XXX..",
           ".XXXXX..XXXXX.",
           "XXXXXXXXXXXXXX",
           "XXXXXXXXXXXXXX",
           "XXXXXXXXXXXXXX",
           "XXXXXXXXXXXXXX",
           ".XXXXXXXXXXXX.",
           "..XXXXXXXXXX..",
           "...XXXXXXXX...",
           "....XXXXXX....",
           ".....XXXX.....",
           "......XX......"]


def eye_heart():
    outer = {(1 + i, 10 + j) for j, line in enumerate(HEART14) for i, ch in enumerate(line) if ch == "X"}
    hole = erode(outer, 3)
    s = frame_glasses(outer, hole, PINK, arm=False, shade="flat")
    glint(s, [(5, 13)])
    return s


def eye_goggles():
    s = Spr(32, 32)
    rim = ellipse(LX, LY, 6.4, 5.4)
    lens = ellipse(LX, LY, 4.4, 3.5)
    s.fill_round(rim, ORANGE, LX, LY, 6.4, 5.4)
    s.fill_round(lens, GLASS, LX - 0.5, LY - 0.5, 4.4, 3.5, cuts=(0.9, 0.55, -0.2))
    s.flat(edge(lens), ORANGE[0])
    s.flat({(5, 13), (6, 13), (5, 14)}, WHITE[4])
    s.outline()
    s.dup(16)
    # strap stubs and nose strap
    s.grid(0, 13, ["ooo", "sss", "sss", "ooo"], {"o": OUT, "s": TEAL[2]})
    s.grid(29, 13, ["ooo", "sss", "sss", "ooo"], {"o": OUT, "s": TEAL[1]})
    s.grid(14, 14, ["oooo", "ssss", "oooo"], {"o": OUT, "s": TEAL[2]})
    for x in (1, 30):
        s.put(x, 14, TEAL[3] if x == 1 else TEAL[2])
    return s


def eye_mask():
    s = Spr(32, 32)
    half = rows({9: (0, 1), 10: (0, 4), 11: (0, 9), 12: (1, 12), 13: (2, 15), 14: (2, 15), 15: (2, 15),
                 16: (2, 15), 17: (2, 15), 18: (3, 14), 19: (4, 12), 20: (6, 10)})
    s.fill(half, RED, lt=1, sh=2)
    s.erase(ellipse(LX + 0.5, LY + 0.2, 3.0, 1.9))
    s.mirror()
    s.outline(holes=True)
    s.put(15, 18, RED[1]); s.put(16, 18, RED[1])
    s.flat({(2, 12), (3, 12), (3, 13)}, RED[4])
    return s


EYEWEAR = [("round_glasses", eye_round), ("sunglasses", eye_sunglasses), ("star_glasses", eye_star),
           ("heart_glasses", eye_heart), ("swim_goggles", eye_goggles), ("hero_mask", eye_mask)]


# --------------------------------------------------------------------- neckwear (32x32)
# horizontal centre between columns 15/16; row 12 is the neck line.
NX = 15.5


def collar(x0, x1, top_edge, top_mid, thick):
    """A band that sags in the middle: top row goes top_edge -> top_mid -> top_edge."""
    pts = set()
    half = (x1 - x0) / 2.0 + 0.5
    for x in range(x0, x1 + 1):
        t = (x - NX) / half
        top = int(round(top_mid - (top_mid - top_edge) * t * t))
        pts |= {(x, y) for y in range(top, top + thick)}
    return pts


def shade_band(s, pts, r):
    """Band shading: top rows light, bottom rows shadow (per column)."""
    for (x, y) in pts:
        col = [yy for (xx, yy) in pts if xx == x]
        top, bot = min(col), max(col)
        s.put(x, y, r[3] if y == top + 1 else r[1] if y >= bot - 1 else r[2])


def neck_bow_tie():
    s = Spr(32, 32)
    band = collar(6, 25, 10, 12, 4)
    shade_band(s, band, NAVY)
    s.outline()
    wing = rows({9: (4, 6), 10: (4, 8), 11: (4, 10), 12: (4, 12), 13: (4, 13), 14: (4, 13), 15: (4, 13),
                 16: (4, 12), 17: (4, 10), 18: (4, 8), 19: (4, 6)})
    wings = mirror_x(wing, 32)
    w2 = Spr(32, 32)
    w2.fill(wings, RED, lt=2, sh=2)
    w2.flat({(6, 11), (7, 11), (6, 12)}, RED[4])
    # folds toward the knot
    w2.flat({(10, 14), (11, 15), (21, 14), (20, 15)}, RED[1])
    knot = rect(13, 11, 18, 17)
    w2.fill(knot, RED, lt=1, sh=1)
    w2.flat({(14, 12), (15, 12), (14, 13)}, RED[4])
    w2.outline()
    w2.flat({(13, y) for y in range(12, 17)} | {(18, y) for y in range(12, 17)}, OUT)
    s.c.update(w2.c)
    return s


def neck_scarf():
    s = Spr(32, 32)
    band = collar(4, 27, 9, 12, 6)
    tail = rows({y: (7, 12) for y in range(14, 25)})
    stripes = [GREEN, CREAM]
    for (x, y) in band:
        r = stripes[(x // 3) % 2]
        col = [yy for (xx, yy) in band if xx == x]
        s.put(x, y, r[3] if y <= min(col) + 1 else r[1] if y >= max(col) - 1 else r[2])
    s.outline()
    t = Spr(32, 32)
    for (x, y) in tail:
        r = stripes[((y - 14) // 3) % 2]
        t.put(x, y, r[3] if x <= 8 else r[1] if x >= 11 else r[2])
    t.outline()
    # fringe
    t.grid(7, 25, ["ocococo", ".o.o.o."], {"o": OUT, "c": CREAM[2]})
    s.c.update(t.c)
    # fold line where the tail leaves the band
    s.flat({(x, 14) for x in range(7, 13)}, OUT)
    return s


def neck_bell_collar():
    s = Spr(32, 32)
    band = collar(5, 26, 10, 12, 5)
    shade_band(s, band, RED)
    s.outline()
    for x in (8, 23):
        y = min(yy for (xx, yy) in band if xx == x) + 2
        s.put(x, y, GOLD[3]); s.put(x + 1 if x < 16 else x - 1, y, GOLD[1])
    b = Spr(32, 32)
    bell = ellipse(NX, 20.0, 4.6, 4.4)
    ring = rect(15, 15, 16, 16)
    b.fill_round(bell, GOLD, NX, 20.0, 4.6, 4.4, spec=True)
    b.flat(ring, GOLD[1])
    b.outline()
    b.grid(12, 21, ["oooooooo", "...oo..."], {"o": OUT})
    b.flat({(13, 20), (14, 20), (15, 20), (16, 20), (17, 20), (18, 20)}, GOLD[1])
    s.c.update(b.c)
    s.put(15, 16, OUT); s.put(16, 16, OUT)
    return s


def neck_lei():
    s = Spr(32, 32)
    cols = [PINK, GOLD, PURPLE, ORANGE, PINK]
    n = len(cols)
    centres = []
    for i in range(n):
        t = i / (n - 1)
        x = 5.5 + t * 20.0
        u = (x - NX) / 10.0
        y = 17.5 - 5.5 * u * u
        centres.append((x, y))
    # leaves peeking between flowers
    for i in range(n - 1):
        (x0, y0), (x1, y1) = centres[i], centres[i + 1]
        lx, ly = (x0 + x1) / 2, (y0 + y1) / 2 + 3.2
        lf = ellipse(lx, ly, 2.2, 1.6)
        s.flat(lf, GREEN[2])
        s.put(int(lx), int(ly), GREEN[3])
    order = [0, 4, 1, 3, 2]
    for i in order:
        x, y = centres[i]
        r = cols[i]
        fl = ellipse(x, y, 2.2, 2.2)
        for k in range(5):
            a = math.radians(-90 + 72 * k + i * 15)
            fl |= ellipse(x + 2.6 * math.cos(a), y + 2.6 * math.sin(a), 1.9, 1.9)
        f = Spr(32, 32)
        f.fill(fl, r, lt=1, sh=2)
        f.outline()
        cx, cy = int(round(x - 0.5)), int(round(y - 0.5))
        f.flat({(cx, cy), (cx + 1, cy), (cx, cy + 1), (cx + 1, cy + 1)}, GOLD[3] if r is not GOLD else ORANGE[3])
        f.put(cx, cy, WHITE[4])
        s.c.update(f.c)
    s.outline()
    return s


def neck_medal():
    s = Spr(32, 32)
    band = collar(5, 26, 10, 12, 4)
    lstrap = poly([(5.0, 11.0), (11.0, 11.0), (16.6, 17.5), (11.0, 17.5)])
    rstrap = mirror_x(lstrap, 32) - lstrap
    lstrap = mirror_x(lstrap, 32) - rstrap
    for part in (band, rstrap, lstrap):
        for (x, y) in part:
            s.put(x, y, BLUE[2])
        for (x, y) in part:
            if (x + 1, y) not in part or (x, y + 1) not in part:
                s.put(x, y, BLUE[1])
            elif (x - 1, y) not in part or (x, y - 1) not in part:
                s.put(x, y, BLUE[3])
    s.outline()
    m = Spr(32, 32)
    m.grid(10, 16, ["....oooo....",
                    "..oollggoo..",
                    ".olddddddgo.",
                    "oldddhsdddgo",
                    "olddddsdddgo",
                    "oldssssssdgo",
                    "olddssssddgo",
                    "olddssssddgo",
                    "ogdssddssdgo",
                    ".ogddddddgo.",
                    "..oogggggo..",
                    "....oooo...."],
           {"o": OUT, "l": GOLD[3], "g": GOLD[2], "d": GOLD[1], "s": GOLD[3], "h": GOLD[4]})
    m.put(16, 19, GOLD[3])
    m.grid(14, 14, ["oooo", "oggo"], {"o": OUT, "g": GOLD[2]})
    s.c.update(m.c)
    return s


def neck_bandana():
    s = Spr(32, 32)
    band = collar(4, 27, 9, 11, 5)
    tri = poly([(4.5, 12), (27.5, 12), (16.4, 26.6), (14.6, 26.6)])
    cloth = band | tri
    s.fill(cloth, BLUE, lt=1, sh=2)
    # polka dots on a staggered grid
    for j, y in enumerate(range(12, 25, 4)):
        for x in range(6 + (j % 2) * 2, 27, 4):
            dot = {(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)}
            if all((p[0], p[1]) in erode(cloth, 1) for p in dot):
                s.flat(dot, WHITE[3])
                s.put(x + 1, y + 1, WHITE[1])
    s.outline()
    # fold line where the band meets the triangle
    s.flat({(x, y) for (x, y) in collar(6, 25, 13, 15, 1)}, BLUE[0])
    return s


NECKWEAR = [("bow_tie", neck_bow_tie), ("striped_scarf", neck_scarf), ("bell_collar", neck_bell_collar),
            ("flower_lei", neck_lei), ("gold_medal", neck_medal), ("polka_bandana", neck_bandana)]


# --------------------------------------------------------------------- furniture (32x32)
# bottom-anchored: stands on row 31, centred on the 15/16 line.
FX = 15.5


def layer(s, fn):
    """Draw into a fresh sprite, outline it, then paste over s (internal outlines)."""
    t = Spr(32, 32)
    fn(t)
    t.outline()
    s.c.update(t.c)
    return t


def fur_pet_bed():
    s = Spr(32, 32)
    rim = ellipse(FX, 24.0, 15.0, 7.4)
    rim = {p for p in rim if p[1] <= 31}
    s.fill_round(rim, BLUE, FX, 22.0, 15.0, 9.0)
    s.outline()
    hole = ellipse(FX, 22.2, 11.0, 4.2)
    s.flat(hole, BLUE[0])
    cushion = {p for p in ellipse(FX, 23.4, 10.4, 3.8) if p[1] >= 20}
    s.fill_round(cushion, CREAM, FX, 22.6, 10.4, 4.2)
    s.flat({p for p in edge(hole) if p[1] <= 22}, OUT)
    # rim highlight band and a little stitched seam on the front
    s.flat({(x, 19) for x in range(9, 15)}, BLUE[4])
    for x in range(5, 27, 3):
        y = int(round(24.0 + 5.4 * math.sqrt(max(0, 1 - ((x - FX) / 15.0) ** 2))))
        s.put(x, y - 1, BLUE[1])
    s.put(12, 22, WHITE[4]); s.put(13, 22, WHITE[4])
    return s


def fur_potted_plant():
    s = Spr(32, 32)

    def leaves(t):
        blobs = [(15.5, 10.0, 4.4, 4.4), (10.0, 13.5, 4.6, 4.0), (21.0, 13.5, 4.6, 4.0), (7.0, 19.0, 4.0, 3.2),
                 (24.0, 19.0, 4.0, 3.2), (12.5, 18.0, 4.2, 3.8), (18.5, 18.0, 4.2, 3.8)]
        for cx, cy, rx, ry in blobs:
            e = ellipse(cx, cy, rx, ry)
            t.fill_round(e, GREEN, cx, cy, rx, ry, cuts=(2, 0.55, 0.05))
            # leaf midrib
            t.put(int(cx), int(cy), GREEN[1])
            t.put(int(cx) - 1, int(cy) - 1, GREEN[4])
    layer(s, leaves)

    def pot(t):
        body = poly([(8.6, 22.0), (22.4, 22.0), (20.4, 31.6), (10.6, 31.6)])
        t.fill_cyl(body, TERRA, FX, 6.0)
        lip = rect(7, 21, 24, 24)
        t.fill_cyl(lip, TERRA, FX, 8.0)
        t.flat({(x, 22) for x in range(8, 22)}, TERRA[3])
    layer(s, pot)
    s.flat({(x, 25) for x in range(10, 22)}, TERRA[0])
    s.flat({(x, 25) for x in range(10, 22)} - {(10, 25), (21, 25)}, OUT)
    return s


def fur_floor_lamp():
    s = Spr(32, 32)

    def base(t):
        b = ellipse(FX, 29.6, 6.2, 2.2) | rect(10, 29, 21, 31)
        b = {p for p in b if p[1] <= 31}
        t.fill_round(b, BLACK, FX, 29.0, 6.2, 2.6)
        pole = rect(15, 10, 16, 29)
        t.flat(pole, GOLD[2])
        t.flat({(15, y) for y in range(10, 29)}, GOLD[3])
    layer(s, base)

    def shade(t):
        sh = poly([(10.6, 1.4), (20.4, 1.4), (25.6, 12.6), (5.4, 12.6)])
        t.fill_cyl(sh, CREAM, FX, 9.0)
        t.flat({(x, 11) for x in range(6, 26)} & sh, GOLD[2])
        t.flat({(x, 12) for x in range(6, 26)} & sh, GOLD[1])
        t.flat({(x, 2) for x in range(11, 20)} & sh, CREAM[4])
    layer(s, shade)
    # warm glow under the shade
    s.flat({(x, 13) for x in range(12, 20)}, GOLD[3])
    s.flat({(x, 13) for x in (11, 20)}, OUT)
    s.flat({(x, 14) for x in range(12, 20)}, OUT)
    s.flat({(15, 14), (16, 14)}, GOLD[2])
    return s


def fur_bookshelf():
    s = Spr(32, 32)
    frame = rect(5, 2, 26, 31)
    s.fill(frame, WOOD, lt=1, sh=1)
    s.outline()
    shelves = [(4, 11), (13, 20), (22, 29)]  # inner (top, bottom) rows of each compartment
    book_cols = [RED, BLUE, GOLD, GREEN, PURPLE, TEAL, PINK, ORANGE]
    rng = [3, 1, 2, 0, 3, 2, 1, 3, 0, 2, 1, 0, 2, 3]
    k = 0
    for si, (top, bot) in enumerate(shelves):
        s.flat(rect(7, top, 24, bot), WOOD[0])
        x = 7
        while x <= 23:
            w = 2 if rng[k % len(rng)] != 3 else 3
            if x + w - 1 > 24:
                w = 24 - x + 1
            h = bot - top + 1 - rng[(k + si) % len(rng)] % 3
            r = book_cols[(k * 3 + si) % len(book_cols)]
            if si == 1 and 18 <= x <= 21:
                # a little round toy on the middle shelf instead of books
                ball = ellipse(21.0, bot - 1.6, 2.4, 2.4)
                s.fill_round(ball, RED, 21.0, bot - 1.6, 2.4, 2.4)
                s.flat({p for p in edge(ball) if p[1] < bot or True}, OUT)
                s.put(20, bot - 3, RED[4])
                x = 24
                break
            book = rect(x, bot - h + 1, x + w - 1, bot)
            s.flat(book, r[2])
            s.flat({(x, y) for y in range(bot - h + 1, bot + 1)}, r[3])
            if w == 3:
                s.flat({(x + 2, y) for y in range(bot - h + 1, bot + 1)}, r[1])
            s.put(x + (1 if w > 1 else 0), bot - h + 3, GOLD[3] if r is not GOLD else WHITE[3])
            s.flat({(xx, bot - h) for xx in range(x, x + w)}, OUT)
            x += w
            if x <= 24:
                s.flat({(x, y) for y in range(bot - h + 1, bot + 1)}, OUT)
                x += 1
            k += 1
        # shelf board under each compartment
        s.flat({(xx, bot + 1) for xx in range(6, 26)}, WOOD[3])
    s.flat({(xx, 31) for xx in range(5, 27)}, OUT)
    s.flat({(xx, 30) for xx in range(6, 26)}, WOOD[1])
    return s


def fur_toy_chest():
    s = Spr(32, 32)

    def body(t):
        b = rect(4, 18, 27, 31)
        t.fill(b, BLUE, lt=1, sh=2)
        for x0 in (7, 23):
            t.flat(rect(x0, 19, x0 + 1, 30), GOLD[2])
            t.flat({(x0, y) for y in range(19, 31)}, GOLD[3])
    layer(s, body)

    def lid(t):
        l = rows({13: (6, 25), 14: (4, 27), 15: (3, 28), 16: (3, 28), 17: (3, 28), 18: (3, 28), 19: (3, 28)})
        t.fill(l, RED, lt=1, sh=2)
        for x0 in (7, 23):
            t.flat(rect(x0, 14, x0 + 1, 19), GOLD[2])
            t.flat({(x0, y) for y in range(14, 20)}, GOLD[3])
    layer(s, lid)
    # latch
    s.grid(14, 18, ["oooo", "oggo", "ogdo", "oooo"], {"o": OUT, "g": GOLD[3], "d": GOLD[1]})
    # star sticker
    s.grid(13, 23, ["..y...", ".yyyy.", "yyyyyy"[:6], ".yyyy.", ".y..y."][:5], {"y": GOLD[3]})
    s.put(5, 14, RED[4]); s.put(6, 14, RED[4])
    return s


def fur_armchair():
    s = Spr(32, 32)

    def legs(t):
        for x in (6, 24):
            t.flat(rect(x, 28, x + 1, 31), WOOD[2])
    layer(s, legs)

    def back(t):
        b = rows({6: (10, 21), 7: (8, 23), 8: (7, 24)}) | rect(6, 9, 25, 22)
        t.fill_round(b, TEAL, FX, 14.0, 10.0, 10.0, cuts=(2, 0.45, 0.0))
        # two vertical cushion seams
        for x in (11, 20):
            t.flat({(x, y) for y in range(10, 20)}, TEAL[1])
    layer(s, back)

    def seat(t):
        c = rect(7, 21, 24, 28)
        t.fill(c, TEAL, lt=1, sh=2)
        t.flat({(x, 22) for x in range(9, 23)}, TEAL[3])
        t.flat({(x, 27) for x in range(8, 24)}, TEAL[1])
    layer(s, seat)

    def arms(t):
        for x0 in (2, 24):
            a = rows({16: (x0 + 1, x0 + 4), 17: (x0, x0 + 5)}) | rect(x0, 18, x0 + 5, 28)
            t.fill(a, TEAL, lt=1, sh=2)
            t.flat({(x0 + 1, 17), (x0 + 2, 17), (x0 + 1, 18)}, TEAL[4])
    layer(s, arms)
    return s


def fur_fish_bowl():
    s = Spr(32, 32)

    def stand(t):
        top = rect(9, 26, 22, 27)
        t.fill(top, WOOD, lt=1, sh=1)
        for x in (10, 20):
            t.flat(rect(x, 28, x + 1, 31), WOOD[2])
            t.put(x, 28, WOOD[3])
    layer(s, stand)

    def bowl(t):
        g = ellipse(FX, 17.5, 9.4, 8.8)
        g = {p for p in g if p[1] >= 9 and p[1] <= 26}
        for p in g:
            t.put(p[0], p[1], GLASS[3])
        water = {p for p in g if p[1] >= 13}
        t.fill_round(water, GLASS, FX, 17.5, 9.4, 8.8, cuts=(2, 0.75, -0.1))
        t.flat({p for p in water if p[1] == 13}, GLASS[4])
        # pebbles
        for x, y, c in ((11, 25, PINK[3]), (12, 25, PINK[3]), (14, 25, GOLD[3]), (17, 25, GREEN[3]), (18, 25, GREEN[3]),
                        (20, 25, PINK[3]), (13, 24, GREEN[3]), (19, 24, GOLD[3])):
            if (x, y) in g:
                t.put(x, y, c)
        # weed
        t.flat({(9, 21), (9, 22), (10, 23), (9, 24), (10, 20)}, GREEN[2])
    layer(s, bowl)
    # rim / opening at the top
    s.flat({(x, 9) for x in range(10, 22)}, OUT)
    s.flat({(x, 10) for x in range(11, 21)}, GLASS[2])
    s.flat({(x, 11) for x in range(11, 21)}, OUT)
    s.put(10, 10, OUT); s.put(21, 10, OUT)
    # glass glint
    s.flat({(8, 14), (8, 15), (9, 13)}, WHITE[4])
    s.put(9, 17, WHITE[4])
    # orange fish swimming left
    s.grid(12, 16, ["..oooo..o.",
                    ".ollffooto",
                    "owffffffto",
                    ".offddooto",
                    "..oooo..o."], {"o": OUT, "f": ORANGE[2], "l": ORANGE[3], "d": ORANGE[1],
                                    "t": ORANGE[3], "w": WHITE[4]})
    return s


def fur_beanbag():
    s = Spr(32, 32)
    bag = ellipse(FX, 25.0, 14.0, 7.2) | ellipse(13.5, 18.0, 9.0, 7.0)
    bag = {p for p in bag if p[1] <= 31}
    s.fill_round(bag, PURPLE, 14.5, 21.0, 14.0, 11.0, spec=False, cuts=(2, 0.6, 0.1))
    # seat dent and seam
    dent = ellipse(18.0, 21.5, 6.0, 2.4)
    for p in dent:
        if p in bag:
            s.put(p[0], p[1], PURPLE[1])
    s.flat({p for p in edge(dent) if p[1] < 21}, PURPLE[0])
    s.flat({(8, 14), (9, 13), (10, 13), (8, 15)}, PURPLE[4])
    s.flat({(x, 29) for x in range(9, 23)}, PURPLE[1])
    s.outline()
    return s


def fur_rug():
    s = Spr(32, 32)
    outer = ellipse(FX, 26.6, 15.4, 4.9)
    mid = ellipse(FX, 26.6, 11.6, 3.3)
    inner = ellipse(FX, 26.6, 7.0, 1.8)
    s.flat(outer, TEAL[2])
    s.flat({p for p in outer if p[1] <= 24}, TEAL[3])
    s.flat(mid, CREAM[2])
    s.flat({p for p in mid if p[1] <= 25}, CREAM[3])
    s.flat(inner, GOLD[2])
    s.flat({p for p in inner if p[1] <= 26}, GOLD[3])
    # dashes on the outer ring
    for x in range(3, 29, 3):
        y = 26
        if (x, y) in outer and (x, y) not in mid:
            s.put(x, y, TEAL[1])
    s.flat({p for p in outer if p[1] >= 30}, TEAL[1])
    s.outline()
    return s


def fur_cactus():
    s = Spr(32, 32)

    def plant(t):
        trunk = ellipse(FX, 9.0, 4.0, 4.0) | rect(12, 9, 19, 24)
        larm = rect(6, 12, 9, 17) | rect(6, 17, 12, 20) | ellipse(7.5, 12.0, 1.9, 1.9)
        rarm = rect(22, 9, 25, 15) | rect(19, 14, 25, 17) | ellipse(23.5, 9.0, 1.9, 1.9)
        for part, cx, hw in ((larm, 7.5, 2.0), (rarm, 23.5, 2.0)):
            t.fill_cyl(part, GREEN, cx, hw, cuts=(-0.2, 0.45))
        t.fill_cyl(trunk, GREEN, FX, 4.0, cuts=(-0.4, 0.45))
        # ribs
        t.flat({(14, y) for y in range(8, 24)}, GREEN[2])
        t.flat({(17, y) for y in range(8, 24)}, GREEN[1])
        t.flat({(13, 7), (13, 8), (14, 6)}, GREEN[4])
    layer(s, plant)
    # spines (light dots in 2 px clusters) and a flower on top
    for x, y in ((13, 12), (16, 16), (13, 20), (18, 11), (7, 15), (23, 12)):
        s.put(x, y, CREAM[3])
    s.grid(13, 2, [".oooo.", "opppao", "opyypo", ".oooo."], {"o": OUT, "p": PINK[2], "a": PINK[3], "y": GOLD[3]})

    def pot(t):
        body = poly([(9.6, 24.0), (21.4, 24.0), (19.6, 31.6), (11.4, 31.6)])
        t.fill_cyl(body, TERRA, FX, 5.5)
        lip = rect(8, 23, 23, 25)
        t.fill_cyl(lip, TERRA, FX, 7.5)
        t.flat({(x, 24) for x in range(9, 23)}, TERRA[3])
    layer(s, pot)
    s.flat({(x, 26) for x in range(10, 22)}, OUT)
    return s


def fur_telescope():
    s = Spr(32, 32)

    def tripod(t):
        for (x0, x1) in ((15.5, 6.0), (15.5, 25.0), (15.5, 15.5)):
            for i in range(0, 41):
                tt = i / 40
                x = x0 + (x1 - x0) * tt
                y = 18 + 13.4 * tt
                t.put(int(round(x - 0.5)), int(round(y - 0.5)), WOOD[3])
                t.put(int(round(x + 0.5)), int(round(y - 0.5)), WOOD[2])
    layer(s, tripod)

    def tube(t):
        pts = set()
        for i in range(0, 61):
            tt = i / 60
            x = 6.0 + (27.0 - 6.0) * tt
            y = 19.0 + (4.0 - 19.0) * tt
            r = 2.3 + 1.0 * tt
            pts |= ellipse(x, y, r, r)
        for (x, y) in pts:
            # light on the upper-left side of the tube
            d = (x - 6.0) * 15 + (y - 19.0) * 21  # along axis-ish
            side = (x - 6.0) * 0.58 + (y - 19.0) * 0.81 - (d * 0)  # perpendicular toward lower-right
            ax = (x - 6.0, y - 19.0)
            perp = ax[0] * 0.58 + ax[1] * 0.81
            t.put(x, y, NAVY[3] if perp < -1.6 else NAVY[1] if perp > 1.2 else NAVY[2])
        for (x, y) in pts:
            proj = (x - 6.0) * 21 - (y - 19.0) * 15
            if 220 <= proj <= 250 or 470 <= proj <= 500:
                t.put(x, y, GOLD[2] if (x + y) % 2 else GOLD[3])
    layer(s, tube)
    # lens at the top end and eyepiece at the lower end
    s.grid(25, 1, ["..oo", ".ogo", "oggo", "ogo."], {"o": OUT, "g": GLASS[3]})
    s.put(28, 2, WHITE[4])
    s.grid(2, 19, ["ooo", "obo", "ooo"], {"o": OUT, "b": GOLD[2]})
    # mount knob
    s.grid(14, 15, ["oooo", "oyyo", "oooo"], {"o": OUT, "y": GOLD[3]})
    return s


def fur_trophy():
    s = Spr(32, 32)

    def base(t):
        b = rect(8, 26, 23, 31)
        t.fill(b, WOOD, lt=1, sh=1)
        t.flat({(x, 26) for x in range(9, 23)}, WOOD[3])
        t.flat(rect(12, 28, 19, 29), GOLD[3])
        t.flat({(x, 29) for x in range(13, 20)}, GOLD[1])
    layer(s, base)

    def stem(t):
        st = rect(14, 19, 17, 24) | rect(11, 23, 20, 26)
        t.fill_cyl(st, GOLD, FX, 3.0)
    layer(s, stem)

    def handles(t):
        for cx in (6.5, 24.5):
            ring = ellipse(cx, 10.0, 4.0, 4.6) - ellipse(cx, 10.0, 1.8, 2.4)
            t.fill(ring, GOLD, lt=1, sh=1)
    layer(s, handles)

    def cup(t):
        c = {p for p in ellipse(FX, 6.0, 9.0, 14.0) if p[1] >= 3}
        t.fill_cyl(c, GOLD, FX, 8.0)
        t.flat({(x, 4) for x in range(8, 24)} & c, GOLD[1])
        t.flat({(x, 3) for x in range(8, 24)} & c, GOLD[3])
        t.flat({(10, y) for y in range(6, 15)}, GOLD[4])
    layer(s, cup)
    s.flat({(x, 4) for x in range(8, 24)}, OUT)
    # star on the cup front
    s.grid(12, 7, ["...s...",
                   "...s...",
                   "sssssss",
                   ".sssss.",
                   "..sss..",
                   ".ss.ss.",
                   ".s...s."], {"s": GOLD[4]})
    s.flat({(16, 10), (17, 9), (16, 11), (17, 12), (18, 13)}, GOLD[3])
    return s


FURNITURE = [("pet_bed", fur_pet_bed), ("potted_plant", fur_potted_plant), ("floor_lamp", fur_floor_lamp),
             ("bookshelf", fur_bookshelf), ("toy_chest", fur_toy_chest), ("armchair", fur_armchair),
             ("fish_bowl", fur_fish_bowl), ("beanbag", fur_beanbag), ("rug", fur_rug), ("cactus", fur_cactus),
             ("telescope", fur_telescope), ("trophy", fur_trophy)]


def zoom(im, k):
    return im.resize((im.width * k, im.height * k), Image.NEAREST)


def strip(sprs):
    w = sum(s.w for s in sprs)
    h = max(s.h for s in sprs)
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    x = 0
    for s in sprs:
        out.paste(s.image(), (x, h - s.h))
        x += s.w
    return out


def review(im, k, cell, path):
    """Zoomed sheet on a checker-ish light background with cell lines."""
    bg = Image.new("RGBA", (im.width * k, im.height * k), (236, 232, 222, 255))
    d = ImageDraw.Draw(bg)
    for x in range(0, im.width, cell):
        d.line([(x * k, 0), (x * k, im.height * k)], fill=(200, 120, 120, 255))
    bg.alpha_composite(zoom(im, k))
    bg.save(path)


def _pixels(im):
    return [im.getpixel((x, y)) for y in range(im.height) for x in range(im.width)]


def rgb565(c):
    return ((c[0] & 0xF8) << 8) | ((c[1] & 0xFC) << 3) | (c[2] >> 3)


def snap_to_palette(im, base, limit=255):
    """Recolour im's opaque pixels to the nearest colour already in `base` when close,
    so the combined atlas stays within `limit` RGB565 colours."""
    have = {}
    for c in _pixels(base):
        if c[3] == 255:
            have.setdefault(rgb565(c), c[:3])
    pal = list(have.values())
    new = sorted({c[:3] for c in _pixels(im) if c[3] == 255 and rgb565(c) not in have})
    for limit in range(12, 200, 4):
        mapping = {}
        for c in new:
            best = min(pal, key=lambda q: sum((a - b) ** 2 for a, b in zip(c, q)))
            if sum((a - b) ** 2 for a, b in zip(c, best)) <= limit * limit:
                mapping[c] = best
        extra = {rgb565(c) for c in new if c not in mapping}
        if len(have) + len(extra) <= limit:
            break
    out = im.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b, a = px[x, y]
            if a == 255 and (r, g, b) in mapping:
                px[x, y] = mapping[(r, g, b)] + (255,)
    return out, len(have) + len(extra), limit


def append_sheet(path, json_path, old_count, size, sprites, snap=False):
    old = Image.open(path).convert("RGBA")
    old = old.crop((0, 0, old_count * size, size))
    new = strip(sprites)
    info = ""
    if snap:
        new, ncol, limit = snap_to_palette(new, old)
        info = f" ({ncol} rgb565 colours, snap limit {limit})"
    out = Image.new("RGBA", (old.width + new.width, size), (0, 0, 0, 0))
    out.paste(old, (0, 0))
    out.paste(new, (old.width, 0))
    out.save(path)
    print(f"{path.relative_to(ROOT)} {out.size}{info}")
    return out


def write_sheet(dirname, stem, items):
    d = PACKS / dirname
    d.mkdir(parents=True, exist_ok=True)
    im = strip([f() for _, f in items])
    im.save(d / f"{stem}.png")
    (d / f"{stem}.json").write_text(json.dumps({"size": 32, "sheet": f"{stem}.png",
                                                "order": [n for n, _ in items]}) + "\n")
    print(f"packs/{dirname}/{stem}.png {im.size}")
    return im


def update_order(json_path, old_count, names, pretty):
    spec = json.loads(json_path.read_text())
    spec["order"] = spec["order"][:old_count] + names
    json_path.write_text((json.dumps(spec, indent=2) if pretty else json.dumps(spec)) + ("" if pretty else "\n"))


def _font(size, bold=False):
    from PIL import ImageFont
    try:
        return ImageFont.truetype("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf", size)
    except OSError:
        return ImageFont.load_default(size=size)


def dress(pet_png, eyes_mid, neck, head_top, hat=None, eye=None, neckw=None):
    """Compose one pet idle frame (cell 0,0) with wearables at 1x. Returns (image, origin_y)."""
    pet = Image.open(pet_png).convert("RGBA").crop((0, 0, 64, 64))
    top = 20
    out = Image.new("RGBA", (64, 64 + top), (0, 0, 0, 0))
    out.paste(pet, (0, top))
    if neckw is not None:
        out.alpha_composite(neckw, (neck[0] - 16, neck[1] - 12 + top))
    if eye is not None:
        out.alpha_composite(eye, (eyes_mid[0] - 16, eyes_mid[1] - 16 + top))
    if hat is not None:
        out.alpha_composite(hat, (head_top[0] - 12, head_top[1] - 24 + top))
    return out


def preview(path):
    Z = 4
    bg = (246, 243, 236, 255)
    ink = (40, 34, 52, 255)
    sub = (120, 110, 130, 255)
    groups = [
        ("Hats (24 px, new 6)", 24, HATS),
        ("Toys (16 px item icons, new 9)", 16, TOYS),
        ("Eyewear (32 px)", 32, EYEWEAR),
        ("Neckwear (32 px)", 32, NECKWEAR),
        ("Furniture (32 px, bottom-anchored)", 32, FURNITURE),
    ]
    pad = 24
    gap = 14
    label_h = 30
    name_h = 18
    width = 1500
    blocks = []
    y = pad + 44
    for title, size, items in groups:
        cell = size * Z
        per_row = max(1, (width - 2 * pad + gap) // (cell + gap))
        nrows = (len(items) + per_row - 1) // per_row
        h = label_h + nrows * (cell + name_h + gap)
        blocks.append((title, size, items, y, per_row))
        y += h + 10
    mock_y = y
    mock_h = label_h + (64 + 20) * Z + name_h + 20
    height = mock_y + mock_h + pad
    im = Image.new("RGBA", (width, height), bg)
    d = ImageDraw.Draw(im)
    d.text((pad, pad), "Shop v2 - new items (4x)", fill=ink, font=_font(26, True))
    for title, size, items, by, per_row in blocks:
        d.text((pad, by), title, fill=ink, font=_font(18, True))
        cell = size * Z
        for i, (name, fn) in enumerate(items):
            r, c = divmod(i, per_row)
            x0 = pad + c * (cell + gap)
            y0 = by + label_h + r * (cell + name_h + gap)
            d.rectangle([x0 - 1, y0 - 1, x0 + cell, y0 + cell], outline=(222, 216, 204, 255))
            im.alpha_composite(zoom(fn().image(), Z), (x0, y0))
            d.text((x0, y0 + cell + 2), name, fill=sub, font=_font(12))
    d.text((pad, mock_y), "Mock-ups (pet idle frame 0, 1x placement, shown at 4x)", fill=ink, font=_font(18, True))
    get = lambda items, n: dict(items)[n]().image()
    mocks = [
        ("gray_wolf: cap + round glasses + bow tie", "gray_wolf", (29, 25), (30, 40), (30, 7),
         "baseball_cap", "round_glasses", "bow_tie"),
        ("garden_ant: cap + round glasses + bow tie", "garden_ant", (31, 29), (31, 44), (31, 10),
         "baseball_cap", "round_glasses", "bow_tie"),
        ("gray_wolf: wizard + star glasses + medal", "gray_wolf", (29, 25), (30, 40), (30, 7),
         "wizard_hat", "star_glasses", "gold_medal"),
        ("garden_ant: straw hat + hearts + lei", "garden_ant", (31, 29), (31, 44), (31, 10),
         "straw_hat", "heart_glasses", "flower_lei"),
    ]
    x0 = pad
    for title, pet, em, nk, ht, h, e, n in mocks:
        comp = dress(PACKS / "src" / f"{pet}.png", em, nk, ht, get(HATS, h), get(EYEWEAR, e), get(NECKWEAR, n))
        y0 = mock_y + label_h
        d.rectangle([x0 - 1, y0 - 1, x0 + comp.width * Z, y0 + comp.height * Z], outline=(222, 216, 204, 255))
        im.alpha_composite(zoom(comp, Z), (x0, y0))
        d.text((x0, y0 + comp.height * Z + 2), title, fill=sub, font=_font(12))
        x0 += comp.width * Z + 40
    path.parent.mkdir(parents=True, exist_ok=True)
    im.convert("RGB").save(path)
    print("preview", path, im.size)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--review", type=pathlib.Path)
    ap.add_argument("--preview", type=pathlib.Path)
    args = ap.parse_args()
    hats = [f() for _, f in HATS]
    new_hats = strip(hats)
    append_sheet(PACKS / "hats/hats.png", None, OLD_HATS, 24, hats)
    update_order(PACKS / "hats/hats.json", OLD_HATS, [n for n, _ in HATS], pretty=False)
    append_sheet(PACKS / "items/items.png", None, OLD_ITEMS, 16, [f() for _, f in TOYS], snap=True)
    update_order(PACKS / "items/items.json", OLD_ITEMS, [n for n, _ in TOYS], pretty=True)
    write_sheet("wear", "eyewear", EYEWEAR)
    write_sheet("wear", "neckwear", NECKWEAR)
    write_sheet("furniture", "furniture", FURNITURE)
    if args.preview:
        preview(args.preview)
    if args.review:
        args.review.mkdir(parents=True, exist_ok=True)
        review(new_hats, 8, 24, args.review / "hats_new.png")
        toys = strip([f() for _, f in TOYS])
        review(toys, 8, 16, args.review / "toys_new.png")
        eyes = strip([f() for _, f in EYEWEAR])
        review(eyes, 8, 32, args.review / "eyewear.png")
        neck = strip([f() for _, f in NECKWEAR])
        review(neck, 8, 32, args.review / "neckwear.png")
        furn = strip([f() for _, f in FURNITURE])
        review(furn, 6, 32, args.review / "furniture.png")
        for name, im in (("hats", new_hats), ("toys", toys)):
            print(name, "lone:", lone_pixels(im))


if __name__ == "__main__":
    main()

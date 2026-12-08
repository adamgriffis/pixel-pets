#!/usr/bin/env python3
"""Square TPU bumper for the M5Stack CoreS3 (pet device).

Default model "cores3": the full CoreS3 with its DinBase fitted. The DinBase
holds the 500 mAh battery, so it stays on; its four mounting ears are
pushed in. Model "lite": the CoreS3 Lite (built-in battery, magnetic back).

Measurements come from M5Stack's official models in M5_Hardware/Products/:
K128_CoreS3/Structures/CoreS3.stl and
K128-Lite_CoreS3-Lite/Structures/CoreS3-Lite.stl.

Device frame used below (same axes as M5Stack's model):
  x  left/right edge of the 54 mm square   (+x = speaker grille side)
  z  the other edge of the square           (+z = microSD side, -z = reset)
  y  thickness: screen glass at y=+11.2; back at y=-20.3 (CoreS3 with
     DinBase) or y=-5.3 (Lite)
In portrait use, +x (speaker, lanyard loop) is the TOP and -x
(USB-C, power button, Grove port) is the BOTTOM.

The STL is written with the back plate on the print bed (Z up = screen).

Usage:  python3 hardware/case/bumper.py [--model cores3|lite] [--out DIR]
                                         [--check M5STACK_MODEL.stl]
Needs:  pip install manifold3d numpy  (trimesh only for --check)
"""
import argparse
import os

import numpy as np
from manifold3d import CrossSection, JoinType, Manifold

# ---- device (from the M5Stack model) ------------------------------------
DEV_HALF = 27.0          # 54 x 54 mm
DEV_R = 5.3              # corner radius seen from the front
DEV_Y1 = 11.2            # glass
BACKS = {"cores3": -20.3, "lite": -5.3}   # back face of each model
DEV_Y0 = BACKS["cores3"]
GLASS_HALF = 25.5        # glass opening inside the frame rim

# ---- case parameters -----------------------------------------------------
FIT = 0.10               # clearance per side (TPU grips; print tolerance ~0.3)
WALL = 2.4               # side wall
BACK = 1.6               # back plate
LIP_H = 1.6              # lip height above the glass (face-down drops)
LIP_HALF = 25.3          # lip inner opening; covers only the frame rim
LIP_R = 3.8
BACK_WIN_HALF = 19.0     # back window: magnet still works, case flexes on
BACK_WIN_R = 6.0
CORNER_R = 4.5           # extra corner bumpers
CORNER_AT = 25.2
EDGE = 1.0               # chamfer on outer top and bottom edges
LOOP_W, LOOP_LEN, LOOP_T, LOOP_HOLE = 9.0, 7.5, 4.0, 3.6

MODEL = "cores3"
Y_BOT = DEV_Y0 - BACK
Y_TOP = DEV_Y1 + LIP_H
SEG = 96


def configure(model):
    global MODEL, DEV_Y0, Y_BOT
    MODEL, DEV_Y0 = model, BACKS[model]
    Y_BOT = DEV_Y0 - BACK


def rsq(half, r):
    """Rounded square cross-section, centred, in the x/z plane."""
    core = half - r
    return CrossSection.square([2 * core, 2 * core], center=True).offset(
        r, JoinType.Round, circular_segments=SEG)


def slab(section, y0, y1):
    """Extrude an x/z section between device-y values y0..y1."""
    return section.extrude(y1 - y0).translate([0, 0, y0])


def side_cut(side, a0, a1, y0, y1, r=1.2):
    """Through-hole in one side wall. side in {+x,-x,+z,-z}; a = the
    coordinate along that wall (z for x-walls, x for z-walls)."""
    w, h = a1 - a0, y1 - y0
    r = min(r, w / 2 - 0.01, h / 2 - 0.01)
    sec = CrossSection.square([w - 2 * r, h - 2 * r], center=True).offset(
        r, JoinType.Round, circular_segments=32)
    depth = 12.0
    m = sec.extrude(depth).translate([0, 0, -depth / 2])  # profile in X/Y, depth Z
    # orient: profile X -> along-wall axis, profile Y -> device y, Z -> normal
    ca, cy = (a0 + a1) / 2, (y0 + y1) / 2
    if side in ("+x", "-x"):
        # along = z (model Y), thickness = y (model Z), normal = x
        m = m.rotate([0, 90, 0])            # Z->X, X->-Z
        m = m.rotate([90, 0, 0])            # Y->Z, Z->-Y  (profile Y -> thickness)
        off = DEV_HALF + WALL / 2 if side == "+x" else -(DEV_HALF + WALL / 2)
        return m.translate([off, ca, cy])
    m = m.rotate([90, 0, 0])                # profile Y -> Z (thickness), Z -> -Y
    off = DEV_HALF + WALL / 2 if side == "+z" else -(DEV_HALF + WALL / 2)
    return m.translate([ca, off, cy])


def build():
    outer_half = DEV_HALF + FIT + WALL
    outer_r = DEV_R + FIT + WALL
    outer = rsq(outer_half, outer_r)
    inset = rsq(outer_half - EDGE, outer_r - EDGE)
    corners = [CrossSection.circle(CORNER_R, SEG).translate([sx * CORNER_AT, sz * CORNER_AT])
               for sx in (-1, 1) for sz in (-1, 1)]
    body = Manifold.batch_hull([
        slab(inset, Y_BOT, Y_BOT + 0.01),
        slab(outer, Y_BOT + EDGE, Y_TOP - EDGE),
        *[slab(c, Y_BOT + EDGE, Y_TOP - EDGE) for c in corners],
        slab(inset, Y_TOP - 0.01, Y_TOP),
    ])

    # lanyard loop: tab on the +x (top) wall, flush with the back
    end_x = outer_half + LOOP_LEN - LOOP_W / 2      # centre of the rounded end
    root_x = outer_half - 2.0                         # start inside the wall
    tab = CrossSection.square([end_x - root_x, LOOP_W], center=True).translate(
        [(end_x + root_x) / 2, 0])
    tab = CrossSection.batch_hull([
        tab, CrossSection.circle(LOOP_W / 2, SEG).translate([end_x, 0])])
    hole = CrossSection.circle(LOOP_HOLE / 2, SEG).translate([end_x, 0])
    body = body + slab(tab - hole, Y_BOT, Y_BOT + LOOP_T)

    # cavity: the device itself, plus clearance
    cav = slab(rsq(DEV_HALF + FIT, DEV_R + FIT), DEV_Y0 - FIT, DEV_Y1 + FIT)
    # front opening with a 45 degree lead-in under the lip (prints without support)
    lip = rsq(LIP_HALF, LIP_R)
    front = slab(lip, DEV_Y1, Y_TOP + 1)
    step = 0.9
    lead = Manifold.batch_hull([
        slab(rsq(DEV_HALF + FIT, DEV_R + FIT), DEV_Y1 + FIT - 0.01, DEV_Y1 + FIT),
        slab(rsq(DEV_HALF + FIT - step, DEV_R + FIT - step), DEV_Y1 + FIT + step - 0.01, DEV_Y1 + FIT + step)])
    back_win = slab(rsq(BACK_WIN_HALF, BACK_WIN_R), Y_BOT - 1, DEV_Y0 + 0.5)

    cuts = [
        # speaker grille, split by a 1.6 mm post so no bridge is over 13 mm
        side_cut("+x", -18.2, -5.6, 0.0, 6.4),
        side_cut("+x", -4.0, 8.4, 0.0, 6.4),
        side_cut("-x", -6.6, 6.6, -0.4, 6.5, 3.0),  # USB-C (room for a plug overmold)
        side_cut("-x", -17.4, -8.6, -2.6, 8.4, 2.5),  # power button
        side_cut("-x", 8.3, 19.7, -1.1, 5.3),     # Grove port
        side_cut("+z", -13.6, 0.4, 0.9, 5.6),     # microSD slot
        side_cut("+z", 9.9, 19.5, -0.1, 7.9, 2.5),  # side opening by the microSD slot
        side_cut("+z", 4.4, 8.6, -2.9, 5.0),      # mic / sensor holes
        side_cut("-z", -9.7, -2.3, -2.8, 4.0, 3.2),  # reset button
    ]
    if MODEL == "cores3":
        # the DinBase's DIN-rail latch stands 4 mm proud of the -z side
        cuts.append(side_cut("-z", -9.6, 9.6, -20.4, -16.2, 1.0))
    case = body - cav - front - lead - back_win
    for c in cuts:
        case = case - c
    return case


def to_print_frame(m):
    """Device frame (x, z, y) -> print frame with Z up, back plate at Z=0."""
    return m.translate([0, 0, -Y_BOT])


def save_stl(m, path):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3]
    t = np.asarray(mesh.tri_verts)
    with open(path, "wb") as f:
        f.write(f"CoreS3 square TPU bumper ({MODEL})".encode().ljust(80, b" "))
        f.write(np.uint32(len(t)).tobytes())
        for a, b, c in t:
            n = np.cross(v[b] - v[a], v[c] - v[a])
            n = n / (np.linalg.norm(n) or 1)
            f.write(np.array([*n, *v[a], *v[b], *v[c]], dtype="<f4").tobytes())
            f.write(b"\0\0")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", choices=sorted(BACKS), default="cores3")
    ap.add_argument("--out", default=os.path.dirname(os.path.abspath(__file__)))
    ap.add_argument("--check", help="M5Stack CoreS3-Lite.stl to test the fit against")
    a = ap.parse_args()
    configure(a.model)
    case = build()
    printed = to_print_frame(case)
    path = os.path.join(a.out, "bumper.stl" if a.model == "cores3" else f"bumper-{a.model}.stl")
    save_stl(printed, path)
    bb = printed.bounding_box()
    print(f"wrote {path}: {bb[3]-bb[0]:.1f} x {bb[4]-bb[1]:.1f} x {bb[5]-bb[2]:.1f} mm, "
          f"volume {case.volume()/1000:.1f} cm3 (~{case.volume()/1000*1.21:.0f} g TPU at 100% infill), "
          f"genus {case.genus()}")
    if a.check:
        import trimesh
        dev = trimesh.load(a.check)
        # keep the assembled unit at the origin; skip exploded copies and the
        # DinBase mounting ears (they slide in before the case goes on)
        parts = [p for p in dev.split(only_watertight=False)
                 if p.bounds[0][0] > -28 and p.bounds[1][0] < 28
                 and p.bounds[0][2] > -32 and p.bounds[1][2] < 30]
        # M5Stack model is (x, y, z); this script works in (x, z, y)
        for p in parts:
            v = np.asarray(p.vertices)[:, [0, 2, 1]]
            dm = Manifold.hull_points(v.tolist())
            ov = (dm ^ case).volume()
            print(f"  overlap with device part: {ov:.3f} mm3")


if __name__ == "__main__":
    main()

# Square TPU bumper for the CoreS3 Lite

![Bumper renders](preview.png)

`bumper.stl` is a soft bumper for the M5Stack **CoreS3 Lite** (54 × 54 × 16.5 mm).
It does not fit the full CoreS3, which has a different back.

| | |
|---|---|
| Outside size | 59.4 × 59.4 × 19.7 mm, plus a 7.5 mm lanyard loop |
| Material | TPU, 95A or softer (85A–90A feels more like silicone) |
| Weight | about 15 g solid; less at normal infill |
| Print | back plate on the bed, no supports, 100% infill or 4+ walls |

## What it covers

- Side walls are 2.4 mm. The corners have extra bumpers.
- A 1.6 mm lip stands above the glass, so a face-down drop lands on the lip.
- The lip covers only the frame rim, so the whole glass and the front camera stay clear.
- The back has a large window. The magnet still works, and the case is easier to stretch on.
- Open cutouts for USB-C (wide enough for a cable plug), the power button,
  the Grove port, the speaker grille, the microSD slot, the mic holes and the reset button.
- The lanyard loop is on the speaker edge. In portrait, that edge is the top,
  so USB-C, power and Grove sit on the bottom edge.
  The firmware's portrait rotation (`TARGET_PORTRAIT_ROTATION`) must match this.

## Rebuild or change it

```
pip install manifold3d numpy trimesh networkx
python3 hardware/case/bumper.py                     # writes bumper.stl
python3 hardware/case/bumper.py --check CoreS3-Lite.stl   # fit test against M5Stack's model
```

The numbers at the top of `bumper.py` set the fit, wall, lip and loop.
If the first print is loose, lower `FIT`. If it is too tight to stretch on, raise `FIT`
or reduce `LIP_HALF`.
Port positions come from M5Stack's model:
<https://github.com/m5stack/M5_Hardware/tree/master/Products/K128-Lite_CoreS3-Lite/Structures>

## Ordering

Upload `bumper.stl`, choose TPU, and order one before ordering the rest.
US services ship in about a week: JawsTec (MJF TPU) or Protolabs Network (FDM TPU).
JLC3DP is cheaper but ships from China.

# Square TPU bumper for the CoreS3

![Bumper renders](preview.png)

`bumper.stl` is a soft bumper for the full M5Stack **CoreS3** with its **DinBase** fitted
(54 × 54 × 31.5 mm). The DinBase holds the 500 mAh battery, so it must stay on.
Push its four mounting ears in before you fit the case.

`bumper-lite.stl` is the same bumper for the CoreS3 Lite (54 × 54 × 16.5 mm).
The two are not interchangeable.

| | |
|---|---|
| Outside size | 59.4 × 59.4 × 34.7 mm (Lite: 19.7 mm thick), plus a 7.5 mm lanyard loop |
| Material | TPU, 95A or softer (85A–90A feels more like silicone) |
| Weight | about 26 g solid (Lite: 15 g); less at normal infill |
| Print | back plate on the bed, no supports, 100% infill or 4+ walls |

## What it covers

- Side walls are 2.4 mm. The corners have extra bumpers.
- A 1.6 mm lip stands above the glass, so a face-down drop lands on the lip.
- The lip covers only the frame rim, so the whole glass and the front camera stay clear.
- The back has a large window, so the case is easier to stretch on (and the Lite's magnet still works).
- On the CoreS3, a slot lets the DinBase's DIN-rail latch through. The DinBase's power terminals stay covered.
- Open cutouts for USB-C (wide enough for a cable plug), the power button,
  the Grove port, the speaker grille (split by a post), the microSD slot, the mic holes and the reset button.
- The lanyard loop is on the speaker edge. In portrait, that edge is the top,
  so USB-C, power and Grove sit on the bottom edge.
  The firmware's portrait rotation (`TARGET_PORTRAIT_ROTATION`) must match this.

## Print settings (send these to the printer)

- Material: TPU 95A (FDM). 85A-90A also works and feels softer.
- Infill 100%, or the highest offered. Layer height 0.2 mm (0.16 mm if free).
- Orientation: back plate on the bed, screen opening up. No supports.
  The lip has a 45 degree lead-in and the longest bridge (over the speaker slots) is 13 mm.
- Quantity: one test print first, then one purple and one orange.

## Rebuild or change it

```
pip install manifold3d numpy trimesh networkx
python3 hardware/case/bumper.py                              # CoreS3 + DinBase -> bumper.stl
python3 hardware/case/bumper.py --check CoreS3.stl           # fit test against M5Stack's model
python3 hardware/case/bumper.py --model lite                 # CoreS3 Lite -> bumper-lite.stl
```

The numbers at the top of `bumper.py` set the fit, wall, lip and loop.
If the first print is loose, lower `FIT`. If it is too tight to stretch on, raise `FIT`
or reduce `LIP_HALF`.
Port positions come from M5Stack's models:
<https://github.com/m5stack/M5_Hardware/tree/master/Products/K128_CoreS3/Structures> and
<https://github.com/m5stack/M5_Hardware/tree/master/Products/K128-Lite_CoreS3-Lite/Structures>

## Ordering

Upload `bumper.stl`, choose TPU, and order one before ordering the rest.
US services ship in about a week: JawsTec (MJF TPU) or Protolabs Network (FDM TPU).
JLC3DP is cheaper but ships from China.

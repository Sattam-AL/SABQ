# Helmet tag case (يُركّب على الخوذة الموجودة)

![preview](helmet_tag_preview.png)

The team already has the helmet — only this case is printed. Outer size **85 × 60 × 40 mm**, PLA/PETG, 0.2 mm layers, 20 % infill, no supports (print the body open side up, the lid flat side down).

| Opening | Wall | For |
|---|---|---|
| 11 × 5 mm slot | left | USB-C of the TP4056 (charging) |
| 12 × 8 mm slot | right | micro-USB of the ESP32 (programming) |
| 14 × 7 mm slot | front | on/off slide switch |
| Ø5.2 mm hole | lid | RGB / status LED |
| Ø2 mm grille (Ø24) | lid | 8 Ω speaker |

Inside: ESP32 on 4 M2 standoffs; LiPo 1000 mAh, TP4056, MT3608, DFPlayer Mini, MPU6050 and the vibration motor on the floor with double-sided tape (glue the MPU6050 flat so fall detection is reliable).

**Mounting:** two loops underneath take a **25 mm velcro strap** that goes around the helmet shell; or stick it with 3M VHB tape. Don't drill the helmet.

Sizes are estimates — measure your boards and run a quick test print first. `tag_case.py` regenerates the STLs (`python3 tag_case.py <outdir>`, needs trimesh + manifold3d).

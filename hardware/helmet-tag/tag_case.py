"""SABQ helmet tag enclosure: body + lid (mm). Fits ESP32 DevKit 55x28, 753060 LiPo, TP4056, MT3608, DFPlayer, small speaker, MPU6050, vibration motor."""
import sys, numpy as np, trimesh
from trimesh.creation import box, cylinder
OUT = sys.argv[1]
def B(sx, sy, sz, x=0, y=0, z=0):
    m = box(extents=(sx, sy, sz)); m.apply_translation((x+sx/2, y+sy/2, z+sz/2)); return m
def C(r, h, x, y, z=0, axis="z", s=40):
    m = cylinder(radius=r, height=h, sections=s)
    if axis == "y": m.apply_transform(trimesh.transformations.rotation_matrix(np.pi/2, [1, 0, 0]))
    if axis == "x": m.apply_transform(trimesh.transformations.rotation_matrix(np.pi/2, [0, 1, 0]))
    m.apply_translation((x, y, z)); return m
U = lambda ms: trimesh.boolean.union(ms, engine="manifold")
D = lambda a, bs: trimesh.boolean.difference([a] + bs, engine="manifold")

L, W, H, T = 85, 60, 34, 2.0          # outer size, wall
# ---- body
body = D(B(L, W, H), [B(L-2*T, W-2*T, H, T, T, T)])
cuts = [
    B(T+2, 11, 5, -1, 8, 6),           # USB-C (TP4056 charging), left wall
    B(T+2, 12, 8, L-T-1, 24, 14),      # micro-USB (ESP32 programming), right wall
    B(14, T+2, 7, 30, -1, 20),         # slide switch, front wall
]
body = D(body, cuts)
# strap loops under the bottom (25 mm velcro strap, runs along X around the helmet)
loops = []
for x0 in (6, L-16):
    blk = B(10, 34, 6, x0, (W-34)/2, -6)
    loops.append(D(blk, [B(12, 27, 3.2, x0-1, (W-27)/2, -4.6)]))
body = U([body] + loops)
# standoffs for the ESP32 board (M2 holes)
for (sx, sy) in [(14, 10), (14, 36), (64, 10), (64, 36)]:
    body = U([body, D(C(2.6, 4, sx, sy, T+2), [C(0.9, 5, sx, sy, T+2.5)])])
# ---- lid (sits on top, 3 mm lip inside)
lid = U([B(L, W, 2), B(L-2*T-0.4, W-2*T-0.4, 3, T+0.2, T+0.2, -3)])
lid = D(lid, [B(L-2*T-4.4, W-2*T-4.4, 3.2, T+2.2, T+2.2, -3.1)])     # hollow lip
holes = [C(2.6, 10, 18, W/2, -4)]                                     # RGB LED window
for i in range(-2, 3):                                                # speaker grille Ø24
    for j in range(-2, 3):
        if i*i + j*j <= 5: holes.append(C(1.0, 10, 58 + i*4.5, W/2 + j*4.5, -4))
lid = D(lid, holes)
lid.apply_translation((0, 0, 0))
body.export(f"{OUT}/helmet_tag_body.stl"); lid.export(f"{OUT}/helmet_tag_lid.stl")
for n, m in [("body", body), ("lid", lid)]:
    print(n, m.is_watertight, np.round(m.extents, 1), round(m.volume/1000, 1), "cm3")

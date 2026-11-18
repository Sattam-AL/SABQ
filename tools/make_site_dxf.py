"""Sample construction-site plan (DXF R2010) drawn like a real AutoCAD site/ground-floor plan.
Zones are closed polylines/circles on layers ZONE_A / ZONE_B / ZONE_C -> zone ids Z-A / Z-B / Z-C on the website.
Use your own AutoCAD plan: draw each zone boundary on a layer named ZONE_<letter>, then Save As DXF.
Units: metres. Site 80 x 50 m, building B1 (G+3) 30 x 20 m."""
import math
import sys

import ezdxf

out = sys.argv[1] if len(sys.argv) > 1 else "site_plan.dxf"
doc = ezdxf.new("R2010", setup=True)
doc.units = ezdxf.units.M
msp = doc.modelspace()
LAYERS = [("SITE_BOUNDARY", 8), ("ROAD", 252), ("FACILITY", 5), ("WALL", 7), ("COLUMN", 7), ("GRID", 9),
          ("DOOR", 4), ("STAIR", 6), ("DIM", 140), ("FURN", 250), ("CRANE", 30), ("SCAFFOLD", 2),
          ("ZONE_A", 3), ("ZONE_B", 2), ("ZONE_C", 1), ("STATION", 4), ("TEXT", 7), ("TITLE", 7)]
for name, color in LAYERS:
    doc.layers.add(name, color=color)


def pl(pts, layer, close=False):
    msp.add_lwpolyline(pts, close=close, dxfattribs={"layer": layer})


def rect(x, y, w, h, layer):
    pl([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], layer, close=True)


def line(x1, y1, x2, y2, layer):
    msp.add_line((x1, y1), (x2, y2), dxfattribs={"layer": layer})


def dashed(x1, y1, x2, y2, layer, dash=1.2, gap=0.8):
    L = math.hypot(x2 - x1, y2 - y1)
    ux, uy = (x2 - x1) / L, (y2 - y1) / L
    t = 0
    while t < L:
        e = min(t + dash, L)
        line(x1 + ux * t, y1 + uy * t, x1 + ux * e, y1 + uy * e, layer)
        t = e + gap


def text(t, x, y, h=1.0, layer="TEXT"):
    msp.add_text(t, height=h, dxfattribs={"layer": layer}).set_placement((x, y))


def circle(x, y, r, layer):
    msp.add_circle((x, y), r, dxfattribs={"layer": layer})


def arc(x, y, r, a0, a1, layer):
    msp.add_arc((x, y), r, a0, a1, dxfattribs={"layer": layer})


def door(x, y, w, angle0, layer="DOOR"):
    """door leaf + 90 deg swing, hinge at (x, y), leaf pointing at angle0 (deg)"""
    a = math.radians(angle0)
    line(x, y, x + w * math.cos(a), y + w * math.sin(a), layer)
    arc(x, y, w, angle0 - 90, angle0, layer)


# ----------------------------------------------------------- site, road, fence
rect(0, 0, 80, 50, "SITE_BOUNDARY")
for x in range(0, 81, 4):                                   # fence posts
    rect(x - 0.2, 49.8, 0.4, 0.4, "SITE_BOUNDARY")
rect(0, 0, 80, 6, "ROAD")
dashed(0, 3, 80, 3, "ROAD", 2.5, 1.5)
text("ACCESS ROAD", 33, 3.8, 1.3)
for x in range(4, 30, 3):                                    # parking bays
    line(x, 6, x, 10.5, "ROAD")
text("PARKING", 10, 8, 0.8)
rect(70, 6, 10, 6, "FACILITY")                               # gate + swing
door(70.5, 6, 4.5, 90, "FACILITY"); door(79.5, 6, 4.5, 90, "FACILITY")
text("GATE", 73.6, 10.3, 0.9)

# site office (with rooms) and toilets
rect(62, 38, 14, 8, "FACILITY"); line(69, 38, 69, 46, "FACILITY"); line(62, 42, 69, 42, "FACILITY")
door(65, 38, 1.0, 90); door(72, 38, 1.0, 90)
rect(70, 43, 4, 2, "FURN"); rect(63, 43, 3, 1.5, "FURN"); rect(63, 39, 3, 1.5, "FURN")
text("SITE OFFICE", 70.2, 40, 0.8); text("MEETING", 63, 44.9, 0.6); text("HSE", 63, 41, 0.6)
rect(56, 42, 4, 4, "FACILITY"); line(58, 42, 58, 46, "FACILITY"); text("WC", 56.5, 44.6, 0.7)
# assembly point
circle(52, 44, 1.6, "FACILITY"); line(50.9, 42.9, 53.1, 45.1, "FACILITY"); line(50.9, 45.1, 53.1, 42.9, "FACILITY")
text("ASSEMBLY POINT", 48.8, 41, 0.6)

# material store: rebar racks + cement + formwork laydown
rect(4, 38, 14, 8, "FACILITY")
for yy in (39.5, 41, 42.5):
    line(5, yy, 12, yy, "FURN")
rect(13, 39, 4, 3, "FURN"); text("CEMENT", 13.3, 40.2, 0.5)
text("REBAR RACKS", 5.2, 43.6, 0.6); text("MATERIAL STORE", 5, 46.4, 0.8)
rect(20, 38, 10, 8, "FACILITY")
for xx in range(21, 30, 2):
    rect(xx, 39, 1.2, 6, "FURN")
text("FORMWORK LAYDOWN", 20.2, 46.4, 0.7)
circle(35, 42, 2.2, "FURN"); circle(35, 42, 1.2, "FURN"); text("MIXER", 33.6, 38.9, 0.6)

# ----------------------------------------------------------- building B1 (G+3), 30 x 20 m
BX, BY, BW, BH = 10, 12, 30, 20
T = 0.25                                                       # wall thickness
rect(BX, BY, BW, BH, "WALL"); rect(BX + T, BY + T, BW - 2 * T, BH - 2 * T, "WALL")
xs = [BX + i * 6 for i in range(6)]                            # axes A..F every 6 m
ys = [BY + j * 5 for j in range(5)]                            # axes 1..5 every 5 m
for i, gx in enumerate(xs):
    dashed(gx, BY - 3, gx, BY + BH + 1.5, "GRID", 1.0, 0.5)
    circle(gx, BY + BH + 2.4, 0.9, "GRID"); text("ABCDEF"[i], gx - 0.32, BY + BH + 2.05, 0.8, "GRID")
for j, gy in enumerate(ys):
    dashed(BX - 3, gy, BX + BW + 2, gy, "GRID", 1.0, 0.5)
    circle(BX - 4.1, gy, 0.9, "GRID"); text(str(j + 1), BX - 4.38, gy - 0.38, 0.8, "GRID")
for gx in xs:                                                  # 60 x 60 cm columns
    for gy in ys:
        rect(gx - 0.3, gy - 0.3, 0.6, 0.6, "COLUMN")
        line(gx - 0.3, gy - 0.3, gx + 0.3, gy + 0.3, "COLUMN"); line(gx - 0.3, gy + 0.3, gx + 0.3, gy - 0.3, "COLUMN")
# internal walls / corridor
line(BX, 22.2, BX + BW, 22.2, "WALL"); line(BX, 21.8, BX + BW, 21.8, "WALL")
for x in (16, 22, 34):
    line(x, BY, x, 21.8, "WALL"); line(x, 22.2, x, BY + BH, "WALL")
# stair core (between C-D, 3-4) and lift
SX, SY = 22, 22.2
rect(SX, SY, 6, 4.8, "STAIR"); line(SX + 3, SY, SX + 3, SY + 3.6, "STAIR")
for k in range(1, 12):
    line(SX, SY + k * 0.3, SX + 3, SY + k * 0.3, "STAIR"); line(SX + 3, SY + k * 0.3, SX + 6, SY + k * 0.3, "STAIR")
line(SX + 1.5, SY + 0.4, SX + 1.5, SY + 3.2, "STAIR"); line(SX + 1.5, SY + 3.2, SX + 1.2, SY + 2.8, "STAIR")
line(SX + 1.5, SY + 3.2, SX + 1.8, SY + 2.8, "STAIR"); text("UP", SX + 0.4, SY + 3.9, 0.6, "STAIR")
rect(28.3, 22.5, 2.6, 2.6, "STAIR"); line(28.3, 22.5, 30.9, 25.1, "STAIR"); line(28.3, 25.1, 30.9, 22.5, "STAIR")
text("LIFT", 28.8, 25.5, 0.6, "STAIR")
# doors and windows
for x in (12.5, 18.5, 30.5, 36.5):
    door(x, 21.8, 0.9, 270); door(x, 22.2, 0.9, 90)
for x in range(12, 40, 3):                                       # window marks on north/south walls
    line(x, BY, x + 1.6, BY, "DOOR"); line(x, BY + T, x + 1.6, BY + T, "DOOR")
    line(x, BY + BH, x + 1.6, BY + BH, "DOOR"); line(x, BY + BH - T, x + 1.6, BY + BH - T, "DOOR")
door(BX + BW - 0.1, 22.2, 1.4, 180)                              # main entrance (east)
for (x, y, n) in [(11.2, 17, "FLAT 101"), (17.2, 17, "FLAT 102"), (35.2, 17, "FLAT 103"), (11.2, 27, "FLAT 104"),
                  (17.2, 27, "FLAT 105"), (34.5, 27, "FLAT 106"), (23.2, 16.5, "LOBBY"), (12, 22.6, "CORRIDOR")]:
    text(n, x, y, 0.7)
text("BUILDING B1 (G+3) - GROUND FLOOR PLAN", 10, 35.9, 1.0)
# dimension strings (south side)
dy = BY - 2.2
line(BX, dy, BX + BW, dy, "DIM")
for gx in xs:
    line(gx, dy - 0.5, gx, dy + 0.5, "DIM"); line(gx - 0.35, dy - 0.35, gx + 0.35, dy + 0.35, "DIM")
for i in range(5):
    text("6000", xs[i] + 2.1, dy + 0.35, 0.6, "DIM")
text("30000", BX + 13.2, dy - 1.4, 0.7, "DIM")
dx = BX - 2.2                                                    # west dimension
line(dx, BY, dx, BY + BH, "DIM")
for gy in ys:
    line(dx - 0.5, gy, dx + 0.5, gy, "DIM"); line(dx - 0.35, gy - 0.35, dx + 0.35, gy + 0.35, "DIM")

# ----------------------------------------------------------- zones (live risk overlay)
rect(9, 11, 32, 22, "ZONE_A"); text("Z-A", 11, 29.5, 1.6, "ZONE_A")
rect(41, 12, 5, 20, "ZONE_B"); text("Z-B", 41.6, 21, 1.6, "ZONE_B")
for yy in range(12, 33, 2):                                       # scaffold bays, standards, ties
    line(41, yy, 46, yy, "SCAFFOLD")
    circle(41.5, yy, 0.15, "SCAFFOLD"); circle(45.5, yy, 0.15, "SCAFFOLD")
line(41.5, 12, 41.5, 32, "SCAFFOLD"); line(45.5, 12, 45.5, 32, "SCAFFOLD")
for yy in range(13, 32, 4):
    line(41.5, yy, 45.5, yy + 2, "SCAFFOLD")
text("SCAFFOLD", 46.6, 21, 0.9); text("TIE @ 4m", 46.6, 19.6, 0.6)
# tower crane: base, mast, jib, counter-jib, hook, swing radius
CX, CY = 58, 24
circle(CX, CY, 14, "ZONE_C"); rect(56.5, 22.5, 3, 3, "ZONE_C")
line(56.5, 22.5, 59.5, 25.5, "CRANE"); line(56.5, 25.5, 59.5, 22.5, "CRANE")
for k in range(0, 13):                                            # lattice jib to the west
    x0 = CX - 1.5 - k
    line(x0, CY - 0.5, x0 - 1, CY - 0.5, "CRANE"); line(x0, CY + 0.5, x0 - 1, CY + 0.5, "CRANE")
    line(x0, CY - 0.5, x0 - 1, CY + 0.5, "CRANE")
rect(CX + 1.5, CY - 0.6, 4.5, 1.2, "CRANE"); rect(CX + 4.5, CY - 1, 1.5, 2, "CRANE")
circle(CX - 10, CY, 0.4, "CRANE"); line(CX - 10, CY - 0.4, CX - 10, CY - 1.6, "CRANE")
arc(CX, CY, 9, 150, 210, "DIM")
text("Z-C", 55.5, 27, 1.6, "ZONE_C"); text("TOWER CRANE R=14m  SWL 6t", 49, 9.5, 0.9)

# station
circle(47.5, 9, 0.8, "STATION"); circle(47.5, 9, 0.3, "STATION"); text("SABQ STATION", 45, 6.8, 0.9, "STATION")

# ----------------------------------------------------------- north arrow, scale bar, title block
pl([(4, 30), (5, 34), (6, 30), (5, 31), (4, 30)], "TITLE", close=True); text("N", 4.6, 34.6, 1.0, "TITLE")
for k in range(5):
    rect(2 + k * 2, 13.5, 2, 0.5, "TITLE")
text("0     5     10 m", 2, 14.4, 0.6, "TITLE")
rect(54, 46.2, 24, 3.4, "TITLE"); line(54, 47.8, 78, 47.8, "TITLE"); line(68, 46.2, 68, 49.6, "TITLE")
text("SABQ - SITE LAYOUT  DWG S-001", 54.4, 48.4, 0.6, "TITLE"); text("SCALE 1:200   REV C", 54.4, 46.7, 0.55, "TITLE")
text("IECE 2026", 68.6, 48.4, 0.6, "TITLE"); text("AL-YAMAMAH", 68.6, 46.7, 0.55, "TITLE")

doc.saveas(out)
print("saved", out)

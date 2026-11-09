"""Sample construction-site plan (DXF R2010) like an AutoCAD export.
Zones are closed polylines/circles on layers ZONE_A / ZONE_B / ZONE_C -> zone ids Z-A / Z-B / Z-C on the website.
Use your own AutoCAD plan: draw each zone boundary on a layer named ZONE_<letter>, then Save As DXF."""
import ezdxf, sys, json
out = sys.argv[1] if len(sys.argv) > 1 else "site_plan.dxf"
doc = ezdxf.new("R2010", setup=True); doc.units = ezdxf.units.M
msp = doc.modelspace()
for name, color in [("SITE_BOUNDARY", 8), ("BUILDING", 7), ("GRID", 9), ("ROAD", 252), ("FACILITY", 5),
                    ("ZONE_A", 3), ("ZONE_B", 2), ("ZONE_C", 1), ("STATION", 4), ("TEXT", 7)]:
    doc.layers.add(name, color=color)
def rect(x, y, w, h, layer):
    msp.add_lwpolyline([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], close=True, dxfattribs={"layer": layer})
def text(t, x, y, h=1.2, layer="TEXT"):
    msp.add_text(t, height=h, dxfattribs={"layer": layer}).set_placement((x, y))
# site 80 x 50 m
rect(0, 0, 80, 50, "SITE_BOUNDARY")
rect(0, 0, 80, 6, "ROAD"); text("ACCESS ROAD", 32, 2.2, 1.4)
rect(70, 6, 10, 6, "FACILITY"); text("GATE", 72.5, 8.3, 1.0)
rect(62, 38, 14, 8, "FACILITY"); text("SITE OFFICE", 63.5, 41.5, 1.1)
rect(4, 38, 14, 8, "FACILITY"); text("MATERIAL STORE", 4.8, 41.5, 1.0)
# building under construction (zone A, ground works / finishing)
rect(10, 12, 30, 20, "BUILDING")
for gx in range(10, 41, 6):
    msp.add_line((gx, 12), (gx, 32), dxfattribs={"layer": "GRID"})
for gy in range(12, 33, 5):
    msp.add_line((10, gy), (40, gy), dxfattribs={"layer": "GRID"})
for gx in range(10, 41, 6):
    for gy in range(12, 33, 5):
        rect(gx - 0.3, gy - 0.3, 0.6, 0.6, "BUILDING")
text("BUILDING B1 (G+3)", 17, 33.2, 1.3)
rect(9, 11, 32, 22, "ZONE_A"); text("Z-A", 11, 29.5, 1.6, "ZONE_A")
# scaffold strip along east face (zone B, work at height)
rect(41, 12, 5, 20, "ZONE_B"); text("Z-B", 41.6, 21, 1.6, "ZONE_B")
for yy in range(12, 33, 2):
    msp.add_line((41, yy), (46, yy), dxfattribs={"layer": "ZONE_B"})
text("SCAFFOLD", 46.6, 21, 1.0)
# tower crane (zone C, heavy machinery) with 14 m swing radius
msp.add_circle((58, 24), 14, dxfattribs={"layer": "ZONE_C"})
rect(56.5, 22.5, 3, 3, "ZONE_C"); text("Z-C", 55.5, 27, 1.6, "ZONE_C"); text("TOWER CRANE R=14m", 51, 9.5, 1.0)
# station location
msp.add_circle((47.5, 9), 0.8, dxfattribs={"layer": "STATION"}); text("SABQ STATION", 45, 6.8, 0.9, "STATION")
doc.saveas(out)
print("saved", out)

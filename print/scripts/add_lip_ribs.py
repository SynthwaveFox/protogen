#!/usr/bin/env python3
"""
add_lip_ribs.py: anchors the outer skin of BASE_1_3_P3 so it can't lift off its supports.

As printed (U wall standing on the bed), the outer skin starts in mid-air (around Z 22) as a
strip floating outside the thin inner wall, and only joins the rest of the part higher up.
Until then it sits on supports, which by design barely stick to it, so as it cools and
shrinks its ends (the corners of the U) peel up.

This adds thin breakaway ribs from the inner wall out to the underside of that skin, every
RIB_STEP mm all the way around the U. Each rib finds the height of the skin above it, then
rises to it at 45 degrees, so it prints without support. Because the ribs are part of the
model they really hold the skin down. Clip them out of the fur slot after printing.
"""
import numpy as np, trimesh, sys
from shapely.geometry import LineString, Point
from shapely.ops import unary_union
sys.path.insert(0, "../v4")
from fix_base_overhang import to_print_pose, section

SRC, OUT = "../v3/BASE_1_3_P3.stl", "BASE_1_3_P3_ribbed.stl"
DZ       = 0.2
Z_WALL   = 14.0      # a height where only the inner wall exists (used to place the ribs)
Z_SCAN   = (3.0, 40.0)
RIB_LEN  = 12.0      # how far out from the wall a rib may reach (mm)
RIB_T    = 1.0       # rib thickness (mm)
RIB_STEP = 12.0      # spacing around the U (mm)
Y_MIN    = 20.0      # only the U wall (print orientation)
U_CENTER = np.array([0.0, 60.0])   # roughly the middle of the U

src = trimesh.load(SRC)
m, T = to_print_pose(src)
shift = -src.copy().apply_transform(T).bounds[0][2]

zs = np.round(np.arange(Z_SCAN[0], Z_SCAN[1], DZ), 3)
secs = {z: section(m, z + DZ / 2) for z in zs}           # each layer, sampled at its middle
wall = secs[zs[np.argmin(abs(zs - Z_WALL))]]

ribs = []                                                 # (strip polygon, skin bottom z)
for g in (wall.geoms if hasattr(wall, "geoms") else [wall]):
    ring = g.exterior
    for s in np.arange(0, ring.length, RIB_STEP):
        p = np.array(ring.interpolate(s).coords[0])
        if p[1] < Y_MIN: continue
        a = np.array(ring.interpolate(s - 1).coords[0]); b = np.array(ring.interpolate(s + 1).coords[0])
        t = (b - a) / np.linalg.norm(b - a); n = np.array([t[1], -t[0]])
        for sign in (1, -1):
            if np.dot(sign * n, p - U_CENTER) <= 0: continue       # ribs only point outward, away from the U's middle
            if g.contains(Point(p + sign * n * 0.8)): continue     # this way goes into the wall
            strip = LineString([p - sign * n * 0.5, p + sign * n * RIB_LEN]).buffer(RIB_T / 2, cap_style=2)
            out = strip.difference(g.buffer(0.6))                  # the strip's part beyond the wall
            # first height where new material appears out here with nothing right below it
            # (the skin starting in mid-air), not the wall itself leaning outward
            zb = next((z for i, z in enumerate(zs[2:], 2)
                       if secs[z].intersection(out).difference(secs[zs[i - 2]].buffer(0.4)).area > 0.3), None)
            if zb is None or zb < 16: continue                      # nothing hanging out above here
            ribs.append((strip, zb, g))
            break
print("ribs:", len(ribs))

pieces = []
for strip, zb, g in ribs:
    zprev = zs[max(0, list(zs).index(zb) - 2)]
    hang = secs[zb].intersection(strip).difference(g.buffer(0.6)).difference(secs[zprev].buffer(0.4))   # underside of the skin
    if hang.area > RIB_LEN * RIB_T: continue                        # not a skin edge: something else, skip it
    zone = unary_union([hang, g.intersection(strip)]).convex_hull.intersection(strip)
    hull = unary_union(hang).convex_hull
    pts = np.array(hull.exterior.coords) if hasattr(hull, "exterior") else np.array(hull.coords)
    run = max(g.distance(Point(c)) for c in pts)                    # wall to the skin's far edge
    z0 = zb - run - 0.4                                             # 45 degrees: as tall as it is long
    for z in zs:
        if z < z0 or z > zb: continue
        lay = secs[z].buffer(max(0.0, z + DZ - z0), join_style=2).intersection(zone)
        lay = lay.buffer(-0.05).buffer(0.05)
        for q in (lay.geoms if hasattr(lay, "geoms") else [lay]):
            if q.is_empty or q.area < 0.05: continue
            pr = trimesh.creation.extrude_polygon(q, DZ + 0.04)
            pr.apply_translation([0, 0, z - 0.02])
            pieces.append(pr)
print("rib slices:", len(pieces))
res = trimesh.boolean.union([m] + pieces, engine="manifold")
res = max(res.split(only_watertight=False), key=lambda b: len(b.faces))
res.apply_translation([0, 0, -shift]); res.apply_transform(np.linalg.inv(T))
print("watertight:", res.is_watertight, "added cm3:", round((res.volume - src.volume) / 1000, 2))
res.export(OUT)

#!/usr/bin/env python3
"""
fix_base_overhang.py: makes the fur-tuck lip on BASE_1_3_P3 print without supports.

The lip that the fur tucks under sticks straight out, so the slicer puts supports under
it, and they jam into the fur slot. This fills the underside of the lip with a 45 degree
slope (layer by layer, each layer may only stick out 1 layer height past the one below),
so it supports itself. The fur slot itself is left open.

Only the U-shaped wall (not the ear rings) is changed, between Z_LO and Z_HI in print
orientation (the orientation the slicer chose: U wall standing on the bed).
"""
import numpy as np, trimesh
from shapely.geometry import box, Polygon, MultiPolygon
from shapely.ops import unary_union

SRC, OUT = "../v3/BASE_1_3_P3.stl", "BASE_1_3_P3_nosupport.stl"
DZ = 0.2
Z_LO, Z_HI = 6.0, 34.0         # band that gets fixed (print height, mm)
Y_MIN = 20.0                   # only the U wall: y above this (print orientation)

def to_print_pose(m):
    T, p = trimesh.poses.compute_stable_poses(m, n_samples=1)
    m = m.copy(); m.apply_transform(T[0]); m.apply_translation([0, 0, -m.bounds[0][2]])
    return m, T[0]

def _section(m, z):
    s = m.section([0, 0, 1], [0, 0, z])
    if s is None: return Polygon()
    p2, to3 = s.to_2D(to_2D=np.eye(4))
    return unary_union([p.buffer(0) for p in p2.polygons_full])

def section(m, z):
    # Slicing right at a nearly flat face can glitch and fill in a loop that isn't solid,
    # so keep only what two slightly different cuts agree on.
    return _section(m, z - 0.031).intersection(_section(m, z + 0.029))

if __name__ == "__main__":
    src = trimesh.load(SRC)
    m, T = to_print_pose(src)
    clip = box(-500, Y_MIN, 500, 500)
    zs = np.arange(Z_HI, Z_LO, -DZ)
    above = section(m, Z_HI + DZ / 2)
    adds = []
    for z in zs:
        cur = section(m, z - DZ / 2)
        allowed = above.buffer(-DZ, join_style=2)          # 45 degrees: 1 layer in, per layer down
        add = allowed.difference(cur).intersection(clip)
        add = add.buffer(-0.05).buffer(0.05)               # drop slivers
        if not add.is_empty:
            geoms = add.geoms if hasattr(add, "geoms") else [add]
            for g in geoms:
                if g.area < 0.05: continue
                pr = trimesh.creation.extrude_polygon(g, DZ + 0.02)
                pr.apply_translation([0, 0, z - DZ - 0.01])
                adds.append(pr)
        above = unary_union([cur, add]) if not add.is_empty else cur
    print("filler pieces:", len(adds))
    out = trimesh.boolean.union([m] + adds, engine="manifold")
    out = max(out.split(only_watertight=False), key=lambda b: len(b.faces))
    out.apply_translation([0, 0, 0])
    # back to the original file orientation so it lines up with everything else
    out.apply_translation([0, 0, 0])
    inv = np.linalg.inv(T)
    lift = src.copy(); lift.apply_transform(T); dzlift = lift.bounds[0][2]
    out.apply_translation([0, 0, dzlift]); out.apply_transform(inv)
    out.export(OUT)
    print("wrote", OUT, out.is_watertight, round(out.volume - src.volume, 1), "mm3 added")

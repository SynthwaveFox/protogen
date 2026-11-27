#!/usr/bin/env python3
"""
make_p3_base_and_visor.py: companion to make_p3_frame.py.

1. Head base (BASE_1_3.stl, plus its two halves BASE_1_2.stl / BASE_1_2_1.stl):
   - adds a boss on each side behind the panel's rear top corner, with a heat-set
     insert hole, for the frame's new upper rear tab (mount point H5)
   - opens the two original lower mount holes (H3, H4) up to heat-set insert size

2. Visor buck (MASTER.stl): adds a smooth bulge wherever a panel comes within
   VISOR_CLEARANCE of the visor, so the vacuum-formed visor clears the panels.

Requirements:  pip install trimesh manifold3d numpy scipy
Usage:         python3 make_p3_base_and_visor.py   (run in the folder with the MK5 STLs)
Outputs:       BASE_1_3_P3.stl, BASE_1_2_P3.stl, BASE_1_2_1_P3.stl, MASTER_P3.stl
"""
import importlib.util
import numpy as np
import trimesh

# ======================= SETTINGS (mm) =======================
INSERT_HOLE_D   = 4.0    # hole for M3 heat-set inserts (about 0.5 mm under the insert's outer diameter)
INSERT_DEPTH    = 8.5    # how deep the insert holes go
VISOR_CLEARANCE = 1.0    # minimum gap between panel face and visor buck (the visor forms over the buck)
# =============================================================

spec = importlib.util.spec_from_file_location("frame", "make_p3_frame.py")
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
T = g.local_to_world()


def placed(m):
    m = m.copy()
    m.apply_transform(T)
    return m


def both_sides(m):
    return [m, g.mirror_x(m)]


def to_world(a, b, w):
    p = np.c_[np.atleast_1d(a), np.atleast_1d(b), np.atleast_1d(w), np.ones(np.size(a))]
    return (p @ T.T)[:, :3]


def clean_export(m, name):
    """export, reload, and keep the main body (drops zero-volume slivers left by the cuts)"""
    m.export(name)
    m = trimesh.load(name)
    m = max(m.split(only_watertight=False), key=lambda k: len(k.faces))
    m.export(name)
    return m


# ------------------------------------------------------------------ base
def make_base():
    base = trimesh.load("BASE_1_3.stl")
    h5a, h5b = g.H5
    tab_face = g.H5_TAB_W[1]                       # w = -9

    # boss behind the panel's rear top corner; it fuses into the base's front lip (w >= -4)
    boss = placed(g.box(h5a - 4.5, h5a + 5.0, h5b - 8.0, h5b + 8.0, tab_face, -2.0))
    holes = [placed(g.cyl(h5a, h5b, tab_face - 1, tab_face + INSERT_DEPTH, INSERT_HOLE_D / 2))]
    # original lower holes: insert from the frame side of the ear ring
    for (ha, hb) in (g.H3, g.H4):
        holes.append(placed(g.cyl(ha, hb, 1.0, 1.0 + INSERT_DEPTH, INSERT_HOLE_D / 2)))

    adds = both_sides(boss)
    cuts = [m for h in holes for m in both_sides(h)]
    out = trimesh.boolean.union([base] + adds, engine="manifold")
    out = trimesh.boolean.difference([out] + cuts, engine="manifold")
    # never overlap the new frame (run make_p3_frame.py first)
    import os
    if os.path.exists("FrontFrame_P3.stl"):
        out = trimesh.boolean.difference([out, trimesh.load("FrontFrame_P3.stl")], engine="manifold")
    out = clean_export(out, "BASE_1_3_P3.stl")

    # halves, split the same way as the original files
    right = trimesh.boolean.intersection([out, trimesh.creation.box(bounds=[[0, -500, -500], [500, 500, 500]])], engine="manifold")
    left = trimesh.boolean.intersection([out, trimesh.creation.box(bounds=[[-500, -500, -500], [0, 500, 500]])], engine="manifold")
    clean_export(right, "BASE_1_2_P3.stl")
    clean_export(left, "BASE_1_2_1_P3.stl")
    return out


# ------------------------------------------------------------------ visor buck
def make_master():
    master = trimesh.load("MASTER.stl")
    cx = (master.bounds[0][0] + master.bounds[1][0]) / 2
    master.apply_translation([-cx, 0, 0])
    hull = master.convex_hull

    # sample the panel volume (LED face to back rim) plus the clearance margin
    a0, b0 = g.PANEL_A0, g.PANEL_B0
    m = VISOR_CLEARANCE
    lat = 0.5                                          # panel outline margin
    aa, bb = np.meshgrid(np.linspace(a0 - lat, a0 + g.PANEL_W + lat, 70), np.linspace(b0 - lat, b0 + g.PANEL_H + lat, 36))
    pts = []
    for w in np.linspace(-g.WALL_T, -g.WALL_T - g.PANEL_DEPTH, 6):
        pts.append(to_world(aa.ravel(), bb.ravel(), np.full(aa.size, w)))
    pts = np.vstack(pts)
    pts = np.vstack([pts, pts * [-1, 1, 1]])         # both panels

    d = np.concatenate([trimesh.proximity.signed_distance(hull, pts[i:i + 2000])
                        for i in range(0, len(pts), 2000)])   # positive = inside
    # ignore spots behind the visor's open rear edge (there the head base covers the panel, not the visor)
    _, _, tri_all = trimesh.proximity.closest_point(hull, pts)
    rear = hull.face_normals[tri_all][:, 1] > 0.5
    keep = (d < m) & ~rear
    tight, d = pts[keep], d[keep]
    print("panel points closer than %.1f mm to the visor: %d" % (m, len(tight)))
    if len(tight) == 0:
        master.apply_translation([cx, 0, 0])
        master.export("MASTER_P3.stl")
        return master

    # Gently push the buck's outer surface outward where the panels are too close.
    # Only vertices on the outer skin move, each by the amount needed nearby,
    # fading out smoothly over FAIR_RADIUS so the visor keeps its look.
    FAIR_RADIUS = 30.0
    v, f = trimesh.remesh.subdivide_to_size(master.vertices, master.faces, max_edge=4.0)
    skin = trimesh.Trimesh(v, f, process=True)
    d_skin = np.concatenate([trimesh.proximity.closest_point(hull, skin.vertices[i:i + 2000])[1]
                             for i in range(0, len(skin.vertices), 2000)])
    outer = d_skin < 1.0                              # vertices on the outer surface

    tight_d = d
    hp = np.vstack([trimesh.proximity.closest_point(hull, tight[i:i + 2000])[0]
                    for i in range(0, len(tight), 2000)])
    need = m - tight_d                                # how far the surface must move there
    disp = np.zeros(len(skin.vertices))
    from scipy.spatial import cKDTree
    tree = cKDTree(hp)
    for i in np.where(outer)[0]:
        idx = tree.query_ball_point(skin.vertices[i], FAIR_RADIUS)
        if not idx:
            continue
        dist = np.linalg.norm(hp[idx] - skin.vertices[i], axis=1)
        fall = 0.5 + 0.5 * np.cos(np.pi * np.clip(dist / FAIR_RADIUS, 0, 1))
        disp[i] = (need[idx] * fall).max()
    skin.vertices += skin.vertex_normals * disp[:, None]
    print("visor buck: max outward change %.1f mm" % disp.max())

    skin.apply_translation([cx, 0, 0])               # back to where the original file had it
    skin.export("MASTER_P3.stl")
    return skin


if __name__ == "__main__":
    make_base()
    print("wrote BASE_1_3_P3.stl, BASE_1_2_P3.stl, BASE_1_2_1_P3.stl")
    make_master()
    print("wrote MASTER_P3.stl")

#!/usr/bin/env python3
"""
add_seam_bolts.py: bolts the two FrontFrame_P3 halves together where they meet at the chin.

The halves only touch along two thin plates on the center line: the chin floor and a small
sloped plate at the snout tip. On the inside of each, the left half gets a tab that laps over
a block on the right half. An M3 x 10 bolt goes straight down through the tab into an M3 nut
held in the right block (it slides in from the side before the halves go together), so it's
tightened from inside the head where there's room for a hex key. They still come apart.

Then it re-splits the frame and lays each half down exactly like the old half files.
"""
import numpy as np, trimesh, itertools

FULL = "../FrontFrame_P3.stl"
OLD  = {"L": "../v3/FrontFrame_P3_half_L.stl", "R": "../v3/FrontFrame_P3_half_R.stl"}

# ======================= SETTINGS (mm) =======================
JOINTS   = [-180.0, -232.0]   # where along the head (y) each joint sits: chin floor, snout tip
BLK_L    = 6.0                # left block length back from the seam
X_TAB    = 8.0                # how far the left half's tab laps over the right block
BLK_W    = 12.0               # block width along the plate
U_R      = 7.0                # top of the right block (above the plate's outer face)
U_T      = 11.0               # top of the tab
GAP      = 0.25               # gap between tab and right block
BOLT_X   = 4.0                # bolt position past the seam
HOLE_D   = 3.4                # M3 clearance
NUT_AF   = 5.8                # M3 nut across flats (5.5) + clearance
NUT_U    = (2.6, 5.4)         # nut pocket height range (M3 nut 2.4 thick + clearance)
# =============================================================

full = trimesh.load(FULL)


def plate_frame(y_c):
    """origin on the plate's outer face at the center line, axes: x (across seam), v (along plate), u (into the head)"""
    pts, fi = trimesh.sample.sample_surface(full, 400000)
    n = full.face_normals[fi]
    sel = (abs(pts[:, 0]) < 10) & (abs(pts[:, 1] - y_c) < 7) & (n[:, 2] < -0.5)
    P = pts[sel]
    c = P.mean(0)
    w, V = np.linalg.eigh(np.cov((P - c).T))
    nrm = V[:, 0]
    if nrm[2] > 0: nrm = -nrm                        # outward = down
    u = -nrm                                          # into the head
    x = np.array([1.0, 0, 0]); x -= u * u.dot(x); x /= np.linalg.norm(x)
    v = np.cross(u, x)
    o = c.copy(); o[0] = 0.0
    M = np.eye(4); M[:3, 0], M[:3, 1], M[:3, 2], M[:3, 3] = x, v, u, o
    return M


def lbox(x0, x1, v0, v1, u0, u1):
    b = trimesh.creation.box(extents=[x1 - x0, v1 - v0, u1 - u0])
    b.apply_translation([(x0 + x1) / 2, (v0 + v1) / 2, (u0 + u1) / 2])
    return b


from shapely.geometry import Polygon

def prism(poly_xu, v0=-BLK_W / 2, v1=BLK_W / 2):
    """(x, u) outline extruded along v"""
    m = trimesh.creation.extrude_polygon(Polygon(poly_xu), v1 - v0)     # along +z
    m.apply_transform(np.array([[1, 0, 0, 0], [0, 0, 1, v0], [0, 1, 0, 0], [0, 0, 0, 1.0]]))  # z -> v, y -> u
    return m

addsL, addsR, cuts = [], [], []
for y_c in JOINTS:
    M = plate_frame(y_c)
    # Lap joint, bolted straight down from inside the head (where there's room for a hex key).
    # The halves print seam-up, so the sides facing down in print are sloped at 45 degrees.
    left = prism([(0, 0.3), (0, U_R + GAP), (X_TAB, U_R + GAP), (X_TAB, U_T),
                  (-BLK_L, U_T), (-BLK_L - (U_T - 0.3), 0.3)])
    right = prism([(0, 0.3), (0, U_R), (X_TAB, U_R), (X_TAB + (U_R - 0.3), 0.3)])
    hole = trimesh.creation.cylinder(radius=HOLE_D / 2, height=U_T + 1 - 0.8, sections=32)
    hole.apply_translation([BOLT_X, 0, 0.8 + (U_T + 1 - 0.8) / 2])
    nut = trimesh.creation.cylinder(radius=NUT_AF / 2 / np.cos(np.pi / 6), height=NUT_U[1] - NUT_U[0], sections=6)
    nut.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 6, [0, 0, 1]))   # flats face the seam
    nut.apply_translation([BOLT_X, 0, sum(NUT_U) / 2])
    # side slot: the nut slides in from the side of the right block before the halves go together
    slot = trimesh.creation.box(extents=[NUT_AF, BLK_W / 2 + 1, NUT_U[1] - NUT_U[0]])
    slot.apply_translation([BOLT_X, (BLK_W / 2 + 1) / 2, sum(NUT_U) / 2])
    for g in (left, right, hole, nut, slot): g.apply_transform(M)
    addsL.append(left); addsR.append(right); cuts += [hole, nut, slot]

# The left tab reaches across the seam, so split the frame first and give each half only its own parts.
for name, sign, adds in (("L", -1, addsL), ("R", 1, addsR)):
    old = trimesh.load(OLD[name])
    part0 = full.slice_plane([0, 0, 0], [sign, 0, 0], cap=True)
    # recover how the old half was laid down (same piece, so the principal axes line up exactly)
    A, B = part0.principal_inertia_transform, old.principal_inertia_transform
    pts, best = part0.sample(3000), None
    for sx, sy in itertools.product((1, -1), (1, -1)):
        T = np.linalg.inv(B) @ np.diag([sx, sy, sx * sy, 1.0]) @ A
        d = trimesh.proximity.closest_point(old, trimesh.transform_points(pts, T))[1].mean()
        if best is None or d < best[0]: best = (d, T)
    half = trimesh.boolean.union([part0] + adds, engine="manifold")
    half = trimesh.boolean.difference([half] + cuts, engine="manifold")
    half = max(half.split(only_watertight=False), key=lambda b: len(b.faces))
    half.apply_transform(best[1])
    half.export(f"FrontFrame_P3_half_{name}_bolted.stl")
    print(name, "placement error", round(best[0], 4), "watertight", half.is_watertight,
          "bodies", len(trimesh.load(f"FrontFrame_P3_half_{name}_bolted.stl").split(only_watertight=False)),
          "added cm3", round((half.volume - old.volume) / 1000, 2))

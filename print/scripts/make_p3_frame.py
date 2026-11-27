#!/usr/bin/env python3
"""
make_p3_frame.py: converts the M16 MK5 FrontFrame (made for MAX7219 8x8 matrices)
into a frame that holds two 64x32 P3 HUB75 panels (192 x 96 mm each).

What it does to each side wall:
  - cuts a window for the panel's LEDs, leaving a thin 0.7 mm ledge the panel face rests on
  - clears the space behind the window where the panel sits
  - adds a collar (pocket) around the panel on the inside of the wall
  - adds thick back bars that screw into the panel's brass inserts (slotted, fits both
    panel housing types either way round)

Requirements:  pip install trimesh manifold3d numpy
Usage:         python3 make_p3_frame.py FrontFrame_1.stl
               (if MASTER.stl, BASE_1_3.stl, Body171.stl and Body174.stl from the MK5 download
                are in the same folder, the added parts are trimmed to stay inside the visor
                and clear of the base and headphones)
Outputs:       FrontFrame_P3.stl
"""
import sys
import numpy as np
import trimesh

# ======================= SETTINGS (mm) =======================
PANEL_W        = 192.0   # P3 64x32 panel width
PANEL_H        = 96.0    # P3 64x32 panel height
PANEL_DEPTH    = 15.0    # LED face to back rim of the panel housing (measured ~15 mm); the back bars sit on that rim
CLEARANCE      = 0.6     # gap around the panel in the pocket
LEDGE          = 0.7     # how far the window ledge overlaps the panel edge
COLLAR_WALL    = 4.0     # collar wall thickness
BAR_T          = 5.0     # thickness of the back bars that screw into the panel's brass inserts
BAR_W          = 14.0    # how far the back bars reach in from the panel's long edges
# Brass insert slots (universal: fit both panel housing types, either way round)
# Screw slots for the brass inserts, per side (each side holds a specific panel).
#   along   = slot centers along the panel, measured from its front (snout) end
#   inset   = insert center to the panel's long edge, as seen through the frame
#   half_len / half_b = extra slot length / height on each side of the center (tolerance)
# Layouts are symmetric, so either panel can go in either way round.
SLOTS = {
    "R": dict(along=[18.0, 174.0], inset=10.0, half_len=3.0, half_b=0.7),   # "1A-32X64" panel
    "L": dict(along=[26.0, 166.0], inset=10.0, half_len=3.0, half_b=0.7),   # unlabeled panel
}
SCREW_R        = 1.7             # M3 clearance
BOSS_R         = 4.0     # screw boss radius
PILOT_D        = 2.6     # pilot hole for M3 self-tapping screws (use 4.0 for M3 heat-set inserts)
MOUNT_HOLE_D   = 3.2     # frame-to-base screw holes (M3 clearance)
CBORE_D        = 6.4     # counterbore for M3 screw heads
# Mounting points to the head base (a, b in the wall's panel coordinates):
#   H3, H4 = the two original lower holes on the ear ring, kept
#   H5     = new upper rear tab that screws into a new boss on the modified base
H3 = (138.8, -16.9)
H4 = (141.4, -47.6)
H5 = (198.0, 52.0)
H5_TAB_W = (-13.0, -9.0)  # 4 mm tab, sits against the base boss face at w = -9
CENTER_GAP     = 3.0     # material left untouched along the center line (snout bridge)

# Panel position on the wall, found by fitting the panel inside the visor master
# and clear of the base and headphone parts. a = along the old mouth window, b = up.
PANEL_A0       = -3.0
PANEL_B0       = -15.0
# =============================================================

# Wall geometry measured from FrontFrame_1.stl (right-hand wall, x > 0)
N  = np.array([0.97, -0.22, -0.115]); N /= np.linalg.norm(N)     # outward normal
U  = np.array([0, 1, 0.0]); U -= N * (U @ N); U /= np.linalg.norm(U)
V  = np.cross(N, U)
OUTER = 98.58                     # outer surface offset along N
WALL_T = 3.06                     # wall thickness
O2 = np.array([-173.9, -108.5])   # corner of the old mouth window (in U,V)
A2 = np.array([102.5, 76.9]); A2 /= np.linalg.norm(A2)
B2 = np.array([-A2[1], A2[0]])

A3 = A2[0] * U + A2[1] * V
B3 = B2[0] * U + B2[1] * V
ORIGIN = O2[0] * U + O2[1] * V + OUTER * N

def local_to_world():
    T = np.eye(4)
    T[:3, 0] = A3; T[:3, 1] = B3; T[:3, 2] = N; T[:3, 3] = ORIGIN
    return T

def box(a0, a1, b0, b1, w0, w1):
    m = trimesh.creation.box(extents=[a1 - a0, b1 - b0, w1 - w0])
    m.apply_translation([(a0 + a1) / 2, (b0 + b1) / 2, (w0 + w1) / 2])
    return m

def cyl(a, b, w0, w1, r):
    m = trimesh.creation.cylinder(radius=r, height=w1 - w0, sections=48)
    m.apply_translation([a, b, (w0 + w1) / 2])
    return m

def side_parts(slot):
    a0, b0 = PANEL_A0, PANEL_B0
    a1, b1 = a0 + PANEL_W, b0 + PANEL_H
    face = -WALL_T                                   # panel LED face sits against the wall's inner surface
    back = face - PANEL_DEPTH
    c = CLEARANCE

    # no ledge along the front (snout) edge: the wall curves there and a ledge turns into thin spikes
    window = box(a0 - c - 1.0, a1 - LEDGE, b0 + LEDGE, b1 - LEDGE, face - 1, 5)
    pocket = box(a0 - c, a1 + c, b0 - c, b1 + c, back, face)               # the panel itself
    collar_outer = box(a0 - c - COLLAR_WALL, a1 + c + COLLAR_WALL,
                       b0 - c - COLLAR_WALL, b1 + c + COLLAR_WALL, back - BAR_T, face + 0.5)
    # back bars along both long edges: they sit on the panel's back rim and screw into its inserts
    bars = [box(a0 - c - COLLAR_WALL, a1 + c + COLLAR_WALL, b1 - BAR_W, b1 + c + COLLAR_WALL, back - BAR_T, back),
            box(a0 - c - COLLAR_WALL, a1 + c + COLLAR_WALL, b0 - c - COLLAR_WALL, b0 + BAR_W, back - BAR_T, back)]
    # boss around base mounting hole 3 so the hole doesn't cut through the bottom rail
    mount_boss = [cyl(H3[0], H3[1], back - BAR_T, face + 0.5, 4.5),   # keeps the bottom rail whole around H3
                  cyl(H4[0], H4[1], -6.0, 0.0, 5.0),                   # thicker seat around H4
                  # new upper rear tab: from the collar's rear wall back to the base boss
                  box(a1 + c, H5[0] + 7.0, H5[1] - 8.0, H5[1] + 8.0, H5_TAB_W[0], H5_TAB_W[1])]
    # trim two collar corners that would hit the base (rear top) and the visor (front bottom)
    trims = [box(a1 - 12, a1 + 20, b1 - 10, b1 + 20, back + 9.5, 5),   # rear top: base (front part of collar depth only)
             box(a1 - 2,  a1 + 20, b0 - 20, b0 + 1,  back - BAR_T - 1, 5),   # rear bottom corner: visor
             box(a0 - 20, a0 + 2,  b0 - 20, b0 + 1,  back - BAR_T - 1, 5)]   # front bottom corner: visor

    # screw slots through the bars (rounded slots, long along the panel, a little tall to fit both panel types)
    holes = []
    mid_inset, half_b, SLOT_HALF_LEN = slot["inset"], slot["half_b"], slot["half_len"]
    for sa in slot["along"]:
        for sb in (b1 - mid_inset, b0 + mid_inset):
            for da in (-SLOT_HALF_LEN, SLOT_HALF_LEN):
                for db in (-half_b, half_b):
                    holes.append(cyl(a0 + sa + da, sb + db, back - BAR_T - 1, back + 1, SCREW_R))
            holes.append(box(a0 + sa - SLOT_HALF_LEN, a0 + sa + SLOT_HALF_LEN,
                             sb - half_b - SCREW_R, sb + half_b + SCREW_R, back - BAR_T - 1, back + 1))
    # room for the panel's connectors behind its middle (between the bars)
    conn_room = box(a0 + 2, a1 - 2, b0 + BAR_W + 0.5, b1 - BAR_W - 0.5, back - 12, back + 0.1)
    spots = []
    add = trimesh.boolean.union([collar_outer] + bars + mount_boss, engine="manifold")
    add = trimesh.boolean.difference([add] + trims, engine="manifold")

    cut = trimesh.boolean.union([window, pocket, conn_room] + holes, engine="manifold")
    T = local_to_world()
    add.apply_transform(T); cut.apply_transform(T)
    # never cut across the center line: keeps the snout bridge between the two sides intact
    keep_side = trimesh.creation.box(extents=[400, 1000, 1000])
    keep_side.apply_translation([200 + CENTER_GAP / 2, 0, 0])
    cut = trimesh.boolean.intersection([cut, keep_side], engine="manifold")
    # The original frame bolts to the base through 4 holes on its rear arc.
    # The two lower ones (H3, H4) are kept and re-drilled through the new collar.
    # The two upper ones fall inside the panel area and are lost (see notes).
    mount = []
    for (ha, hb) in [H3, H4, H5]:
        mount.append(cyl(ha, hb, -40, 5, MOUNT_HOLE_D / 2))
    # counterbore H3 from the inside so the screw head sits 6 mm below the wall face
    # (the old version left a 20 mm deep tunnel no normal screw could reach through)
    mount.append(cyl(H3[0], H3[1], -40, -6.0, CBORE_D / 2))
    mount = trimesh.boolean.union(mount, engine="manifold")
    mount.apply_transform(T)
    return add, cut, mount, spots

def mirror_x(m):
    m = m.copy()
    m.apply_transform(np.diag([-1, 1, 1, 1]))
    return m

def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "FrontFrame_1.stl"
    frame = trimesh.load(src)
    import os
    hull = None
    if os.path.exists("MASTER.stl"):
        master = trimesh.load("MASTER.stl")
        cx = (master.bounds[0][0] + master.bounds[1][0]) / 2
        master.apply_translation([-cx, 0, 0])           # MASTER.stl is exported off to the side
        hull = master.convex_hull
    blockers = [trimesh.load(f) for f in ("BASE_1_3.stl", "Body171.stl", "Body174.stl") if os.path.exists(f)]

    def build(slot):
        add, cut, hole, _ = side_parts(slot)
        # keep the new material inside the visor and out of the base / headphone parts
        if hull is not None:
            add = trimesh.boolean.intersection([add, hull], engine="manifold")
        if blockers:
            add = trimesh.boolean.difference([add] + blockers, engine="manifold")
        return add, cut, hole

    addR, cutR, holeR = build(SLOTS["R"])
    a, c_, h = build(SLOTS["L"])                        # built on the right-hand geometry, then mirrored
    addL, cutL, holeL = mirror_x(a), mirror_x(c_), mirror_x(h)

    out = trimesh.boolean.difference([frame, cutR, cutL], engine="manifold")
    out = trimesh.boolean.union([out, addR, addL], engine="manifold")
    # re-cut so the collar doesn't block the window or the pocket
    out = trimesh.boolean.difference([out, cutR, cutL, holeR, holeL], engine="manifold")

    # keep only the main body: drops slivers and the two upper rear tabs that the
    # panel pockets cut loose from the frame
    bodies = out.split(only_watertight=True)
    out = max(bodies, key=lambda m: m.volume)

    out.export("FrontFrame_P3.stl")
    # clean-up pass: reload and drop zero-volume sliver triangles left by the cuts
    out = trimesh.load("FrontFrame_P3.stl")
    out = max(out.split(only_watertight=False), key=lambda m: len(m.faces))
    out.export("FrontFrame_P3.stl")
    print("wrote FrontFrame_P3.stl (watertight=%s)" % out.is_watertight)

if __name__ == "__main__":
    main()

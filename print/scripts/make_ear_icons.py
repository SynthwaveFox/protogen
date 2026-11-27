#!/usr/bin/env python3
"""
make_ear_icons.py: turns the MK5 ear covers (Body171 / Body174) into backlit paw emblems,
like the emblem on Phoenix's ref sheet.

  - fills the old 32 mm square window (it was for an 8x8 LED matrix)
  - cuts the paw print through the face plate, so light shows through it
  - diffuser: a thin plate that sits in the window frame behind the paw (print in white)
  - light cup: closes the back of the window frame and holds a short piece of
    5 V white LED strip (print in white so it reflects light)

Requirements:  pip install trimesh manifold3d shapely numpy
Usage:         python3 make_ear_icons.py   (in the folder with Body171.stl and Body174.stl)
Outputs:       EarCover_Paw_R.stl, EarCover_Paw_L.stl, Paw_Diffuser.stl, Paw_LightCup.stl
"""
import numpy as np
import trimesh
from shapely.geometry import Point, Polygon
from shapely.ops import unary_union
from shapely import affinity

PAW_SCALE   = 1.0     # 1.0 = about 24 x 26 mm
DIFFUSER_T  = 1.0     # diffuser thickness (thinner = brighter, thicker = more even)
CUP_DEPTH   = 5.0     # light cup depth behind the window frame (more would hit the panel)

# Ear cover geometry, measured from Body174.stl (right side)
N = np.array([0.967, -0.227, -0.115]); N /= np.linalg.norm(N)       # outward
UP = np.array([0, 0, 1.0]); V = UP - N * (UP @ N); V /= np.linalg.norm(V)
U = np.cross(V, N)
CENTER = np.array([93.73, -34.05, -34.15]); CENTER = CENTER - N * (CENTER @ N)
PLATE_BACK, PLATE_FRONT = 104.25, 105.75     # face plate, along N
FRAME_BACK = 101.5                           # back end of the square window frame
HOLE_HALF_DIAG = 22.7                        # the window is a 32 mm square turned 45 degrees
FRAME_OUT_HALF_DIAG = 24.5


def frame_T():
    T = np.eye(4)
    T[:3, 0] = U; T[:3, 1] = V; T[:3, 2] = N; T[:3, 3] = CENTER
    return T


def paw_shape(s=PAW_SCALE):
    """2D paw print like the ref sheet emblem: four toe beans and a pointed main pad."""
    def ellipse(cx, cy, rx, ry, rot=0):
        e = affinity.scale(Point(0, 0).buffer(1, 64), rx, ry)
        e = affinity.rotate(e, rot)
        return affinity.translate(e, cx, cy)
    pad = unary_union([ellipse(0, -3.5, 6.8, 5.2),
                       Polygon([(-4.5, -6.0), (4.5, -6.0), (0, -13.0)]).buffer(0.8)])
    toes = [ellipse(-9.4, 3.2, 2.7, 3.7, 22), ellipse(-3.6, 8.6, 2.7, 3.9, 8),
            ellipse(3.6, 8.6, 2.7, 3.9, -8), ellipse(9.4, 3.2, 2.7, 3.7, -22)]
    paw = unary_union([pad] + toes)
    return affinity.scale(paw, s, s, origin=(0, 0))


def diamond(half_diag):
    h = half_diag
    return Polygon([(h, 0), (0, h), (-h, 0), (0, -h)])


def extrude(poly, h):
    parts = list(poly.geoms) if hasattr(poly, "geoms") else [poly]   # the toes are separate pieces
    return trimesh.util.concatenate([trimesh.creation.extrude_polygon(p, h) for p in parts])


def prism(poly, z0, z1):
    m = extrude(poly, z1 - z0)
    m.apply_translation([0, 0, z0])
    m.apply_transform(frame_T())
    return m


def make_cover(src, mirror):
    cover = trimesh.load(src)
    fill = prism(diamond(HOLE_HALF_DIAG + 0.3), PLATE_BACK, PLATE_FRONT)
    paw = prism(paw_shape(), PLATE_BACK - 2.0, PLATE_FRONT + 2.0)
    if mirror:                       # the left cover is the mirror image of the right one
        fill.apply_transform(np.diag([-1, 1, 1, 1]))
        paw.apply_transform(np.diag([-1, 1, 1, 1]))
    out = trimesh.boolean.union([cover, fill], engine="manifold")
    out = trimesh.boolean.difference([out, paw], engine="manifold")
    return out


def flat(poly, t):
    m = trimesh.creation.extrude_polygon(poly, t)
    return m


if __name__ == "__main__":
    make_cover("Body174.stl", mirror=False).export("EarCover_Paw_R.stl")
    make_cover("Body171.stl", mirror=True).export("EarCover_Paw_L.stl")

    # paw inlay (TARS style two material print): white PLA paw that fills the cut, flush with the face
    #   *_InPlace: same coordinates as the cover, load both as one multi-part object and set the paw to white
    #   Paw_Inlay_Flat: 0.1 mm smaller, print flat in white and glue in if you do not have multi-material
    for side, mir in (("R", False), ("L", True)):
        inl = prism(paw_shape(), PLATE_BACK, PLATE_FRONT)
        if mir:
            inl.apply_transform(np.diag([-1, 1, 1, 1]))
        inl.export(f"Paw_Inlay_{side}_InPlace.stl")
    extrude(paw_shape().buffer(-0.1), PLATE_FRONT - PLATE_BACK).export("Paw_Inlay_Flat.stl")

    # diffuser: fits inside the window frame, against the back of the face plate
    flat(diamond(HOLE_HALF_DIAG - 0.35), DIFFUSER_T).export("Paw_Diffuser.stl")

    # light cup: a shallow diamond tray that glues onto the back of the window frame
    wall, floor_t = 1.6, 1.2
    outer = diamond(FRAME_OUT_HALF_DIAG)
    inner = diamond(FRAME_OUT_HALF_DIAG - wall * 1.414)
    cup = trimesh.boolean.difference([flat(outer, CUP_DEPTH + floor_t),
                                      trimesh.creation.extrude_polygon(inner, CUP_DEPTH + 1).apply_translation([0, 0, floor_t])],
                                     engine="manifold")
    wire = trimesh.creation.cylinder(radius=1.8, height=10, sections=24)   # hole for the LED wires
    wire.apply_translation([FRAME_OUT_HALF_DIAG * 0.55, 0, 0])
    cup = trimesh.boolean.difference([cup, wire], engine="manifold")
    cup.export("Paw_LightCup.stl")
    print("wrote EarCover_Paw_R.stl, EarCover_Paw_L.stl, Paw_Diffuser.stl, Paw_LightCup.stl")

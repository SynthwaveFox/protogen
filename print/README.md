# Print files

```
Phoenix Mizuki protogen: current print files (Nov 23, 2026)

HEAD (orange silk PLA)
  BASE_1_3_P3_ribbed.stl     Big frame piece with the ear rings, with breakaway ribs that keep the
                             outer skin from curling off its supports. Use this one. Clip the ribs
                             out of the fur slot after printing.
  BASE_1_3_P3.stl            Same piece without the ribs (curled at the corners in silk PLA). Print notes:
                             anti-warp settings: textured plate at 55-60C, 2-3 support
                             interface layers, ~0.1mm top Z distance, brim on supports,
                             mouse ears at both ends, no drafts. "Don't support bridges"
                             plus painted blockers keep supports out of the fur slot.
  BASE_1_2_P3.stl            BASE_1_3 split into two halves, only for a bed too small for it whole
  BASE_1_2_1_P3.stl          (not needed: BASE_1_3 is already printed in one piece)
  FrontFrame_P3_half_L_bolted.stl / _R_bolted.stl
                             The panel frame in two halves (print these). They bolt together at
                             the chin and the snout tip: 2x M3x10 bolts + 2x M3 nuts. Slide each
                             nut into the side slot of the right half's block, fit the halves
                             together (the left half's tab laps over it), then bolt straight
                             down through the tab from inside the head.
                             Prints seam-up, no supports needed for the bolt blocks.
  FrontFrame_P3.stl          Same frame in one piece (no bolt blocks), only if printing it whole

EARS
  EarCover_Fennia_R/L.stl    Black. Paw rotated 37 degrees to line up with the strap.
  Paw_Inlay_R/L_InPlace.stl  White, 1.2mm. Already in position for a two-color print.
  Paw_Inlay_Flat.stl         White, 1.2mm. Print flat and fit in by hand instead.
  Ear_LightBack_Grooved.stl  Only if you need a new LED back disc (3 strip channels).

VISOR BUCK (for vacuum forming)
  MASTER_P3.stl              The mold the visor is vacuum formed over, with bulges so the
                             visor clears the panels. Print in any color, high infill, then
                             sand it smooth: every flaw shows up in the visor.
```

## scripts/

The Python scripts (trimesh + manifold3d) that made these edits from the original MK5 files:
`make_p3_frame.py` and `make_p3_base_and_visor.py` (P3 panel frame, base and visor buck), `fix_base_overhang.py`,
`add_lip_ribs.py` (the breakaway ribs on BASE_1_3), `add_seam_bolts.py` (the chin bolt joint) and `make_ear_icons.py`.
They expect the original MK5 STLs in the folder they run from; those are not in this repo.

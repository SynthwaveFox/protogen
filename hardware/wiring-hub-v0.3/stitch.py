#!/usr/bin/env python3
"""stitch.py: gives every surface-mount GND pad the pour couldn't reach a short trace to a via,
so it joins the ground pour on the bottom layer. Run after route.py."""
import math, pcbnew
mm = pcbnew.FromMM
b = pcbnew.LoadBoard("WiringHub.kicad_pcb")
pcbnew.ZONE_FILLER(b).Fill(b.Zones()); b.BuildConnectivity()
GND = b.FindNet("/GND"); CU = [pcbnew.F_Cu, pcbnew.B_Cu]
CLR = mm(0.25); VIA_D, VIA_H = 0.7, 0.35
bb = b.GetBoardEdgesBoundingBox()

def others():
    out = []
    for p in b.GetPads():
        if p.GetNetCode() != GND.GetNetCode() or not p.IsOnLayer(pcbnew.B_Cu) and False:
            out.append(p)
    out += [t for t in b.GetTracks() if t.GetNetCode() != GND.GetNetCode()]
    return out

def isolated_pads():
    c = b.GetConnectivity(); res = []
    for f in b.GetFootprints():
        for p in f.Pads():
            if p.GetNetCode() == GND.GetNetCode() and p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD:
                # connected to the main ground if it shares an item cluster with a THT GND pad
                res.append(p)
    return res

def fits(shape_by_layer, obs):
    for L, s in shape_by_layer.items():
        for o in obs:
            if o.IsOnLayer(L) and o.GetNetCode() != GND.GetNetCode():
                if o.GetEffectiveShape(L).Collide(s, CLR): return False
        # holes too
    for f in b.GetFootprints():
        for p in f.Pads():
            if p.GetDrillSize().x > 0 and p.GetNetCode() != GND.GetNetCode():
                pass
    return True

import subprocess, json
def split_pads():
    out = subprocess.run(["python3", "check_connections.py", "WiringHub.kicad_pcb"], capture_output=True, text=True).stdout
    for line in out.splitlines():
        if line.startswith("/GND"):
            import ast
            return [x[0] for x in ast.literal_eval(line[line.index("["):line.index("...")].strip())]
    return []

todo = split_pads()
print("isolated:", todo)
obs = [p for p in b.GetPads()] + list(b.GetTracks())
for lab in todo:
    ref, num = lab.split(".")
    pad = b.FindFootprintByReference(ref).FindPadByNumber(num)
    pc = pad.GetPosition(); done = False
    for r in [1.2, 1.5, 1.8, 2.2, 2.6, 3.0, 3.5]:
        for k in range(24):
            a = 2 * math.pi * k / 24
            vx, vy = pc.x + mm(r * math.cos(a)), pc.y + mm(r * math.sin(a))
            if not (bb.GetLeft() + mm(1.5) < vx < bb.GetRight() - mm(1.5) and bb.GetTop() + mm(1.5) < vy < bb.GetBottom() - mm(1.5)): continue
            v = pcbnew.PCB_VIA(b); v.SetPosition(pcbnew.VECTOR2I(int(vx), int(vy))); v.SetWidth(mm(VIA_D)); v.SetDrill(mm(VIA_H)); v.SetNet(GND)
            t = pcbnew.PCB_TRACK(b); t.SetStart(pc); t.SetEnd(v.GetPosition()); t.SetWidth(mm(0.3)); t.SetLayer(pcbnew.F_Cu); t.SetNet(GND)
            shapes = {pcbnew.F_Cu: v.GetEffectiveShape(pcbnew.F_Cu), pcbnew.B_Cu: v.GetEffectiveShape(pcbnew.B_Cu)}
            ok = fits(shapes, obs) and fits({pcbnew.F_Cu: t.GetEffectiveShape(pcbnew.F_Cu)}, obs)
            # the via must also clear other pads' drilled holes and the mounting holes
            if ok:
                for f in b.GetFootprints():
                    for p in f.Pads():
                        if p.GetDrillSize().x > 0 and p.GetNetCode() != GND.GetNetCode():
                            d = math.hypot(p.GetPosition().x - vx, p.GetPosition().y - vy)
                            if d < p.GetDrillSize().x / 2 + mm(VIA_D / 2) + mm(0.5): ok = False
            if ok:
                b.Add(v); b.Add(t); obs += [v, t]; done = True
                print(f"  {lab}: via at {pcbnew.ToMM(vx):.2f},{pcbnew.ToMM(vy):.2f}"); break
        if done: break
    if not done: print("  could not stitch", lab)
pcbnew.ZONE_FILLER(b).Fill(b.Zones()); b.BuildConnectivity()
print("unrouted", b.GetConnectivity().GetUnconnectedCount(True))
b.Save("WiringHub.kicad_pcb")

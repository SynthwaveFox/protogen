#!/usr/bin/env python3
"""route.py: autoroutes WiringHub.kicad_pcb with Freerouting, then adds GND pours on both sides.
Usage: python3 route.py path/to/freerouting.jar   (needs Java 21)"""
import re, sys, subprocess, pcbnew
JAR = sys.argv[1] if len(sys.argv) > 1 else "freerouting.jar"
b = pcbnew.LoadBoard("WiringHub.kicad_pcb")
bb = b.GetBoardEdgesBoundingBox(); W, H = pcbnew.ToMM(bb.GetWidth()), pcbnew.ToMM(bb.GetHeight())
# keep-out border: no traces or vias within EDGE mm of the board edge (the board house's cutting tolerance)
EDGE = 1.0
for x0, y0, x1, y1 in [(0, 0, W, EDGE), (0, H - EDGE, W, H), (0, 0, EDGE, H), (W - EDGE, 0, W, H)]:
    k = pcbnew.ZONE(b); k.SetIsRuleArea(True); k.SetDoNotAllowTracks(True); k.SetDoNotAllowVias(True)
    k.SetDoNotAllowCopperPour(False); k.SetDoNotAllowPads(False); k.SetDoNotAllowFootprints(False)
    k.SetLayerSet(pcbnew.LSET.AllCuMask()); k.SetZoneName("edge keepout")
    o = k.Outline(); o.NewOutline()
    for x, y in [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]: o.Append(pcbnew.FromMM(x), pcbnew.FromMM(y))
    b.Add(k)
b.GetDesignSettings().m_CopperEdgeClearance = pcbnew.FromMM(0.5)
pcbnew.ExportSpecctraDSN(b, "hub.dsn")
subprocess.run(["java", "-jar", JAR, "--gui.enabled=false", "-de", "hub.dsn", "-do", "hub.ses", "-mp", "60"],
               check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
ses = open("hub.ses").read()
U = lambda v: pcbnew.FromMM(v / 10000.0)                       # session units are 0.1 um, y flipped
P = lambda x, y: pcbnew.VECTOR2I(U(x), U(-y))
for blk in re.split(r"\(net ", ses[ses.index("(network_out"):])[1:]:
    ni = b.FindNet(re.match(r'"?([^"\s)]+)"?', blk).group(1))
    for lay, w, pts in re.findall(r"\(path (\S+) (\d+)((?:\s+-?\d+)+)\s*\)", blk):
        p = list(map(int, pts.split())); xy = list(zip(p[0::2], p[1::2]))
        for (x0, y0), (x1, y1) in zip(xy, xy[1:]):
            t = pcbnew.PCB_TRACK(b); t.SetStart(P(x0, y0)); t.SetEnd(P(x1, y1)); t.SetWidth(U(int(w)))
            t.SetLayer(b.GetLayerID(lay)); t.SetNet(ni); b.Add(t)
    for pad, x, y in re.findall(r'\(via\s+"?([^"\s]+)"?\s+(-?\d+)\s+(-?\d+)', blk):
        m = re.search(r"_(\d+):(\d+)_um", pad)
        v = pcbnew.PCB_VIA(b); v.SetPosition(P(int(x), int(y))); v.SetWidth(pcbnew.FromMM(int(m.group(1)) / 1000))
        v.SetDrill(pcbnew.FromMM(int(m.group(2)) / 1000)); v.SetNet(ni); b.Add(v)
for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
    z = pcbnew.ZONE(b); z.SetLayer(layer); z.SetNetCode(b.FindNet("/GND").GetNetCode())
    o = z.Outline(); o.NewOutline()
    for x, y in [(0.4, 0.4), (W - 0.4, 0.4), (W - 0.4, H - 0.4), (0.4, H - 0.4)]: o.Append(pcbnew.FromMM(x), pcbnew.FromMM(y))
    z.SetLocalClearance(pcbnew.FromMM(0.4)); z.SetMinThickness(pcbnew.FromMM(0.25)); z.SetZoneName("GND pour")
    b.Add(z)
pcbnew.ZONE_FILLER(b).Fill(b.Zones())
b.BuildConnectivity()
print("tracks", len(b.GetTracks()), "unrouted", b.GetConnectivity().GetUnconnectedCount(True))
b.Save("WiringHub.kicad_pcb")

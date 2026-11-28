#!/usr/bin/env python3
"""route.py: routes WiringHub.kicad_pcb (v0.3).
  1. lays the +5V power bus by hand (1.5 mm, bottom layer) and locks it
  2. autoroutes every other net with Freerouting (GND thin, as a backup to the pours)
  3. pours GND on both sides
Usage: python3 route.py path/to/freerouting-2.1.0.jar   (needs Java 21)
       REUSE_SES=1 python3 route.py   reuses an existing hub.ses instead of rerunning the router"""
import os, re, sys, subprocess, pcbnew
JAR = sys.argv[1] if len(sys.argv) > 1 else "freerouting.jar"
mm = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(mm(x), mm(y))
b = pcbnew.LoadBoard("WiringHub.kicad_pcb")
bb = b.GetBoardEdgesBoundingBox(); W, H = pcbnew.ToMM(bb.GetWidth()), pcbnew.ToMM(bb.GetHeight())
GND = b.FindNet("/GND")

# keep-out border: no traces or vias within 1 mm of the board edge
EDGE = 1.0
for x0, y0, x1, y1 in [(0, 0, W, EDGE), (0, H - EDGE, W, H), (0, 0, EDGE, H), (W - EDGE, 0, W, H)]:
    k = pcbnew.ZONE(b); k.SetIsRuleArea(True); k.SetDoNotAllowTracks(True); k.SetDoNotAllowVias(True)
    k.SetDoNotAllowCopperPour(False); k.SetDoNotAllowPads(False); k.SetDoNotAllowFootprints(False)
    ls = pcbnew.LSET(); ls.AddLayer(pcbnew.F_Cu); ls.AddLayer(pcbnew.B_Cu)
    k.SetLayerSet(ls); k.SetZoneName("edge keepout")
    o = k.Outline(); o.NewOutline()
    for x, y in [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]: o.Append(mm(x), mm(y))
    b.Add(k)
b.GetDesignSettings().m_CopperEdgeClearance = mm(0.5)


def track(pts, layer, width, netname, lock=True):
    ni = b.FindNet(netname)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        t = pcbnew.PCB_TRACK(b); t.SetStart(V(x0, y0)); t.SetEnd(V(x1, y1)); t.SetWidth(mm(width))
        t.SetLayer(layer); t.SetNet(ni); t.SetLocked(lock); b.Add(t)


def pad(ref, num):
    p = b.FindFootprintByReference(ref).FindPadByNumber(str(num)).GetPosition()
    return pcbnew.ToMM(p.x), pcbnew.ToMM(p.y)


# ---- 1. the +5V bus: USB-C in -> down the right side -> along the bottom to every terminal and the cap ----
BUS_Y, BUS_X = 51.0, 80.0
usb = pad("J1", 1)
track([usb, (BUS_X, usb[1]), (BUS_X, BUS_Y), (pad("C1", 1)[0], BUS_Y), pad("C1", 1)], pcbnew.B_Cu, 1.5, "/+5V")
for ref in ("J2", "J3", "J5", "J6"):
    x, y = pad(ref, 1); track([(x, BUS_Y), (x, y)], pcbnew.B_Cu, 1.5, "/+5V")
apa = pad("J19", 1); d1a = pad("D1", 2)
track([(apa[0], BUS_Y), apa], pcbnew.B_Cu, 1.5, "/+5V")
track([apa, (d1a[0], apa[1] - 1.5), d1a], pcbnew.F_Cu, 0.8, "/+5V")   # short hop up to the diode

# ---- 2. autoroute the rest. GND is routed thin (0.4 mm) so every chip pin gets a path; the pours then add the bulk ----
pcbnew.ExportSpecctraDSN(b, "hub.dsn")
dsn = open("hub.dsn").read()
dsn = dsn.replace("(class Logic5V /+3V3 /VIN", "(class Logic5V /+3V3 /VIN /GND").replace("(class Power /+5V /GND", "(class Power /+5V")
open("hub.dsn", "w").write(dsn)
if not os.environ.get("REUSE_SES"):
    subprocess.run(["java", "-Djava.awt.headless=true", "-jar", JAR, "--gui.enabled=false",
                    "-de", "hub.dsn", "-do", "hub.ses", "-mp", "40"], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
ses = open("hub.ses").read()
U = lambda v: mm(v / 10000.0)                       # session units are 0.1 um, y flipped
P = lambda x, y: pcbnew.VECTOR2I(U(x), U(-y))
for blk in re.split(r"\(net ", ses[ses.index("(network_out"):])[1:]:
    netname = re.match(r'"?([^"\s)]+)"?', blk).group(1)
    if netname == "/+5V": continue                  # already laid by hand
    ni = b.FindNet(netname)
    for lay, w, pts in re.findall(r"\(path (\S+) (\d+)((?:\s+-?\d+)+)\s*\)", blk):
        p = list(map(int, pts.split())); xy = list(zip(p[0::2], p[1::2]))
        for (x0, y0), (x1, y1) in zip(xy, xy[1:]):
            t = pcbnew.PCB_TRACK(b); t.SetStart(P(x0, y0)); t.SetEnd(P(x1, y1)); t.SetWidth(U(int(w)))
            t.SetLayer(b.GetLayerID(lay)); t.SetNet(ni); b.Add(t)
    for vp, x, y in re.findall(r'\(via\s+"?([^"\s]+)"?\s+(-?\d+)\s+(-?\d+)', blk):
        m = re.search(r"_(\d+):(\d+)_um", vp)
        v = pcbnew.PCB_VIA(b); v.SetPosition(P(int(x), int(y))); v.SetWidth(mm(int(m.group(1)) / 1000))
        v.SetDrill(mm(int(m.group(2)) / 1000)); v.SetNet(ni); b.Add(v)

# ---- 3. ground pours on both sides ----
for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
    z = pcbnew.ZONE(b); z.SetLayer(layer); z.SetNetCode(GND.GetNetCode())
    o = z.Outline(); o.NewOutline()
    for x, y in [(0.4, 0.4), (W - 0.4, 0.4), (W - 0.4, H - 0.4), (0.4, H - 0.4)]: o.Append(mm(x), mm(y))
    z.SetLocalClearance(mm(0.3)); z.SetMinThickness(mm(0.25)); z.SetZoneName("GND pour")
    z.SetThermalReliefSpokeWidth(mm(0.4)); z.SetThermalReliefGap(mm(0.3))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THT_THERMAL)   # thermals on through-hole pads, solid on the small SMD pads
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    b.Add(z)
pcbnew.ZONE_FILLER(b).Fill(b.Zones())
b.BuildConnectivity()
print("tracks", len(b.GetTracks()), "unrouted", b.GetConnectivity().GetUnconnectedCount(True))
b.Save("WiringHub.kicad_pcb")

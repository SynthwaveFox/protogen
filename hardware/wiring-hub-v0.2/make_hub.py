#!/usr/bin/env python3
"""make_hub.py: builds a starter KiCad project for the Phoenix Mizuki wiring hub.

Writes WiringHub.kicad_pro / .kicad_sch / .kicad_pcb. The schematic has every connector and
every connection (as net labels). The board has the parts placed on an outline with all nets
assigned, ready for you to draw the traces. Edit PARTS below and rerun to change it.
"""
import re, uuid, json, os
import pcbnew

KI = "/usr/share/kicad"
NAME = "WiringHub"
SCREW = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal"
HDR = "Connector_PinHeader_2.54mm:PinHeader_1x{:02d}_P2.54mm_Vertical"

# ref, value (label on the board), symbol, footprint, pin nets in pin order, schematic pos, board pos (mm), board rotation
SCREW = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_PT-1,5-2-3.5-H_1x02_P3.50mm_Horizontal"
TB = "Connector:Screw_Terminal_01x02"
TY = 34.5            # screw terminal pad row (wire openings face the bottom edge)
PARTS = [
    # ---- power in: the USB-C breakout plugs or solders straight on (VBUS, GND, CC1, D-, D+, CC2) ----
    ("J1",  "USB-C IN", "Connector_Generic:Conn_01x06", HDR.format(6), ["+5V", "GND", "NC1", "NC2", "NC3", "NC4"], (40, 40), (62, 12), 0),
    # ---- 5V outputs: 3.5 mm screw terminals, bare wire ----
    ("J2",  "PANEL 1",  TB, SCREW, ["+5V", "GND"], (40, 70),  (10, TY), 0),
    ("J3",  "PANEL 2",  TB, SCREW, ["+5V", "GND"], (40, 85),  (20.5, TY), 0),
    ("J4",  "SHIELD",   TB, SCREW, ["+5V", "GND"], (40, 100), (31, TY), 0),
    ("J5",  "EARS",     TB, SCREW, ["+5V", "GND"], (40, 115), (41.5, TY), 0),
    ("J6",  "FAN",      TB, SCREW, ["+5V", "GND"], (40, 130), (52, TY), 0),
    ("C1",  "470uF 10V", "Device:C_Polarized", "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm", ["+5V", "GND"], (70, 45), (6, 24), 0),
    # ---- Teensy link and 3.3V parts: 2.54 mm headers for Dupont leads ----
    ("J7",  "TEENSY",   "Connector_Generic:Conn_01x11", HDR.format(11),
        ["+3V3", "GND", "SDA", "SCL", "MIC", "BTN", "BOOP", "RX_D0", "RX_D1", "RX_D2", "RX_D3"], (120, 40), (4, 4), 90),
    ("J8",  "OLED",     "Connector_Generic:Conn_01x04", HDR.format(4), ["GND", "+3V3", "SCL", "SDA"], (170, 40), (35.5, 4), 90),
    ("J12", "I2C",      "Connector_Generic:Conn_01x04", HDR.format(4), ["+3V3", "GND", "SDA", "SCL"], (220, 40), (48.5, 4), 90),
    ("J10", "RECEIVER", "Connector_Generic:Conn_01x07", HDR.format(7),
        ["VT", "RX_D3", "RX_D2", "RX_D1", "RX_D0", "+3V3", "GND"], (170, 78), (4, 13), 90),
    ("J9",  "MIC",      "Connector_Generic:Conn_01x03", HDR.format(3), ["+3V3", "GND", "MIC"], (170, 60), (25, 13), 90),
    ("J13", "BOOP",     "Connector_Generic:Conn_01x03", HDR.format(3), ["+3V3", "GND", "BOOP"], (220, 60), (35.5, 13), 90),
    ("J11", "BUTTON",   "Connector_Generic:Conn_01x02", HDR.format(2), ["BTN", "GND"], (170, 102), (46, 13), 90),
    # ---- mounting ----
    ("H1", "M3", "Mechanical:MountingHole", "MountingHole:MountingHole_3.2mm_M3", [], (100, 150), (62.5, 3.5), 0),
    ("H2", "M3", "Mechanical:MountingHole", "MountingHole:MountingHole_3.2mm_M3", [], (115, 150), (3.5, 36.5), 0),
    ("H3", "M3", "Mechanical:MountingHole", "MountingHole:MountingHole_3.2mm_M3", [], (130, 150), (62.5, 36.5), 0),
]
BOARD_W, BOARD_H = 66, 40
PIN_LABELS = {
    "J1":  ["VBUS", "GND", "CC1", "D-", "D+", "CC2"],
    "J7":  ["3V3", "G", "SDA", "SCL", "14", "16", "15", "0", "1", "4", "5"],
    "J8":  ["G", "VCC", "SCL", "SDA"],
    "J12": ["3V3", "G", "SDA", "SCL"],
    "J10": ["VT", "D3", "D2", "D1", "D0", "+V", "G"],
    "J9":  ["3V3", "G", "OUT"],
    "J13": ["3V3", "G", "SIG"],
    "J11": ["16", "G"],
}
NO_CONNECT = {"VT", "NC1", "NC2", "NC3", "NC4"}   # receiver VT, USB CC1 / D- / D+ / CC2: not used


def U(): return str(uuid.uuid4())


def sexp_block(text, start):
    depth = 0
    for i in range(start, len(text)):
        if text[i] == "(": depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0: return text[start:i + 1]
    raise ValueError("unbalanced")


_libcache = {}
def lib_symbol(lib_id):
    lib, name = lib_id.split(":")
    if lib not in _libcache:
        _libcache[lib] = open(f"{KI}/symbols/{lib}.kicad_sym").read()
    t = _libcache[lib]
    i = t.index(f'(symbol "{name}"')
    blk = sexp_block(t, i)
    assert "(extends" not in blk, lib_id
    return blk.replace(f'(symbol "{name}"', f'(symbol "{lib_id}"', 1)


def pins_of(blk):
    pins = {}
    for m in re.finditer(r'\(pin \w+ \w+ \(at ([-\d.]+) ([-\d.]+) ([-\d.]+)\).*?\(number "([^"]+)"', blk, re.S):
        pins[m.group(4)] = (float(m.group(1)), float(m.group(2)), float(m.group(3)))
    return pins


def eff(hide=False, justify=None):
    j = f" (justify {justify})" if justify else ""
    h = " hide" if hide else ""
    return f"(effects (font (size 1.27 1.27)){j}{h})"


root = U()
libs, body = {}, []
pin_uuid = {}
sym_uuid = {}
for ref, val, lib_id, fp, nets, (sx, sy), *_ in PARTS:
    blk = lib_symbol(lib_id); libs[lib_id] = blk
    su = U(); sym_uuid[ref] = su
    pins = pins_of(blk)
    pin_lines = "".join(f'(pin "{n}" (uuid {U()}))' for n in pins)
    body.append(f'''(symbol (lib_id "{lib_id}") (at {sx} {sy} 0) (unit 1) (in_bom yes) (on_board yes) (dnp no) (uuid {su})
  (property "Reference" "{ref}" (at {sx + 2.54} {sy - 3.5} 0) {eff(justify="left")})
  (property "Value" "{val}" (at {sx + 2.54} {sy - 1.5} 0) {eff(justify="left")})
  (property "Footprint" "{fp}" (at {sx} {sy} 0) {eff(hide=True)})
  (property "Datasheet" "~" (at {sx} {sy} 0) {eff(hide=True)})
  {pin_lines}
  (instances (project "{NAME}" (path "/{root}" (reference "{ref}") (unit 1)))))''')
    # a net label (or no-connect flag) on the end of every pin
    for num, net in zip(sorted(pins, key=lambda k: int(k)), nets):
        px, py, pa = pins[num]
        ax, ay = round(sx + px, 3), round(sy - py, 3)
        if net in NO_CONNECT:
            body.append(f"(no_connect (at {ax} {ay}) (uuid {U()}))")
            continue
        ang = (pa + 180) % 360          # label points away from the part
        just = "right" if ang == 180 else "left"
        body.append(f'(label "{net}" (at {ax} {ay} {int(ang)}) (fields_autoplaced) {eff(justify=just)} (uuid {U()}))')

notes = [
    "Phoenix Mizuki wiring hub v0.2 (compact, 66 x 40 mm). Net labels with the same name are connected.",
    "+5V / GND: 1.5 mm traces plus GND pours. 3.3V and signals: 0.3 mm is plenty.",
    "J1: USB-C breakout (VBUS, GND, CC1, D-, D+, CC2). Its own 5.1k CC resistors ask the power bank for 5V.",
    "J7 TEENSY pins go to: +3V3 = shield 3V, GND = shield GND, SDA = 18, SCL = 19, MIC = 14,",
    "BTN = 16, BOOP = 15, RX_D0 = 0, RX_D1 = 1, RX_D2 = 4, RX_D3 = 5.",
    "J10 matches the RX480-E pin order (VT, D3, D2, D1, D0, +V, GND): the receiver can plug straight in.",
    "J8 assumes the OLED order GND, VCC, SCL, SDA. Check yours: some modules swap GND and VCC.",
]
for i, n in enumerate(notes):
    body.append(f'(text "{n}" (at 20 {165 + i * 5} 0) {eff(justify="left")} (uuid {U()}))')

sch = f'''(kicad_sch (version 20230121) (generator eeschema)
  (uuid {root})
  (paper "A4")
  (title_block (title "Phoenix Mizuki wiring hub") (rev "0.2"))
  (lib_symbols
{chr(10).join(libs.values())}
  )
{chr(10).join(body)}
  (sheet_instances (path "/" (page "1")))
)
'''
open(f"{NAME}.kicad_sch", "w").write(sch)

# ---------------- board ----------------
board = pcbnew.BOARD()
nets = {}
def net(name):
    if name not in nets:
        ni = pcbnew.NETINFO_ITEM(board, '/' + name); board.Add(ni); nets[name] = ni   # same names the schematic gives its labels
    return nets[name]

mm = pcbnew.FromMM
for ref, val, lib_id, fp_id, pnets, _sp, (bx, by), rot in PARTS:
    lib, name = fp_id.split(":")
    fp = pcbnew.FootprintLoad(f"{KI}/footprints/{lib}.pretty", name)
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    fp.SetReference(ref); fp.SetValue(val)
    fp.SetPath(pcbnew.KIID_PATH(f"/{sym_uuid[ref]}"))
    fp.SetPosition(pcbnew.VECTOR2I(mm(bx), mm(by)))
    if rot: fp.SetOrientationDegrees(rot)
    for pad in fp.Pads():
        n = pad.GetNumber()
        if n.isdigit() and int(n) <= len(pnets):
            nn = pnets[int(n) - 1]
            if nn not in NO_CONNECT: pad.SetNet(net(nn))
    board.Add(fp)
    if not ref.startswith("H"):                       # readable name on the silkscreen instead of "J8"
        fp.Reference().SetVisible(False)
        t = pcbnew.PCB_TEXT(board); t.SetText(val.replace(" 10V", "")); t.SetLayer(pcbnew.F_SilkS)
        t.SetTextSize(pcbnew.VECTOR2I(mm(1.0), mm(1.0))); t.SetTextThickness(mm(0.15))
        npads = len(fp.Pads())
        if lib.startswith("TerminalBlock"):
            t.SetPosition(pcbnew.VECTOR2I(mm(bx + 1.75), mm(by - 4.8)))
        elif ref.startswith("C"):
            t.SetPosition(pcbnew.VECTOR2I(mm(1.3), mm(by))); t.SetTextAngleDegrees(90)
        elif rot == 90:                               # header lying along x: name under its pin labels
            t.SetPosition(pcbnew.VECTOR2I(mm(bx + (npads - 1) * 1.27), mm(by + 4.6)))
        else:                                         # header standing along y: name beside its pin labels, sideways
            t.SetPosition(pcbnew.VECTOR2I(mm(bx - 6.6), mm(by + (npads - 1) * 1.27))); t.SetTextAngleDegrees(90)
        # tiny name on every pin, so it can be wired without the schematic
        for i, pl in enumerate(PIN_LABELS.get(ref, [])):
            q = pcbnew.PCB_TEXT(board); q.SetText(pl); q.SetLayer(pcbnew.F_SilkS)
            q.SetTextSize(pcbnew.VECTOR2I(mm(0.7), mm(0.7))); q.SetTextThickness(mm(0.12))
            if rot == 90:
                q.SetPosition(pcbnew.VECTOR2I(mm(bx + i * 2.54), mm(by + 2.5)))
            else:
                q.SetPosition(pcbnew.VECTOR2I(mm(bx - 2.0), mm(by + i * 2.54))); q.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_RIGHT)
            board.Add(q)
        board.Add(t)

# outline with rounded corners
def seg(x0, y0, x1, y1):
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(pcbnew.VECTOR2I(mm(x0), mm(y0))); s.SetEnd(pcbnew.VECTOR2I(mm(x1), mm(y1)))
    s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); board.Add(s)
seg(0, 0, BOARD_W, 0); seg(BOARD_W, 0, BOARD_W, BOARD_H); seg(BOARD_W, BOARD_H, 0, BOARD_H); seg(0, BOARD_H, 0, 0)

# a wider default track for power: net class "Power"

txt = pcbnew.PCB_TEXT(board); txt.SetText("PHOENIX MIZUKI HUB v0.2"); txt.SetLayer(pcbnew.F_SilkS)
txt.SetPosition(pcbnew.VECTOR2I(mm(34), mm(23))); txt.SetTextSize(pcbnew.VECTOR2I(mm(1.4), mm(1.4))); board.Add(txt)
note = pcbnew.PCB_TEXT(board); note.SetText("SCREW TERMINALS: SQUARE PAD = +5V"); note.SetLayer(pcbnew.F_SilkS)
note.SetPosition(pcbnew.VECTOR2I(mm(34), mm(27))); note.SetTextSize(pcbnew.VECTOR2I(mm(1.0), mm(1.0))); note.SetTextThickness(mm(0.15)); board.Add(note)
board.Save(f"{NAME}.kicad_pcb")

pro = {"meta": {"filename": f"{NAME}.kicad_pro", "version": 1},
       "net_settings": {"classes": [{"name": "Default", "track_width": 0.3, "clearance": 0.2, "via_diameter": 0.8, "via_drill": 0.4},
                                    {"name": "Power", "track_width": 1.5, "clearance": 0.3, "via_diameter": 1.2, "via_drill": 0.6}],
                        "netclass_patterns": [{"netclass": "Power", "pattern": "/+5V"}, {"netclass": "Power", "pattern": "/GND"}],
                        "meta": {"version": 3}}}
json.dump(pro, open(f"{NAME}.kicad_pro", "w"), indent=2)
print("wrote", NAME)

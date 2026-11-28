#!/usr/bin/env python3
"""make_hub.py: builds the Phoenix Mizuki wiring hub v0.3 KiCad project.

v0.3 = the v0.2 power/peripheral hub with a SmartLED Shield for Teensy 4 (V5) built in.
The shield circuit is copied from Pixelmatix's open source design (CC BY-SA,
github.com/pixelmatix/SmartMatrix, extras/hardware/Teensy4) with its default jumper
settings hard-wired, so SmartMatrix and ProtoFace run unchanged:
  JP2 default: Teensy 4 -> APA102 clock buffer      JP3 default: Teensy 5 -> APA102 data buffer
  JP4 default: Teensy 7 -> panel clock buffer       JP5 open: Teensy VIN fed from 5V through D1
  JP1 open, R1 47k fitted: APA102 buffers always on  C5 (optional bulk cap): replaced by the 470uF C1
The Teensy plugs into two 1x14 sockets. Every Teensy pin is also brought out to a spare
1x14 row beside it (like the shield's expansion rows). Pins the panel uses are marked with a line.
"""
import re, uuid, json
import pcbnew

KI = "/usr/share/kicad"
NAME = "WiringHub"
REV = "0.3"
HDR = "Connector_PinHeader_2.54mm:PinHeader_1x{:02d}_P2.54mm_Vertical"
SOCK = "Connector_PinSocket_2.54mm:PinSocket_1x14_P2.54mm_Vertical"
SCREW = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_PT-1,5-2-3.5-H_1x02_P3.50mm_Horizontal"
TB = "Connector:Screw_Terminal_01x02"
W, H = 88, 64
TY = H - 5.5                       # screw terminal pad row, wire openings face the bottom edge

# ---------- Teensy 4.0, top view with USB on the left ----------
# top row (left to right):    VIN GND 3V3 23 22 21 20 19 18 17 16 15 14 13
# bottom row (left to right): GND 0 1 2 3 4 5 6 7 8 9 10 11 12
TX = 3.2                            # x of the pins at the USB end
ROW_T, ROW_B = 7.2, 7.2 + 15.24     # socket rows (0.6" apart)
BRK = 4.0                           # spare row distance outside each socket row
TOP_NETS = ["VIN", "GND", "+3V3", "P23", "P22", "P21", "P20", "SCL", "SDA", "P17", "BTN", "BOOP", "MIC", "B_B2"]
TOP_LBL  = ["VIN", "G", "3V3", "23", "22", "21", "20", "19", "18", "17", "16", "15", "14", "13"]
BOT_NETS = ["GND", "RX_D0", "RX_D1", "B_OE", "B_LAT", "RX_D2", "RX_D3", "B_R1", "B_CLK", "P8", "B_G1", "B_B1", "B_G2", "B_R2"]
BOT_LBL  = ["G", "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12"]
PANEL_PINS = {"13", "2", "3", "6", "7", "9", "10", "11", "12"}   # used by SmartMatrix: marked with a line on the board

# ---------- shield chips (pin 1..N) ----------
U1_NETS = ["VIN", "VIN", "B_R2", "B_B2", "B_R1", "B_G1", "B_B1", "B_G2", "B_LAT", "GND",          # 74AHCT245
           "P_LAT", "P_G2", "P_B1", "P_G1", "P_R1", "P_B2", "P_R2", "NC", "GND", "VIN"]
U1_PINS = ["DIR", "A1", "A2", "A3", "A4", "A5", "A6", "A7", "A8", "GND",
           "B8", "B7", "B6", "B5", "B4", "B3", "B2", "B1", "~OE", "VCC"]
U2_NETS = ["GND", "NC", "P_R2", "P_R2", "P_D", "NC", "P_R1", "P_R1", "P_A", "GND",               # 74AHCT374
           "B_LAT", "P_B", "P_G1", "P_B1", "P_C", "P_E", "P_G2", "P_G2", "NC", "VIN"]
U2_PINS = ["~OE", "1Q", "1D", "2D", "2Q", "3Q", "3D", "4D", "4Q", "GND",
           "CLK", "5Q", "5D", "6D", "6Q", "7Q", "7D", "8D", "8Q", "VCC"]
U3_NETS = ["VIN", "B_OE", "P_OE", "B_CLK", "VIN", "P_CLK", "GND",                                # 74AHCT08
           "APA_CLK", "RX_D2", "LED_EN", "APA_DAT", "RX_D3", "LED_EN", "VIN"]
U3_PINS = ["1A", "1B", "1Y", "2A", "2B", "2Y", "GND", "3Y", "3A", "3B", "4Y", "4A", "4B", "VCC"]
HUB75_NETS = ["P_R1", "P_G1", "P_B1", "GND", "P_R2", "P_G2", "P_B2", "P_E",
              "P_A", "P_B", "P_C", "P_D", "P_CLK", "P_LAT", "P_OE", "GND"]

# custom symbols (name -> pin names, left pins, right pins)
CUSTOM = {
    "74AHCT245": (U1_PINS, [1, 2, 3, 4, 5, 6, 7, 8, 9, 19, 20, 10], [18, 17, 16, 15, 14, 13, 12, 11]),
    "74AHCT374": (U2_PINS, [3, 4, 7, 8, 13, 14, 17, 18, 11, 1, 20, 10], [2, 5, 6, 9, 12, 15, 16, 19]),
    "74AHCT08":  (U3_PINS, [1, 2, 4, 5, 9, 10, 12, 13, 14, 7], [3, 6, 8, 11]),
}

PARTS = [
    # ref, value, symbol, footprint, nets (pin order), schematic pos, board pos, board rotation
    # ---- Teensy sockets and spare rows ----
    ("J14", "TEENSY TOP", "Connector_Generic:Conn_01x14", SOCK, TOP_NETS, (40, 40), (TX, ROW_T), 90),
    ("J15", "TEENSY BOT", "Connector_Generic:Conn_01x14", SOCK, BOT_NETS, (40, 90), (TX, ROW_B), 90),
    ("J16", "SPARE TOP",  "Connector_Generic:Conn_01x14", HDR.format(14), TOP_NETS, (80, 40), (TX, ROW_T - BRK), 90),
    ("J17", "SPARE BOT",  "Connector_Generic:Conn_01x14", HDR.format(14), BOT_NETS, (80, 90), (TX, ROW_B + BRK), 90),
    # ---- the shield circuit ----
    ("U1", "74AHCT245", "WiringHub:74AHCT245", "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm", U1_NETS, (140, 40), (53, 9.5), 0),
    ("U2", "74AHCT374", "WiringHub:74AHCT374", "Package_SO:TSSOP-20_4.4x6.5mm_P0.65mm", U2_NETS, (140, 90), (53, 22.5), 0),
    ("U3", "74AHCT08",  "WiringHub:74AHCT08",  "Package_SO:TSSOP-14_4.4x5mm_P0.65mm", U3_NETS, (200, 40), (65, 16), 0),
    ("C2", "0.1uF", "Device:C", "Capacitor_SMD:C_0603_1608Metric", ["VIN", "GND"], (200, 75), (58.5, 5), 90),
    ("C3", "0.1uF", "Device:C", "Capacitor_SMD:C_0603_1608Metric", ["VIN", "GND"], (210, 75), (58.5, 27), 90),
    ("C4", "0.1uF", "Device:C", "Capacitor_SMD:C_0603_1608Metric", ["VIN", "GND"], (220, 75), (65, 9.5), 0),
    ("C5", "10uF",  "Device:C", "Capacitor_SMD:C_0805_2012Metric", ["VIN", "GND"], (230, 75), (46, 16), 90),
    ("D1", "MBR0520", "Device:D_Schottky", "Diode_SMD:D_SOD-123", ["VIN", "+5V"], (200, 95), (46, 28.5), 0),
    ("R1", "47k", "Device:R", "Resistor_SMD:R_0603_1608Metric", ["+3V3", "LED_EN"], (220, 95), (65, 23), 0),
    ("J18", "HUB75 OUT", "Connector_Generic:Conn_02x08_Odd_Even", "Connector_IDC:IDC-Header_2x08_P2.54mm_Vertical",
        HUB75_NETS, (260, 40), (78, 6.5), 0),
    ("J19", "APA102", "Connector_Generic:Conn_01x04", HDR.format(4), ["+5V", "APA_DAT", "APA_CLK", "GND"], (260, 95), (49, 33), 90),
    # ---- power in and 5V outputs ----
    ("J1",  "USB-C IN", "Connector_Generic:Conn_01x06", HDR.format(6), ["+5V", "GND", "NC1", "NC2", "NC3", "NC4"], (40, 140), (84.5, 34), 0),
    ("C1",  "470uF 10V", "Device:C_Polarized", "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm", ["+5V", "GND"], (70, 140), (3.6, 53), 0),
    ("J2",  "PANEL 1", TB, SCREW, ["+5V", "GND"], (100, 140), (14, TY), 0),
    ("J3",  "PANEL 2", TB, SCREW, ["+5V", "GND"], (100, 155), (24.5, TY), 0),
    ("J5",  "EARS",    TB, SCREW, ["+5V", "GND"], (100, 170), (35, TY), 0),
    ("J6",  "FAN",     TB, SCREW, ["+5V", "GND"], (100, 185), (45.5, TY), 0),
    # ---- 3.3V parts ----
    ("J10", "RECEIVER", "Connector_Generic:Conn_01x07", HDR.format(7),
        ["VT", "RX_D3", "RX_D2", "RX_D1", "RX_D0", "+3V3", "GND"], (170, 140), (4, 33), 90),
    ("J9",  "MIC",    "Connector_Generic:Conn_01x03", HDR.format(3), ["+3V3", "GND", "MIC"], (170, 160), (24, 33), 90),
    ("J13", "BOOP",   "Connector_Generic:Conn_01x03", HDR.format(3), ["+3V3", "GND", "BOOP"], (170, 175), (33, 33), 90),
    ("J11", "BUTTON", "Connector_Generic:Conn_01x02", HDR.format(2), ["BTN", "GND"], (170, 190), (42, 33), 90),
    ("J8",  "OLED",   "Connector_Generic:Conn_01x04", HDR.format(4), ["GND", "+3V3", "SCL", "SDA"], (220, 140), (16, 42), 90),
    ("J12", "I2C",    "Connector_Generic:Conn_01x04", HDR.format(4), ["+3V3", "GND", "SDA", "SCL"], (220, 160), (28, 42), 90),
    # ---- mounting ----
    ("H1", "M3", "Mechanical:MountingHole", "MountingHole:MountingHole_3.2mm_M3", [], (100, 210), (41.5, 4), 0),
    ("H2", "M3", "Mechanical:MountingHole", "MountingHole:MountingHole_3.2mm_M3", [], (115, 210), (70, 42), 0),
    ("H3", "M3", "Mechanical:MountingHole", "MountingHole:MountingHole_3.2mm_M3", [], (130, 210), (84, 59.5), 0),
]
PIN_LABELS = {
    "J1":  ["VBUS", "GND", "CC1", "D-", "D+", "CC2"],
    "J8":  ["G", "VCC", "SCL", "SDA"],
    "J12": ["3V3", "G", "SDA", "SCL"],
    "J10": ["VT", "D3", "D2", "D1", "D0", "+V", "G"],
    "J9":  ["3V3", "G", "OUT"],
    "J13": ["3V3", "G", "SIG"],
    "J11": ["16", "G"],
    "J19": ["5V", "DAT", "CLK", "G"],
}
NO_CONNECT = {"VT", "NC1", "NC2", "NC3", "NC4", "NC"}
SILK = 0.8      # board house minimum text height
SILK_T = 0.15


def U(): return str(uuid.uuid4())


def sexp_block(text, start):
    depth = 0
    for i in range(start, len(text)):
        if text[i] == "(": depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0: return text[start:i + 1]
    raise ValueError("unbalanced")


def fnt(): return "(effects (font (size 1.27 1.27)))"


def custom_symbol(name, full):
    """a plain box symbol for one of the shield chips, pins on both sides"""
    pnames, left, right = CUSTOM[name]
    n = max(len(left), len(right))
    top = (n - 1) * 2.54 / 2
    pins = []
    for i, p in enumerate(left):
        pins.append(f'(pin passive line (at -12.7 {top - i * 2.54:.2f} 0) (length 2.54) (name "{pnames[p - 1]}" {fnt()}) (number "{p}" {fnt()}))')
    for i, p in enumerate(right):
        pins.append(f'(pin passive line (at 12.7 {top - i * 2.54:.2f} 180) (length 2.54) (name "{pnames[p - 1]}" {fnt()}) (number "{p}" {fnt()}))')
    y0, y1 = top + 2.54, top - n * 2.54
    return f'''(symbol "{full}" (in_bom yes) (on_board yes)
  (property "Reference" "U" (at 0 {y0 + 1.5:.2f} 0) {fnt()})
  (property "Value" "{name}" (at 0 {y1 - 1.5:.2f} 0) {fnt()})
  (property "Footprint" "" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
  (property "Datasheet" "~" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))
  (symbol "{name}_0_1" (rectangle (start -10.16 {y0:.2f}) (end 10.16 {y1:.2f}) (stroke (width 0.254) (type default)) (fill (type background))))
  (symbol "{name}_1_1" {" ".join(pins)}))'''


_libcache = {}
def lib_symbol(lib_id):
    lib, name = lib_id.split(":")
    if lib == "WiringHub":
        return custom_symbol(name, lib_id)
    if lib not in _libcache:
        _libcache[lib] = open(f"{KI}/symbols/{lib}.kicad_sym").read()
    t = _libcache[lib]
    blk = sexp_block(t, t.index(f'(symbol "{name}"'))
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


# ---------------- schematic ----------------
root = U()
libs, body, sym_uuid = {}, [], {}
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
    for num, net in zip(sorted(pins, key=lambda k: int(k)), nets):
        px, py, pa = pins[num]
        ax, ay = round(sx + px, 3), round(sy - py, 3)
        if net in NO_CONNECT:
            body.append(f"(no_connect (at {ax} {ay}) (uuid {U()}))")
            continue
        ang = (pa + 180) % 360
        just = "right" if ang == 180 else "left"
        body.append(f'(label "{net}" (at {ax} {ay} {int(ang)}) (fields_autoplaced) {eff(justify=just)} (uuid {U()}))')

notes = [
    f"Phoenix Mizuki wiring hub v{REV} ({W} x {H} mm): v0.2 hub plus a built-in SmartLED Shield for Teensy 4 (V5).",
    "Shield circuit from Pixelmatix SmartLED Shield V5 (CC BY-SA, github.com/pixelmatix/SmartMatrix), default jumpers hard-wired.",
    "U1 74AHCT245 lifts the Teensy's 3.3V panel signals to 5V. U2 74AHCT374 latches row address A-E from the data lines.",
    "U3 74AHCT08: gate 1 = panel OE, gate 2 = panel CLK (Teensy 7), gates 3/4 = APA102 buffers (Teensy 4/5, enabled by R1).",
    "D1 feeds Teensy VIN and the chips from +5V, and stops USB power flowing back into the panels.",
    "J14/J15 = Teensy sockets (USB toward the board edge). J16/J17 = spare rows: every Teensy pin, panel pins marked with a line.",
    "Peripherals as v0.2: SDA 18, SCL 19, MIC 14, BTN 16, BOOP 15, receiver D0..D3 = 0, 1, 4, 5. Free: 8, 17, 20, 21, 22, 23.",
]
for i, n in enumerate(notes):
    body.append(f'(text "{n}" (at 20 {230 + i * 5} 0) {eff(justify="left")} (uuid {U()}))')

sch = f'''(kicad_sch (version 20230121) (generator eeschema)
  (uuid {root})
  (paper "A3")
  (title_block (title "Phoenix Mizuki wiring hub") (rev "{REV}"))
  (lib_symbols
{chr(10).join(libs.values())}
  )
{chr(10).join(body)}
  (sheet_instances (path "/" (page "1")))
)
'''
open(f"{NAME}.kicad_sch", "w").write(sch)

# project symbol library, so the schematic finds the three chip symbols
syms = "\n".join(custom_symbol(n, n) for n in CUSTOM)
open(f"{NAME}.kicad_sym", "w").write(f"(kicad_symbol_lib (version 20220914) (generator make_hub)\n{syms}\n)\n")
open("sym-lib-table", "w").write('(sym_lib_table\n  (lib (name "WiringHub")(type "KiCad")(uri "${KIPRJMOD}/WiringHub.kicad_sym")(options "")(descr "shield chips"))\n)\n')

# ---------------- board ----------------
board = pcbnew.BOARD()
nets = {}
def net(name):
    if name not in nets:
        ni = pcbnew.NETINFO_ITEM(board, '/' + name); board.Add(ni); nets[name] = ni
    return nets[name]

mm = pcbnew.FromMM
V = lambda x, y: pcbnew.VECTOR2I(mm(x), mm(y))


def text(s, x, y, size=SILK, angle=0, just=None, layer=pcbnew.F_SilkS):
    t = pcbnew.PCB_TEXT(board); t.SetText(s); t.SetLayer(layer)
    t.SetTextSize(V(size, size)); t.SetTextThickness(mm(max(SILK_T, size * 0.15)))
    t.SetPosition(V(x, y))
    if angle: t.SetTextAngleDegrees(angle)
    if just == "right": t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    if just == "left": t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    board.Add(t); return t


def silk_line(x0, y0, x1, y1, w=0.15):
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(V(x0, y0)); s.SetEnd(V(x1, y1)); s.SetLayer(pcbnew.F_SilkS); s.SetWidth(mm(w)); board.Add(s)


for ref, val, lib_id, fp_id, pnets, _sp, (bx, by), rot in PARTS:
    lib, name = fp_id.split(":")
    fp = pcbnew.FootprintLoad(f"{KI}/footprints/{lib}.pretty", name)
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    fp.SetReference(ref); fp.SetValue(val)
    fp.SetPath(pcbnew.KIID_PATH(f"/{sym_uuid[ref]}"))
    fp.SetPosition(V(bx, by))
    if rot: fp.SetOrientationDegrees(rot)
    for pad in fp.Pads():
        n = pad.GetNumber()
        if n.isdigit() and int(n) <= len(pnets):
            nn = pnets[int(n) - 1]
            if nn not in NO_CONNECT: pad.SetNet(net(nn))
    for item in (fp.Reference(), fp.Value()):          # every footprint text at least 0.8 mm
        item.SetTextSize(V(SILK, SILK)); item.SetTextThickness(mm(SILK_T))
    board.Add(fp)
    npads = len(fp.Pads())
    if ref[0] in "UCDR" and lib != "Capacitor_THT":    # small SMD parts: keep the ref, it is what the assembly drawing uses
        continue
    if ref.startswith("H"):
        fp.Reference().SetVisible(False); continue
    fp.Reference().SetVisible(False)
    if ref in ("J16", "J17"):                           # spare rows: no outline, it would crowd the pin labels
        for g in list(fp.GraphicalItems()):
            if g.GetLayer() == pcbnew.F_SilkS: fp.Remove(g)
    if ref in ("J14", "J15", "J16", "J17"):
        continue                                        # labelled below
    if lib.startswith("TerminalBlock"):
        text(val, bx + 1.75, by - 4.8, 1.0)
    elif lib == "Capacitor_THT":
        text("470uF", bx + 1.75, by + 5.4, 1.0)
    elif lib == "Connector_IDC":
        text("HUB75 OUT", bx + 1.27, by + 24.6, 1.0)      # under the box header's outline (ribbon to panel 1)
    elif rot == 90:
        text(val, bx + (npads - 1) * 1.27, by + 4.6, 1.0)
    else:
        text(val, bx - 6.6, by + (npads - 1) * 1.27, 1.0, angle=90)
    for i, pl in enumerate(PIN_LABELS.get(ref, [])):
        if rot == 90: text(pl, bx + i * 2.54, by + 2.5)
        else:         text(pl, bx - 2.0, by + i * 2.54, just="right")

# Teensy pin labels between each socket row and its spare row, panel pins marked
for row_y, lbls, ly in ((ROW_T, TOP_LBL, ROW_T - 2.0), (ROW_B, BOT_LBL, ROW_B + 2.0)):
    for i, pl in enumerate(lbls):
        x = TX + i * 2.54
        text(pl, x, ly)
        if pl in PANEL_PINS:
            uy = ly + (0.6 if row_y == ROW_B else -0.6)   # line on the side away from the socket
            silk_line(x - 0.9, uy, x + 0.9, uy, 0.12)
text("TEENSY 4.0", TX + 16.5, (ROW_T + ROW_B) / 2 - 1.5, 1.4)
text("USB THIS END", TX + 16.5, (ROW_T + ROW_B) / 2 + 1.0, 1.0)
silk_line(TX + 9.6, (ROW_T + ROW_B) / 2 + 1.0, TX + 7.0, (ROW_T + ROW_B) / 2 + 1.0)      # arrow toward the USB end
silk_line(TX + 7.0, (ROW_T + ROW_B) / 2 + 1.0, TX + 7.8, (ROW_T + ROW_B) / 2 + 0.4)
silk_line(TX + 7.0, (ROW_T + ROW_B) / 2 + 1.0, TX + 7.8, (ROW_T + ROW_B) / 2 + 1.6)
text("LINED = PANEL PIN", TX + 16.5, (ROW_T + ROW_B) / 2 + 3.4, 0.8)

# outline
def seg(x0, y0, x1, y1):
    s = pcbnew.PCB_SHAPE(board); s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(V(x0, y0)); s.SetEnd(V(x1, y1)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); board.Add(s)
seg(0, 0, W, 0); seg(W, 0, W, H); seg(W, H, 0, H); seg(0, H, 0, 0)

text(f"PHOENIX MIZUKI HUB v{REV}", 64, 50, 1.4)
text("SCREW TERMINALS: SQUARE PAD = +5V", 64, 53, 0.8)
text("SHIELD CIRCUIT: PIXELMATIX CC BY-SA", 64, 55, 0.8)
board.Save(f"{NAME}.kicad_pcb")

pro = {"meta": {"filename": f"{NAME}.kicad_pro", "version": 1},
       "net_settings": {"classes": [{"name": "Default", "track_width": 0.25, "clearance": 0.2, "via_diameter": 0.7, "via_drill": 0.35},
                                    {"name": "Power", "track_width": 1.5, "clearance": 0.2, "via_diameter": 1.2, "via_drill": 0.6},
                                    {"name": "Logic5V", "track_width": 0.4, "clearance": 0.2, "via_diameter": 0.8, "via_drill": 0.4}],
                        "netclass_patterns": [{"netclass": "Power", "pattern": "/+5V"}, {"netclass": "Power", "pattern": "/GND"},
                                              {"netclass": "Logic5V", "pattern": "/VIN"}, {"netclass": "Logic5V", "pattern": "/+3V3"}],
                        "meta": {"version": 3}}}
json.dump(pro, open(f"{NAME}.kicad_pro", "w"), indent=2)
print("wrote", NAME, "v" + REV)

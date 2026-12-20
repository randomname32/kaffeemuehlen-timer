# Zeichnet den Bauplan der Hauptplatine v2b auf 5 × 7 (bauplan.svg/.png) und schreibt MASSE.md + pinbelegung.md.
#   python3 plan5.py [placement.json]
import os, sys, math, shutil, subprocess
import gen5 as G

PL, PINS, ORDER = G.load(sys.argv[1] if len(sys.argv) > 1 else G.PLACEFILE)
B, WI, FAILS, OCC = G.route(PL, PINS, ORDER)
assert not FAILS, FAILS
SEGS = G.segments(B)
NETS = G.make_nets(PINS)
ROWL = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'
S = 10.0                                   # px je mm
BW, BH = (G.BOARD[2] - G.BOARD[0]) * S, (G.BOARD[3] - G.BOARD[1]) * S
PAN = [(110, 150), (110 + BW + 150, 150)]
W, H = int(PAN[1][0] + BW + 560), int(150 + BH + 190)
NETCOL = {'GND': '#222', '3V3': '#c0392b', 'BAT_SW': '#d35400', 'BAT_RAW': '#e67e22', 'DISP_VCC': '#8e44ad',
          'VSENSE': '#b8860b', 'GATE': '#7d3c98'}
SIGCOL = ['#1f5fbf', '#138d75', '#2e86c1', '#117864', '#5b2c6f', '#1a5276', '#0e6655', '#6c3483', '#196f3d']
for i, n in enumerate(sorted(n for n in NETS if n not in NETCOL)): NETCOL[n] = SIGCOL[i % len(SIGCOL)]
SIGOF = {p: s for s, p in PINS.items() if s != '_J1'}
J1SIG = PINS.get('_J1', G.DISP_NAMES)
SIGOF_ITEMS = [(k, v) for k, v in PINS.items() if k != '_J1']

out = []; A = out.append


def X(view, x):
    return PAN[view][0] + ((x - G.BOARD[0]) if view == 0 else (G.BOARD[2] - x)) * S
def Y(view, z):
    return PAN[view][1] + (z - G.BOARD[1]) * S
def hp(view, n):
    return X(view, G.gx(n[0])), Y(view, G.gz(n[1]))
def hole_name(n):
    return f'{G.COLL[n[0]]}{n[1] + 1}'
def rect(view, r, **kw):
    x0, x1 = sorted((X(view, r[0]), X(view, r[2])))
    attrs = ' '.join(f'{k.replace("_", "-")}="{v}"' for k, v in kw.items())
    A(f'<rect x="{x0:.1f}" y="{Y(view, r[1]):.1f}" width="{x1 - x0:.1f}" height="{(r[3] - r[1]) * S:.1f}" {attrs}/>')
def text(x, y, s, size=12, anchor='start', fill='#000', bold=False, halo=False):
    A(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" fill="{fill}"'
      + (' font-weight="bold"' if bold else '') + (' stroke="white" stroke-width="3" paint-order="stroke"' if halo else '') + f'>{s}</text>')


A(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="DejaVu Sans, Arial" font-size="13">')
A('<rect width="100%" height="100%" fill="white"/>')
n_unten = sum(1 for s in SEGS if s[1] == 'unten'); n_oben = len(SEGS) - n_unten
text(W / 2, 36, f'Hauptplatine v2b auf 5 × 7 (Gehäuse V2, schräg) – Lochraster 2,54 mm, {G.COLS} × {G.ROWS} Löcher, '
     f'{BW / S:.1f} × {BH / S:.1f} mm', 24, 'middle', bold=True)
text(W / 2, 62, f'Doppelseitig durchkontaktiertes Lochraster. Display per Kabel an J1, XIAO und alle Stecker unten. {n_unten} gerade Brückenstücke unten, '
     f'{n_oben} oben, {len(WI)} isolierte Drähte. Rückwand (USB-C) oben.', 14, 'middle', fill='#555')


def board(view, title):
    ox, oy = PAN[view]
    text(ox, oy - 62, title, 18, bold=True, fill='#1f5fbf')
    rect(view, G.BOARD, fill='#dcb67a', stroke='#8a6d3b', stroke_width=2)   # 70 × 50 mit zwei Kerben hinten
    for name, *n in G.NOTCHES:
        side = n[0] <= G.BOARD[0]          # Kerbe an der linken kurzen Seite, sonst hinten
        rect(view, (n[0] - 0.3, n[1], n[2], n[3]) if side else (n[0], n[1] - 0.3, n[2], n[3]),
             fill='white', stroke='#8a6d3b', stroke_width=2, stroke_dasharray='4 3')
        if side:
            tx, ty = (X(view, n[0]) + X(view, n[2])) / 2, Y(view, (n[1] + n[3]) / 2)
            A(f'<text x="{tx:.1f}" y="{ty:.1f}" font-size="10" text-anchor="middle" dominant-baseline="central" fill="#8a6d3b" font-weight="bold" '
              f'transform="rotate(-90 {tx:.1f} {ty:.1f})">Kerbe {name}</text>')
        else:
            text((X(view, n[0]) + X(view, n[2])) / 2, Y(view, n[1]) + 14, f'Kerbe {name}', 10, 'middle', fill='#8a6d3b', bold=True)
    for cx, cz in ((G.BOARD[0] + 2, G.BOARD[1] + 2), (G.BOARD[2] - 2, G.BOARD[1] + 2), (G.BOARD[0] + 2, G.BOARD[3] - 2), (G.BOARD[2] - 2, G.BOARD[3] - 2)):
        A(f'<circle cx="{X(view, cx):.1f}" cy="{Y(view, cz):.1f}" r="10" fill="none" stroke="#7a5c30" stroke-width="1.5"/>')
    if view == 0:   # Gehäusebereiche zur Orientierung
        for x0, z0, x1, z1, side, h, name in G.ZONES:
            if side == 'oben' and name != 'Display':
                r = (max(x0, G.BOARD[0]), max(z0, G.BOARD[1]), min(x1, G.BOARD[2]), min(z1, G.BOARD[3]))
                rect(view, r, fill='none', stroke='#9b59b6', stroke_width=1.2, stroke_dasharray='5 4')
                text(X(view, r[2]) - 4, Y(view, r[1]) + 12, f'unter {name}: oben ≤ {h} mm', 10, 'end', fill='#7d3c98', halo=True)
    for c in range(G.COLS):
        text(X(view, G.gx(c)), oy - 16, G.COLL[c], 11, 'middle', fill='#444', bold=True)
    for r in range(G.ROWS):
        lx = PAN[view][0] - 14 if view == 0 else PAN[view][0] + BW + 14
        text(lx, Y(view, G.gz(r)) + 4, r + 1, 10, 'middle', fill='#666')
    for c in range(G.COLS):
        for r in range(G.ROWS):
            if (c, r) in G.BLOCK: continue
            x, y = hp(view, (c, r))
            A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.6" fill="#b08850" stroke="#7a5c30"/><circle cx="{x:.1f}" cy="{y:.1f}" r="1.6" fill="#4a3820"/>')
    for (pn_, x, z) in G.PILLARS:
        A(f'<circle cx="{X(view, x):.1f}" cy="{Y(view, z):.1f}" r="{2.0 * S:.1f}" fill="#f4ecdc" stroke="#999" stroke-dasharray="3 3"/>')
        A(f'<circle cx="{X(view, x):.1f}" cy="{Y(view, z):.1f}" r="{1.1 * S:.1f}" fill="white" stroke="#555" stroke-width="2"/>')
        text(X(view, x), Y(view, z) + 4, pn_, 9, 'middle', fill='#555', bold=True)


def bridges(view, side, col):
    for net, s, a, b in SEGS:
        if s != side: continue
        (x1, y1), (x2, y2) = hp(view, a), hp(view, b)
        A(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{col}" stroke-width="8" stroke-linecap="round" stroke-opacity="0.85"/>')


def wires(view, side):
    for i, (net, p, q, s) in enumerate(WI):
        if s != side: continue
        (x1, y1), (x2, y2) = hp(view, p), hp(view, q)
        col = NETCOL[net]
        A(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="white" stroke-width="6" stroke-linecap="round"/>')
        A(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{col}" stroke-width="3.2" stroke-linecap="round"/>')
        for x, y in ((x1, y1), (x2, y2)): A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.5" fill="{col}"/>')
        mx, my = (x1 + x2) / 2, (y1 + y2) / 2
        A(f'<rect x="{mx - 8:.1f}" y="{my - 8:.1f}" width="16" height="15" rx="3" fill="white" stroke="{col}"/>')
        text(mx, my + 4, i + 1, 10, 'middle', fill=col, bold=True)


def pinlabel(ref, pin):
    nm = G.PARTS[ref][3][int(pin) - 1]
    if ref == 'U1':
        s = SIGOF.get(int(pin))
        return f'{nm}' + (f' {s}' if s else '')
    if ref == 'J1':
        return J1SIG[int(pin) - 1]
    return nm


def draw_part(view, ref, solid):
    kind, val, side, pn = G.PARTS[ref]
    nodes = G.pad_nodes(ref, PL)
    pts = [hp(view, nodes[str(i + 1)]) for i in range(len(nodes))]
    (ax, ay), (bx, by) = pts[0], pts[-1]
    mx, my = (ax + bx) / 2, (ay + by) / 2
    horiz = abs(bx - ax) >= abs(by - ay)
    br = G.body_rect(ref, PL)
    if not solid:     # Teil auf der anderen Seite: nur Umriss
        rect(view, br, fill='none', stroke='#2d6a4f' if ref == 'U1' else '#555', stroke_width=1.6, stroke_dasharray='6 4', rx=4)
        if ref == 'U1':
            text(X(view, (br[0] + br[2]) / 2), Y(view, (br[1] + br[3]) / 2) + 4, 'XIAO (unten)', 13, 'middle', fill='#2d6a4f', bold=True, halo=True)
        else:
            text(X(view, (br[0] + br[2]) / 2), Y(view, br[3]) + 13, f'{ref} (unten)', 11, 'middle', fill='#555', bold=True, halo=True)
        return
    if kind == 'XIAO':
        rect(view, G.XIAO_RECT, fill='#2d6a4f', fill_opacity=0.12, stroke='#2d6a4f', stroke_width=2, rx=6)
        ux = X(view, (G.XIAO_RECT[0] + G.XIAO_RECT[2]) / 2)
        A(f'<rect x="{ux - 45:.1f}" y="{Y(view, G.XIAO_RECT[1]) - 14:.1f}" width="90" height="38" rx="3" fill="#aaa" stroke="#555"/>')
        text(ux, Y(view, G.XIAO_RECT[1]) + 6, 'USB-C', 11, 'middle')
        for c in (G.XIAO_PADS[14][0], G.XIAO_PADS[1][0]):
            r0 = (G.gx(c) - 1.27, G.gz(0) - 1.27, G.gx(c) + 1.27, G.gz(6) + 1.27)
            rect(view, r0, fill='#333', fill_opacity=0.85, rx=3)
        for k in range(1, 15):
            x, y = hp(view, G.XIAO_PADS[k])
            A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="5" fill="#e8c36a"/>')
            left = (G.XIAO_PADS[k][0] == G.XIAO_PADS[14][0]) == (view == 0)
            text(x + (-10 if left else 10), y + 4, pinlabel('U1', k), 10, 'end' if left else 'start', bold=True, halo=True)
        text(ux, Y(view, G.XIAO_RECT[3]) - 8, 'XIAO (Bauteile nach unten)', 11, 'middle', fill='#2d6a4f', bold=True, halo=True)
        return
    if kind == 'R':
        A(f'<line x1="{ax:.1f}" y1="{ay:.1f}" x2="{bx:.1f}" y2="{by:.1f}" stroke="#888" stroke-width="3"/>')
        w, h = (55, 20) if horiz else (20, 55)
        A(f'<rect x="{mx - w / 2:.1f}" y="{my - h / 2:.1f}" width="{w}" height="{h}" rx="7" fill="#7fb3d5" stroke="#1f618d" stroke-width="1.5"/>')
        text(mx, my + 4, ref, 10, 'middle', bold=True)
        text(mx + (0 if horiz else 14), my + (-14 if horiz else 4), val, 10, 'middle' if horiz else 'start', fill='#1f618d', halo=True)
    elif kind == 'C':
        A(f'<rect x="{min(ax, bx) - 11:.1f}" y="{min(ay, by) - 11:.1f}" width="{abs(bx - ax) + 22:.1f}" height="{abs(by - ay) + 22:.1f}" rx="9" fill="#f4d03f" stroke="#b7950b" stroke-width="1.5"/>')
        text(mx, my + 4, 'C1', 10, 'middle', bold=True)
    elif kind == 'PMOS':
        (gxp, gyp), (sxp, syp), (dxp, dyp) = pts
        m2x, m2y = (gxp + sxp) / 2, (gyp + syp) / 2
        m2x, m2y = m2x + (dxp - m2x) * 0.3, m2y + (dyp - m2y) * 0.3
        A(f'<g transform="rotate({math.degrees(math.atan2(syp - gyp, sxp - gxp)):.0f} {m2x:.1f} {m2y:.1f})">'
          f'<rect x="{m2x - 21:.1f}" y="{m2y - 10:.1f}" width="42" height="20" rx="2" fill="#222"/></g>')
        for (x, y), nm in zip(pts, pn):
            A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="7" fill="#1e8449"/>')
            text(x, y + 4, nm, 9, 'middle', fill='white', bold=True)
        text(max(x for x, y in pts) + 12, min(y for x, y in pts) + 2, 'Q1', 12, bold=True, halo=True)
    elif kind == 'HDR':
        rect(view, br, fill='#222', fill_opacity=0.85, rx=3)
        for (x, y), nm in zip(pts, pn):
            A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4" fill="#e8c36a"/>')
            text(x, y + 26, nm, 9, 'middle', bold=True, halo=True)
        text(mx, min(ay, by) - 18, 'J1 Buchsenleiste → Display', 12, 'middle', fill='#1f5fbf', bold=True, halo=True)
    elif kind == 'PADS':
        for (x, y), nm in zip(pts, pn):
            A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="7" fill="#e8c36a" stroke="#7a5c30" stroke-width="1.5"/>')
            text(x, y + 22, nm, 9, 'middle', bold=True, halo=True)
        text(mx, min(ay, by) - 14, f'{ref} {val}', 11, 'middle', fill='#1f5fbf', bold=True, halo=True)
    else:   # J4, J5 von unten gesehen
        rect(view, br, fill='#f5f5f5', fill_opacity=0.9, stroke='#000', rx=3)
        for i, (x, y) in enumerate(pts):
            A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4" fill="#e8c36a"/>')
            text(x + 8, y + 4, pinlabel(ref, i + 1), 9, bold=True, halo=True)
        text(X(view, (br[0] + br[2]) / 2), Y(view, br[1]) - 6, f'{ref} {val}', 11, 'middle', fill='#1f5fbf', bold=True, halo=True)


# ---------------------------------------------------------------- Draufsicht
board(0, 'Oben (Draufsicht, Seite zum Display)')
for ref in G.PARTS:
    if G.PARTS[ref][2] == 'unten': draw_part(0, ref, False)
bridges(0, 'oben', '#5d8aa8')
wires(0, 'oben')
for ref in G.PARTS:
    if G.PARTS[ref][2] == 'oben': draw_part(0, ref, True)
# XIAO-Pins oben sichtbar (dort gelötet)
for k in range(1, 15):
    x, y = hp(0, G.XIAO_PADS[k]); A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4" fill="#e8c36a" stroke="#2d6a4f"/>')
    left = G.XIAO_PADS[k][0] == G.XIAO_PADS[14][0]
    text(x + (-8 if left else 8), y - 6, pinlabel('U1', k), 8, 'end' if left else 'start', fill='#2d6a4f', bold=True, halo=True)

# ---------------------------------------------------------------- Unterseite
board(1, 'Unten (von unten gesehen, gespiegelt)')
bridges(1, 'unten', '#c0392b')
wires(1, 'unten')
for ref in sorted(G.PARTS, key=lambda r: r == 'U1'):   # XIAO zuletzt, damit seine Pinnamen lesbar bleiben
    if G.PARTS[ref][2] == 'unten': draw_part(1, ref, True)
for ref in G.PARTS:     # Lötpunkte der oberen Teile
    if G.PARTS[ref][2] != 'oben': continue
    for pin, n in G.pad_nodes(ref, PL).items():
        x, y = hp(1, n)
        A(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="5.5" fill="#e8c36a" stroke="#7a5c30"/>')
        text(x + 6, y - 6, f'{ref}.{pinlabel(ref, pin)}', 8, fill='#333', halo=True)

# ---------------------------------------------------------------- Legende
lx, ly = PAN[0][0], PAN[0][1] + BH + 34
A(f'<line x1="{lx}" y1="{ly}" x2="{lx + 40}" y2="{ly}" stroke="#c0392b" stroke-width="8" stroke-linecap="round"/>')
text(lx + 55, ly + 5, 'Lötbrücke unten (blanker Draht über die Löcher, an jedem Loch verlöten)')
A(f'<line x1="{lx}" y1="{ly + 24}" x2="{lx + 40}" y2="{ly + 24}" stroke="#5d8aa8" stroke-width="8" stroke-linecap="round"/>')
text(lx + 55, ly + 29, 'Lötbrücke oben: nur an Pins, deren Unterseite verdeckt ist (XIAO-Buchsen, J1–J5)')
A(f'<line x1="{lx}" y1="{ly + 48}" x2="{lx + 40}" y2="{ly + 48}" stroke="#1f5fbf" stroke-width="3.2"/>')
text(lx + 55, ly + 53, 'isolierter Draht (Nummer = Liste rechts), darf andere kreuzen')
text(lx + 55, ly + 75, 'BAT_SW, BAT_RAW, GND, 3V3 ab AWG 24 (Akkustrom bis 0,5 A), Signale AWG 28–30. '
     'P1/P2 nach Maß bohren (Ø 2,2), P3–P6 = Ecklöcher (falls M2 klemmt: auf 2,2 aufbohren). Kerben aussägen (links 2,2, hinten 2,0 tief).', 12, fill='#555')
text(lx + 55, ly + 95, 'Reihenfolge: Kleinteile oben bestücken, unten löten. Dann XIAO-Buchsen und J1–J5 unten bestücken, oben löten.', 12, fill='#555')

# ---------------------------------------------------------------- Listen
wx, wy = PAN[1][0] + BW + 70, 90
if WI:
    text(wx, wy, 'Isolierte Drähte', 18, bold=True, fill='#1f5fbf'); wy += 26
    pads = {n: (ref, pin) for ref in G.PARTS for pin, n in G.pad_nodes(ref, PL).items()}
    def lab(n):
        if n not in pads: return f'Loch {hole_name(n)}'
        ref, pin = pads[n]
        return f'{"XIAO" if ref == "U1" else ref} {pinlabel(ref, pin)} ({hole_name(n)})'
    for i, (net, p, q, s) in enumerate(WI):
        A(f'<text x="{wx}" y="{wy}" font-size="12"><tspan font-weight="bold" fill="{NETCOL[net]}">{i + 1:2d} {net}</tspan> {lab(p)} → {lab(q)}, {s}</text>')
        wy += 19
    wy += 16
text(wx, wy, 'Teile', 18, bold=True, fill='#1f5fbf'); wy += 24
BOM = [('U1', 'XIAO ESP32-S3, 2 × Buchsenleiste 1×7 unten'), ('J1', 'JST-XH 8-polig stehend, unten ← Kabel vom Display'),
       ('J2', 'JST-XH 5-polig stehend, unten ← Kabel vom KY-040'), ('J3', 'JST-XH 2-polig stehend, unten ← Kabel vom Schalter'),
       ('J4', 'Buchse JST 1,25 (PicoBlade), unten → Akku'), ('J5', 'JST-XH 2-polig, unten ← Kabel von BAT+/BAT− am XIAO'),
       ('Q1', 'AO3401A flach auf 3 Löchern: G/S diagonal, D an der Ecke'), ('R1', '100 kΩ liegend'),
       ('R2, R3', '220 kΩ liegend'), ('C1', '100 nF'), ('', '6 × M2 × 4 von unten in die Säulen P1–P6')]
for r, d in BOM:
    A(f'<text x="{wx}" y="{wy}" font-size="12"><tspan font-weight="bold">{r}</tspan> {d}</text>'); wy += 18
wy += 18
text(wx, wy, 'Pinbelegung (Firmware anpassen)', 18, bold=True, fill='#c0392b'); wy += 22
for s_, p_ in sorted(SIGOF_ITEMS, key=lambda kv: kv[1]):
    old = G.PINS_PoC[s_]
    A(f'<text x="{wx}" y="{wy}" font-size="12"><tspan font-weight="bold">D{p_ - 1}</tspan> GPIO{G.GPIO[p_]} → {s_}'
      + ('' if old == p_ else f'  (bisher D{old - 1})') + '</text>'); wy += 17
text(wx, wy + 8, 'J1 von Pin 1 an: ' + ', '.join(J1SIG) + ' (Kabel so crimpen).', 12, fill='#c0392b')
A('</svg>')
svg = os.path.join(G.HERE, 'bauplan.svg')
open(svg, 'w').write('\n'.join(out))
chrome = os.environ.get('CHROME') or next(filter(None, map(shutil.which, ['google-chrome', 'chromium', 'chromium-browser'])), None)
if chrome:                                         # PNG nur zum Ansehen; ohne Chrome/Chromium bleibt es beim SVG
    subprocess.run([chrome, '--headless=new', '--disable-gpu', '--hide-scrollbars', f'--window-size={W},{H}',
                    f'--screenshot={svg[:-4]}.png', f'file://{svg}'], capture_output=True)
else:
    print('Kein Chrome/Chromium gefunden (CHROME=… setzen): bauplan.png nicht erneuert')
print(svg, 'Stücke unten', n_unten, 'oben', n_oben, 'Drähte', len(WI))

# ---------------------------------------------------------------- MASSE.md
def f2(v): return f'{v:.2f}'
L = ['# Hauptplatine v2b auf 5 × 7 (schräg) – Maße für das Gehäuse', '',
     'Erzeugt von `plan5.py` aus `placement.json`. Koordinaten wie in `../gehaeuse/gehaeuse.scad`',
     '(x = Breite, Mitte 0; z = Tiefe ab der Rückwand-Außenseite; Draufsicht von oben).', '',
     '## Platine', '',
     f'- Vorhandene Lochrasterplatine 5 × 7 cm: **x {f2(G.BOARD[0])} … {f2(G.BOARD[2])}, z {f2(G.BOARD[1])} … {f2(G.BOARD[3])}** '
     f'({f2(G.BOARD[2] - G.BOARD[0])} × {f2(G.BOARD[3] - G.BOARD[1])} mm), 1,6 mm, Ebene y 26.4 … 28.0. Beschriftete Seite = oben (zum Display), '
     'Spalte A links, Reihe 1 hinten (Rückwand).',
     *[f'- **Kerbe {n}** ' + ('an der linken kurzen Seite' if a <= G.BOARD[0] else 'hinten') + f': x {f2(a)} … {f2(c)}, z {f2(b)} … {f2(d)} '
       + (f'({f2(c - a)} tief × {f2(d - b)} lang, nur im Rand links von Spalte A; die ovalen Extra-Pads dort werden angeschnitten, sie sind unbenutzt). '
          if a <= G.BOARD[0] else f'({f2(c - a)} × {f2(d - b)} mm, nur im Rand vor Reihe 1). ')
       + ('Das Displaykabel geht dort nach unten zu J1.' if n.startswith('Display') else 'Das Schalterkabel geht dort nach unten zu J3.')
       for n, a, b, c, d in G.NOTCHES],
     f'- Raster: Loch Spalte c (A … {G.COLL[G.COLS - 1]}), Reihe r (1 … {G.ROWS}) bei x = {G.X0} + 2,54·(c − A), z = {G.Z0} + 2,54·(r − 1). '
     'Rand bis zur ersten Lochmitte: 5,8 links/rechts, 3,0 hinten, 3,4 vorn.',
     f'- **{len(G.PILLARS)} Säulen** (Ø 5 von oben, M2 × 4 von unten, Loch Ø 2,2): ' + ', '.join(f'{n} ({x}, {z})' for n, x, z in G.PILLARS) +
     '. P1/P2 zwischen den Spalten N/O nach Maß bohren (P1 zwischen Reihe 4/5, P2 zwischen Reihe 17/18). P3–P6 sind die Ecklöcher der Platine '
     '(Ø ≈ 2, ggf. auf 2,2 aufbohren). Im Umkreis 3 mm keine Teile und Lötstellen.', '',
     '## Steckverbinder und Lötpunkte', '',
     '| Teil | Seite | Lage (Pin-Mitten) | Höhe ab Platine |', '|---|---|---|---|']
def pinlist(ref):
    return ', '.join(f'{pinlabel(ref, p)} ({f2(G.gx(n[0]))}, {f2(G.gz(n[1]))})' for p, n in G.pad_nodes(ref, PL).items())
br = G.body_rect
L += [f'| U1 XIAO in 2 × Buchsenleiste 1×7 | unten | Pinreihen x {f2(G.gx(4))} (Spalte E) / {f2(G.gx(10))} (Spalte K), USB-Mitte x {f2((G.XIAO_RECT[0] + G.XIAO_RECT[2]) / 2)}, z {f2(G.gz(0))} … {f2(G.gz(6))}; '
      f'XIAO-Platine x {G.XIAO_RECT[0]} … {G.XIAO_RECT[2]}, z {G.XIAO_RECT[1]} … {G.XIAO_RECT[3]} | 8,5 Buchse + 1,0 Platine + USB-C, tiefster Punkt y ≈ 13,4 |',
      ]
for ref, h in (('J1', '7,0 Buchse, ca. 15 mit Stecker und Kabelbogen'), ('J2', '7,0 Buchse, ca. 15 mit Stecker und Kabelbogen'), ('J3', '7,0 Buchse, ca. 15 mit Stecker und Kabelbogen'),
               ('J4', 'ca. 4,5 Buchse, ca. 7 mit Stecker'), ('J5', '7,0 Buchse, ca. 10 mit Stecker')):
    b_ = br(ref, PL)
    L.append(f'| {ref} {G.PARTS[ref][1]} | unten | {pinlist(ref)}; Körper x {f2(b_[0])} … {f2(b_[2])}, z {f2(b_[1])} … {f2(b_[3])}; Stecker von unten | {h} |')
L += ['', '## Bauteile oben (unter dem Display)', '', '| Teil | Körper x | Körper z | Höhe |', '|---|---|---|---|']
for ref in ('Q1', 'R1', 'R2', 'R3', 'C1'):
    b_ = br(ref, PL)
    L.append(f'| {ref} {G.PARTS[ref][1]} | {f2(b_[0])} … {f2(b_[2])} | {f2(b_[1])} … {f2(b_[3])} | {G.HEIGHT[ref]} |')
L += ['', '## Höchste Teile je Seite', '',
      f'- **Oben:** C1 {G.HEIGHT["C1"]} mm (liegend gebogen), R1–R3 2,5 mm, Q1 1,2 mm. Keine Teile unter dem Schalter (1,5); '
      'unter dem KY nur R3 (2,5 ≤ 3,1), am Display-Stecker nur R1 (2,5 ≤ 4,9). Oben sonst nur Lötstellen und Brücken (≤ 1 mm).',
      '- **Unten:** XIAO mit USB-C ca. 13 mm (bis y ≈ 13,4). J1/J2/J3 mit Stecker und Kabelbogen ca. 15 mm, J5 ca. 10 mm, J4 ca. 7 mm, '
      'alle außerhalb des Akkubereichs (x ≥ -0.8, z ≥ 15.3) und innerhalb der Platine. Sonst nur Lötstellen und Beinchen (≤ 2 mm).', '',
      '## Kabelwege', '',
      '- Display: Dupont-Buchse hinten (x -24 … -4, z ≈ 7), Kabel oben nach links zur Kerbe an der linken Seite (z 10 … 21), dort nach unten und unter der Platine zu J1 (Spalte C, Reihen 4–11). '
      'Pinfolge an J1 (Pin 1 hinten): ' + ', '.join(J1SIG) + '. Das Kabel wird an J1 so gecrimpt.',
      '- Schalter: Kabel durch die rechte Kerbe nach unten zu J3 (unten, vor dem XIAO).',
      '- KY-040: Kabel um die Vorderkante (12 mm frei) nach unten, dann zu J2 hinten rechts.',
      '- Akku: Kabel vom Akku zu J4 unten. XIAO: Kabel von seinen BAT-Pads zu J5 vor dem XIAO.',
      '- Gesteckt wird alles von unten, wenn die Platine an den Säulen sitzt und der Boden ab ist.', '',
      '## Was noch offen ist', '',
      '- Pinfolge an J2 = KY-040 (CLK, DT, SW, +, GND), an J3 egal (Schalter), J1 siehe oben.',
      '- Durchmesser der Ecklöcher (P3–P6) nicht gemessen: M2 braucht ca. 2,2.',
      '- Annahme: Die Seite mit den Buchstaben A … X ist oben. Ist sie unten, Bauplan spiegeln (A rechts).', '']
open(os.path.join(G.HERE, 'MASSE.md'), 'w').write('\n'.join(L))

# ---------------------------------------------------------------- pinbelegung.md
CONST = {'VSENSE': 'PIN_BAT', 'SW': 'PIN_BTN', 'CLK': 'PIN_ENC_A', 'DT': 'PIN_ENC_B', 'DC': 'PIN_TFT_DC',
         'CS': 'PIN_TFT_CS', 'KY_VCC': 'PIN_ENC_PWR', 'BLK': 'PIN_TFT_BL', 'SCL': 'PIN_TFT_SCLK',
         'GATE': 'PIN_DISP_PWR', 'SDA': 'PIN_TFT_MOSI'}
L = ['# Pinbelegung Hauptplatine v2b auf 5 × 7', '',
     'Gilt nur für die v2b-5×7-Platine. Regeln: Taster (ext0-Wecken) nur auf RTC-GPIO, Akkumessung nur auf ADC1 – beides',
     'D0–D5/D8–D10; Gate und Hintergrundlicht nicht auf D6 (GPIO43 = UART0 TX, zappelt beim Booten). SPI läuft über die',
     'GPIO-Matrix, jeder Pin geht. Display wieder wie v1 (keine Drehung).', '',
     'Display an J1 (JST-XH 8, Pin 1 hinten): ' + ', '.join(J1SIG) + '.', '',
     *([f'Hinweis {SIGOF[7]} auf D6 (GPIO43 = UART0 TX): Beim Booten sendet der ROM-Bootloader dort ein paar Millisekunden',
        'Text. Das Display ist dann noch stromlos (Q1 aus), es passiert nichts.', ''] if SIGOF.get(7) in ('SCL', 'SDA', 'DC', 'CS') else
       [f'Hinweis {SIGOF[7]} auf D6 (GPIO43 = UART0 TX): Beim Booten sendet der ROM-Bootloader dort ein paar Millisekunden Text.', '']),
     '| XIAO | GPIO | Signal | v1 |', '|---|---|---|---|']
for s_, p_ in sorted(SIGOF_ITEMS, key=lambda kv: kv[1]):
    L.append(f'| D{p_ - 1} | {G.GPIO[p_]} | {s_} | D{G.PINS_PoC[s_] - 1} |')
L += ['', 'Für `fernbedienung.ino` (XIAO-Zweig):', '', '```cpp']
for s_, p_ in sorted(SIGOF_ITEMS, key=lambda kv: CONST[kv[0]]):
    L.append(f'  const int {CONST[s_]:<13} = {G.GPIO[p_]};   // D{p_ - 1}: {s_}')
L.append('```')
open(os.path.join(G.HERE, 'pinbelegung.md'), 'w').write('\n'.join(L) + '\n')

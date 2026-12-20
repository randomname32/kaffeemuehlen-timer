# Hauptplatine v2b auf vorhandener 5 × 7-Lochrasterplatine (70 × 50 mm, 24 Spalten A … X × 18 Reihen).
# Koordinaten = Gehäusekoordinaten wie in ../gehaeuse/gehaeuse.scad:
#   x = Breite (Mitte 0, + rechts), z = Tiefe ab der Rückwand (USB-C hinten). Draufsicht von oben, Rückwand oben.
# Platine waagrecht an Säulen, Display per Kabel an J1 (JST-XH 8 unten, Pinfolge frei). XIAO und alle Stecker unten.
#   python3 gen5.py                 -> Routing der gespeicherten Platzierung als Text
#   python3 gen5.py suche N SEED    -> Platzierungssuche (START=datei: nur Feinsuche ab dieser Lösung)
import os, sys, json, heapq, random

HERE = os.path.dirname(os.path.abspath(__file__))
PLACEFILE = os.path.join(HERE, 'placement.json')

# ---------------------------------------------------------------- Raster (Maße vom Nutzer)
P = 2.54
X0, Z0 = -29.7, 5.5              # Loch (0,0) = Spalte A, Reihe 1. Kante 5,8 mm links/rechts, 3,0 hinten, 3,4 vorn
COLS, ROWS = 24, 18              # x -29.7 … 28.72, z 5.5 … 48.68
COLL = 'ABCDEFGHIJKLMNOPQRSTUVWX'
def gx(c): return round(X0 + c * P, 2)
def gz(r): return round(Z0 + r * P, 2)
BOARD = (-35.5, 2.5, 34.5, 52.1)
# Kerben nur im 3-mm-Rand hinten (2,0 tief, kein Loch geht verloren): Displaykabel links, Schalterkabel rechts.
NOTCHES = [('Displaykabel', -35.5, 10.0, -33.3, 21.0), ('Schalterkabel', 13.0, 2.5, 25.0, 4.5)]   # Display: linke kurze Seite, 2,2 tief; 3 mm frei um P6 (Ø 5)
NOTCH = NOTCHES[0][1:]

# Befestigung: Säulen Ø 5 von oben, M2 × 4 von unten, Ø 6 frei. P1, P2 nach Maß zwischen den Spalten N/O,
# P3–P6 sind die Ecklöcher der Platine (Mitte ca. 2 mm von den Kanten).
PILLARS = [('P1', 4.6, round((gz(3) + gz(4)) / 2, 2)), ('P2', 4.6, round((gz(16) + gz(17)) / 2, 2)),
           ('P3', -33.5, 50.1), ('P4', 32.5, 50.1), ('P5', 32.5, 4.5), ('P6', -33.5, 4.5)]
M2 = [(x, z) for _, x, z in PILLARS]
BLOCK = {(c, r) for c in range(COLS) for r in range(ROWS)
         if any((gx(c) - x) ** 2 + (gz(r) - z) ** 2 < 3.0 ** 2 for x, z in M2)}

# Gehäuse: Höhengrenzen (x0, z0, x1, z1, Seite, max. Höhe)
ZONES = [(-29.8, 9.9, 1.8, 55.3, 'oben', 8.0, 'Display'),
         (-25.4, 5.7, -2.6, 11.4, 'oben', 4.9, 'Display-Stecker'),
         (8.5, 21.7, 27.5, 52.6, 'oben', 3.1, 'KY-040'),
         (8.0, 0.0, 29.0, 20.0, 'oben', 1.5, 'Schalter'),
         (-0.8, 15.3, 36.0, 64.0, 'unten', 9.4, 'Akku'),
         (-36.0, 0.0, -30.0, 8.6, 'unten', 5.9, 'Dom'), (30.0, 0.0, 36.0, 8.6, 'unten', 5.9, 'Dom')]
# XIAO: Pinreihen in Spalte E (x -19.54) und K (x -4.30), erste Reihe z 5.5 → Platine z 2.62 … 23.62, Mitte x -11.92
XIAO_RECT = (-20.82, 2.62, -3.02, 23.62)
OBEN_SONST, UNTEN_SONST = 10.0, 23.9


def zone_limit(rect, side):
    lim = OBEN_SONST if side == 'oben' else UNTEN_SONST
    for x0, z0, x1, z1, s, h, _ in ZONES:
        if s == side and rect[0] < x1 and x0 < rect[2] and rect[1] < z1 and z0 < rect[3]:
            lim = min(lim, h)
    return lim


# ---------------------------------------------------------------- Netze
# XIAO steckt mit den Bauteilen nach unten: von oben gesehen liegt D0…D6 rechts (Spalte K), 5V…D7 links (Spalte E).
# U1-Pins: 1..7 = D0..D6, 8..14 = D7, D8, D9, D10, 3V3, GND, 5V
XIAO_PADS = {**{i: (10, i - 1) for i in range(1, 8)}, **{i: (4, 14 - i) for i in range(8, 15)}}
XIAO_NAMES = ['D0', 'D1', 'D2', 'D3', 'D4', 'D5', 'D6', 'D7', 'D8', 'D9', 'D10', '3V3', 'GND', '5V']
GPIO = {1: 1, 2: 2, 3: 3, 4: 4, 5: 5, 6: 6, 7: 43, 8: 44, 9: 7, 10: 8, 11: 9}

# Display an J1 (JST-XH 8): Pinfolge frei, gespeichert in pins['_J1'] (Signal je Pin 1…8). Das Kabel wird passend gecrimpt.
DISP_NAMES = ['GND', 'VCC', 'SCL', 'SDA', 'RES', 'DC', 'CS', 'BLK']
DISP_NET = {'GND': 'GND', 'VCC': 'DISP_VCC', 'RES': 'DISP_VCC', 'SCL': 'SCL', 'SDA': 'SDA', 'DC': 'DC', 'CS': 'CS', 'BLK': 'BLK'}

NETS0 = {
    'GND':      ['U1.13', 'J5.2', 'J2.5', 'J4.2', 'R3.2', 'C1.2'],
    '3V3':      ['U1.12', 'Q1.2', 'R1.1'],
    'GATE':     ['Q1.1', 'R1.2'],
    'DISP_VCC': ['Q1.3'],
    'SCL':      [], 'SDA': [], 'DC': [], 'CS': [], 'BLK': [],
    'CLK':      ['J2.1'], 'DT': ['J2.2'], 'SW': ['J2.3'], 'KY_VCC': ['J2.4'],
    'VSENSE':   ['R2.2', 'R3.1', 'C1.1'],
    'BAT_SW':   ['J5.1', 'R2.1', 'J3.2'],
    'BAT_RAW':  ['J4.1', 'J3.1'],
}
SIGNALS = ['VSENSE', 'SW', 'CLK', 'DT', 'DC', 'CS', 'KY_VCC', 'BLK', 'SCL', 'GATE', 'SDA']
PINS_PoC = {'VSENSE': 1, 'SW': 2, 'CLK': 3, 'DT': 4, 'DC': 5, 'CS': 6, 'KY_VCC': 7, 'BLK': 8, 'SCL': 9, 'GATE': 10, 'SDA': 11}
RTC_ADC = {1, 2, 3, 4, 5, 6, 9, 10, 11}     # D0–D5, D8–D10: RTC-GPIO und ADC1. D6/D7 = GPIO43/44 (UART0 TX/RX)


def pins_ok(m):
    """Wecktaste nur auf RTC-Pins (ext0), Akkumessung nur auf ADC1, Gate und Hintergrundlicht nicht auf D6 (TX zappelt beim Booten)."""
    return (sorted(v for k, v in m.items() if k != '_J1') == list(range(1, 12)) and m['SW'] in RTC_ADC and m['VSENSE'] in RTC_ADC
            and m['GATE'] != 7 and m['BLK'] != 7)


# NOXGND=1: XIAO-GND-Pin bleibt frei, Masse kommt über J5 (BAT− am XIAO ist dessen GND)
NOXGND = os.environ.get('NOXGND') == '1'


def make_nets(pins):
    nets = {n: list(ps) for n, ps in NETS0.items()}
    if NOXGND: nets['GND'].remove('U1.13')
    for s, p in pins.items():
        if s != '_J1': nets[s].insert(0, f'U1.{p}')
    for i, sig in enumerate(pins.get('_J1', DISP_NAMES)):
        nets[DISP_NET[sig]].append(f'J1.{i + 1}')
    return nets


# ---------------------------------------------------------------- Bauteile
# ref: (Art, Wert, Seite, Pin-Namen)
PARTS = {
    'U1': ('XIAO', 'XIAO ESP32-S3', 'unten', XIAO_NAMES),
    'J1': ('XH', 'Display JST-XH 8', 'unten', ['1', '2', '3', '4', '5', '6', '7', '8']),
    'J2': ('XH', 'KY-040 JST-XH', 'unten', ['CLK', 'DT', 'SW', '+', 'GND']),
    'J3': ('XH', 'Schalter JST-XH', 'unten', ['Akku', 'BAT+']),
    'J4': ('PICO', 'Akku JST 1,25', 'unten', ['+', '-']),
    'J5': ('XH', 'XIAO-Akku JST-XH', 'unten', ['BAT+', 'BAT-']),
    'Q1': ('PMOS', 'AO3401A', 'oben', ['G', 'S', 'D']),
    'R1': ('R', '100k', 'oben', ['1', '2']),
    'R2': ('R', '220k', 'oben', ['1', '2']),
    'R3': ('R', '220k', 'oben', ['1', '2']),
    'C1': ('C', '100n', 'oben', ['1', '2']),
}
HEIGHT = {'J1': 15.0, 'Q1': 1.2, 'R1': 2.5, 'R2': 2.5, 'R3': 2.5, 'C1': 3.5, 'J4': 7.0, 'J5': 10.0, 'J2': 15.0, 'J3': 15.0}   # J2/J3 gesteckt mit Kabelbogen
FIXED = {'U1'}
# J2/J3 stehend auf der Unterseite, frei platziert außerhalb des Akkubereichs.
FIXED_OPTS = {}
TRI = [(0, 0), (1, 1), (1, 0)]              # Q1 direkt aufgelötet: G, S auf der Diagonalen, D an der Ecke
DIRS = {'x': (1, 0), '-x': (-1, 0), 'y': (0, 1), '-y': (0, -1)}


def tri_nodes(c, r, k):
    out = []
    for x, y in TRI:
        if k & 4: x = -x
        for _ in range(k & 3): x, y = -y, x
        out.append((c + x, r + y))
    return out


def pad_nodes(ref, pl):
    """{pin: (c, r)} für Bauteil ref bei Platzierung pl[ref]"""
    if ref == 'U1': return {str(k): v for k, v in XIAO_PADS.items()}
    c, r, d, *sp = pl[ref]
    if d == 'tri':
        return {str(i + 1): n for i, n in enumerate(tri_nodes(c, r, sp[0]))}
    sp = sp[0] if sp else 1
    dc, dr = DIRS[d]
    return {str(i + 1): (c + dc * i * sp, r + dr * i * sp) for i in range(len(PARTS[ref][3]))}


def body_rect(ref, pl):
    """Grundfläche in mm (x0, z0, x1, z1)"""
    ns = list(pad_nodes(ref, pl).values())
    xs = [gx(c) for c, r in ns]; zs = [gz(r) for c, r in ns]
    if ref == 'U1': return XIAO_RECT
    kind = PARTS[ref][0]
    if kind == 'XH':
        (c0, r0), (c1, r1) = ns[0], ns[-1]
        dx, dy = (c1 > c0) - (c1 < c0), (r1 > r0) - (r1 < r0)
        x0, z0 = gx(c0), gz(r0); x1, z1 = x0 + dx * 2.5 * (len(ns) - 1), z0 + dy * 2.5 * (len(ns) - 1)
        wx, wz = -dy, dx                    # breite Seite (3,4) rechts der Pinrichtung
        X = [x0 - dx * 2.45, x1 + dx * 2.45]; Z = [z0 - dy * 2.45, z1 + dy * 2.45]
        X += [x + wx * 3.4 for x in X[:2]] + [x - wx * 2.35 for x in X[:2]]
        Z += [z + wz * 3.4 for z in Z[:2]] + [z - wz * 2.35 for z in Z[:2]]
        return min(X), min(Z), max(X), max(Z)
    m = {'PICO': 2.2, 'HDR': 1.27, 'C': 1.6, 'R': 1.25, 'PMOS': 0.9, 'PADS': 0.6}[kind]
    return min(xs) - m, min(zs) - m, max(xs) + m, max(zs) + m


def covered(ref, pl):
    """Löcher, deren Pad auf der Montageseite verdeckt ist (Pins + Körper)."""
    ns = set(pad_nodes(ref, pl).values())
    kind = PARTS[ref][0]
    if kind == 'R':
        a, b = pad_nodes(ref, pl)['1'], pad_nodes(ref, pl)['2']
        ns |= {(a[0] + (b[0] - a[0]) * k // 3, a[1] + (b[1] - a[1]) * k // 3) for k in (1, 2)}
    elif kind == 'PMOS':
        (a, b), (c, d) = pad_nodes(ref, pl)['1'], pad_nodes(ref, pl)['2']
        ns |= {(a, d), (c, b)}
    elif kind in ('XH', 'PICO'):
        x0, z0, x1, z1 = body_rect(ref, pl)
        ns |= {(c, r) for c in range(COLS) for r in range(ROWS) if x0 + 0.3 < gx(c) < x1 - 0.3 and z0 + 0.3 < gz(r) < z1 - 0.3}
    return ns


def m2_rects():
    return [(x - 3.0, z - 3.0, x + 3.0, z + 3.0) for x, z in M2]


def overlap(a, b, tol=0.3):
    return a[0] < b[2] + tol and b[0] < a[2] + tol and a[1] < b[3] + tol and b[1] < a[3] + tol


def inside(n):
    return 0 <= n[0] < COLS and 0 <= n[1] < ROWS and n not in BLOCK


# ---------------------------------------------------------------- Router
STEP, SEG, WIRE0, WIRE1 = 0.3, 1.5, float(os.environ.get("W0", 25)), 0.2   # Kosten: je Loch, je neue gerade Brücke, isolierter Draht (fest + je Raster)


def route(pl, pins, order=None):
    """Brücken zwischen Nachbarlöchern, oben oder unten (ein Loch = ein Netz). Gerade Strecken sind billig
    (ein blanker Draht über mehrere Löcher), jeder Knick beginnt eine neue Brücke. Isolierter Draht als Alternative."""
    nets = make_nets(pins)
    p2n = {p: n for n, ps in nets.items() for p in ps}
    occ = {}
    cov = {'oben': set(), 'unten': set()}
    for ref in PARTS:
        for pin, node in pad_nodes(ref, pl).items():
            if node in occ or not inside(node):
                return None
            occ[node] = p2n.get(f'{ref}.{pin}', 'NC')
        cov[PARTS[ref][2]] |= covered(ref, pl)
    bridges = []      # (netz, a, b, seite)
    wires = []        # (netz, a, b, seite)
    fails = []

    def ok(n, net):
        return inside(n) and occ.get(n, net) == net

    def side(a, b):
        if a not in cov['unten'] and b not in cov['unten']: return 'unten', 0.0
        if a not in cov['oben'] and b not in cov['oben']: return 'oben', 0.15
        return None, 0

    order = order or sorted(nets, key=lambda n: (len(nets[n]), n))
    for net in order:
        pins_ = [pad_nodes(p.split('.')[0], pl)[p.split('.')[1]] for p in nets[net]]
        tree = {pins_[0]}
        todo = set(pins_[1:])
        while todo:
            # Drahtziele: offene Pins und ihre freien Nachbarn
            wt = set()
            for t in todo:
                for m in (t, (t[0] + 1, t[1]), (t[0] - 1, t[1]), (t[0], t[1] + 1), (t[0], t[1] - 1)):
                    if ok(m, net) and (m == t or side(m, t)[0]): wt.add(m)
            dist = {(n, None): 0 for n in tree}; prev = {}
            pq = [(0, i, n, None) for i, n in enumerate(tree)]; heapq.heapify(pq); cnt = len(pq)
            hit = None
            while pq:
                d, _i, n, k = heapq.heappop(pq)
                if d > dist.get((n, k), 1e9): continue
                if n in todo: hit = (n, k); break
                c, r = n
                moves = []
                for dc, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    m = (c + dc, r + dr)
                    s, w = side(n, m)
                    if s:
                        kk = (dc, dr, s)
                        # Gleichstand brechen: erst nach rechts, dann nach unten (verschachtelte Leitungen bleiben ordentlich)
                        tb = 0.001 * (COLS - c) if dr else 0.001 * r
                        moves.append((m, kk, STEP + w + tb + (SEG if kk != k else 0)))
                for m in wt:
                    if m == n: continue
                    for s in ('unten', 'oben'):
                        if n not in cov[s] and m not in cov[s]:
                            moves.append((m, ('draht', s), WIRE0 + WIRE1 * ((m[0] - c) ** 2 + (m[1] - r) ** 2) ** 0.5 + (0.5 if s == 'oben' else 0)))
                            break
                for m, kk, w in moves:
                    if not ok(m, net): continue
                    nd = d + w
                    if nd < dist.get((m, kk), 1e9):
                        dist[(m, kk)] = nd; prev[(m, kk)] = (n, k); cnt += 1; heapq.heappush(pq, (nd, cnt, m, kk))
            if hit is None:
                fails.append((net, sorted(todo))); break
            st = hit
            while st in prev:
                p = prev[st]; n, k = st
                if k[0] == 'draht': wires.append((net, p[0], n, k[1]))
                else: bridges.append((net, p[0], n, k[2]))
                occ.setdefault(p[0], net); occ.setdefault(n, net)
                tree.add(n); st = p
            tree.add(hit[0])
            todo -= tree
    return bridges, wires, fails, occ


def segments(bridges):
    """Brücken zu geraden Stücken zusammenfassen: [(netz, seite, a, b)]"""
    out = []
    left = list(bridges)
    by = {}
    for net, a, b, s in bridges:
        by.setdefault((net, s), []).append((a, b))
    for (net, s), es in by.items():
        adj = {}
        for a, b in es:
            adj.setdefault(a, set()).add(b); adj.setdefault(b, set()).add(a)
        used = set()
        for a, b in es:
            e = frozenset((a, b))
            if e in used: continue
            d = (b[0] - a[0], b[1] - a[1])
            # nach beiden Seiten verlängern
            lo, hi = a, b
            while (lo[0] - d[0], lo[1] - d[1]) in adj.get(lo, ()) and frozenset((lo, (lo[0] - d[0], lo[1] - d[1]))) not in used:
                nxt = (lo[0] - d[0], lo[1] - d[1]); used.add(frozenset((lo, nxt))); lo = nxt
            while (hi[0] + d[0], hi[1] + d[1]) in adj.get(hi, ()) and frozenset((hi, (hi[0] + d[0], hi[1] + d[1]))) not in used:
                nxt = (hi[0] + d[0], hi[1] + d[1]); used.add(frozenset((hi, nxt))); hi = nxt
            used.add(e)
            out.append((net, s, lo, hi))
    return out


# ---------------------------------------------------------------- Platzierung
def candidates(ref):
    kind, _, side, pn = PARTS[ref]
    if ref in FIXED_OPTS: return FIXED_OPTS[ref]
    out = []
    for c in range(COLS):
        for r in range(ROWS):
            if kind == 'PMOS':
                opts = [(c, r, 'tri', k) for k in range(8)]
            elif kind == 'R':
                opts = [(c, r, d, 3) for d in DIRS]
            else:
                opts = [(c, r, d, 1) for d in DIRS]
            for o in opts:
                pl = {ref: o}
                ns = list(pad_nodes(ref, pl).values())
                if not all(inside(n) for n in ns): continue
                br = body_rect(ref, pl)
                # Körper darf bis 1,5 mm über den Platinenrand ragen (Pins sitzen im Raster), aber nicht in die Wand
                if br[0] < BOARD[0] or br[2] > BOARD[2] or br[1] < BOARD[1] or br[3] > BOARD[3]: continue
                if HEIGHT[ref] > zone_limit(br, side): continue
                if side == 'unten' and overlap(br, XIAO_RECT, 0.5): continue
                if any(overlap(br, m, 0.2) for m in m2_rects()): continue
                if any(overlap(br, n[1:], 0.5) for n in NOTCHES): continue
                out.append(o)
    return out


# Vorgaben für die Suche (Umgebung): FIXPINS='{"VSENSE":1,...}', FIXORDER='GND,3V3,...'
FIXPINS = json.loads(os.environ['FIXPINS']) if os.environ.get('FIXPINS') else None
FIXORDER = os.environ['FIXORDER'].split(',') if os.environ.get('FIXORDER') else None
FREE = ['J1', 'J2', 'J3', 'J5', 'J4', 'Q1', 'C1', 'R1', 'R2', 'R3']


def place_ok(pl, ref, used_pins, used_cov, rects):
    ns = set(pad_nodes(ref, pl).values())
    side = PARTS[ref][2]
    if ns & used_pins or ns & used_cov['oben'] or ns & used_cov['unten']: return False
    cv = covered(ref, pl)
    if cv & used_cov[side] or cv & used_pins: return False
    br = body_rect(ref, pl)
    if any(overlap(br, o) for o in rects[side]): return False
    return True


def score(pl, pins, res):
    if res is None: return 1e9
    b, w, f, _ = res
    s = len(f) * 1000 + sum(WIRE0 + WIRE1 * ((p[0] - q[0]) ** 2 + (p[1] - q[1]) ** 2) ** 0.5 for _, p, q, _s in w)
    s += STEP * len(b) + SEG * len(segments(b)) + 0.5 * sum(1 for x in segments(b) if x[1] == 'oben')
    # C1 kurz am ADC-Pin, J5 nah am XIAO (Kabel kommt von dessen Unterseite)
    vs = XIAO_PADS[pins['VSENSE']]
    s += 2 * min(abs(c - vs[0]) + abs(r - vs[1]) for c, r in pad_nodes('C1', pl).values())
    x0, z0, x1, z1 = body_rect('J5', pl)
    s += 1.0 * (max(0, XIAO_RECT[0] - x1, x0 - XIAO_RECT[2]) + max(0, z0 - XIAO_RECT[3]))
    # J1 nah an der Kerbe (Displaykabel kurz)
    x0, z0, x1, z1 = body_rect('J1', pl)
    s += 0.3 * (max(0, x0 - NOTCH[2]) + max(0, z0 - NOTCH[3]))
    return s


def search(N, seed, out=PLACEFILE):
    rng = random.Random(seed)
    C = {ref: candidates(ref) for ref in FREE}
    base_pins, base_cov, base_rects = set(), {'oben': set(), 'unten': set()}, {'oben': [], 'unten': []}
    for ref in FIXED:
        base_pins |= set(pad_nodes(ref, {}).values())
        base_cov[PARTS[ref][2]] |= covered(ref, {})
        base_rects[PARTS[ref][2]].append(body_rect(ref, {}))
    best = None

    def trial():
        pl = {}
        up, uc = set(base_pins), {k: set(v) for k, v in base_cov.items()}
        rects = {k: list(v) for k, v in base_rects.items()}
        for ref in FREE:
            for _ in range(400):
                pl[ref] = rng.choice(C[ref])
                if place_ok(pl, ref, up, uc, rects): break
            else:
                return None
            up |= set(pad_nodes(ref, pl).values()); uc[PARTS[ref][2]] |= covered(ref, pl)
            rects[PARTS[ref][2]].append(body_rect(ref, pl))
        if FIXPINS: return pl, dict(FIXPINS)
        while True:
            v = list(range(1, 12)); rng.shuffle(v); pins = dict(zip(SIGNALS, v))
            if pins_ok(pins): break
        pins['_J1'] = rng.sample(DISP_NAMES, 8)
        return pl, pins

    def evaluate(pl, pins, order):
        res = route(pl, pins, order)
        return score(pl, pins, res), res

    if os.environ.get('START'):           # Start von einer vorgegebenen Lösung, nur Nachoptimieren
        st = json.load(open(os.environ['START']))
        pl0 = {k: tuple(v) for k, v in st['place'].items()}
        sc0, res0 = evaluate(pl0, st['pins'], st['order'])
        best = (sc0, pl0, st['pins'], st['order'])
        print('Start', round(sc0, 1), 'Drähte', len(res0[1]) if res0 else None, 'offen', res0[2] if res0 else None, flush=True)
        N_trials = 0
    else:
        N_trials = N
    for i in range(N_trials):
        t = trial()
        if not t: continue
        pl, pins = t
        order = list(FIXORDER) if FIXORDER else list(NETS0)
        if not FIXORDER: rng.shuffle(order)
        sc, res = evaluate(pl, pins, order)
        if res and (best is None or sc < best[0]):
            best = (sc, pl, pins, order)
            print(i, 'Punkte', round(sc, 1), 'Stücke', len(segments(res[0])) if res else -1, 'Drähte', len(res[1]), 'offen', len(res[2]), flush=True)
    # Nachoptimieren: Teil verschieben, Pins tauschen, Netzreihenfolge mischen
    sc, pl, pins, order = best
    for i in range(N):
        pl2, pins2, order2 = dict(pl), dict(pins), list(order)
        k = i % 4
        if k == 0:
            a, b = rng.sample(SIGNALS, 2); pins2[a], pins2[b] = pins2[b], pins2[a]
            if not pins_ok(pins2): continue
        elif k == 3:   # zwei Pins an J1 tauschen
            j = list(pins2.get('_J1', DISP_NAMES)); a, b = rng.sample(range(8), 2); j[a], j[b] = j[b], j[a]; pins2['_J1'] = j
        elif k == 1:
            ref = rng.choice(FREE); pl2[ref] = rng.choice(C[ref])
            up, uc = set(base_pins), {kk: set(v) for kk, v in base_cov.items()}
            rects = {kk: list(v) for kk, v in base_rects.items()}
            good = True
            for r_ in FREE:
                if not place_ok(pl2, r_, up, uc, rects): good = False; break
                up |= set(pad_nodes(r_, pl2).values()); uc[PARTS[r_][2]] |= covered(r_, pl2)
                rects[PARTS[r_][2]].append(body_rect(r_, pl2))
            if not good: continue
        elif k == 2:   # zwei Netze in der Reihenfolge tauschen (kleiner Schritt)
            a, b = rng.sample(range(len(order2)), 2); order2[a], order2[b] = order2[b], order2[a]
        sc2, res = evaluate(pl2, pins2, order2)
        if res and sc2 < sc:
            sc, pl, pins, order = sc2, pl2, pins2, order2
            print('Nachopt.', i, round(sc, 1), 'Stücke', len(segments(res[0])), 'Drähte', len(res[1]), flush=True)
    json.dump({'score': sc, 'place': pl, 'pins': pins, 'order': order}, open(out, 'w'), indent=1)
    return sc


def load(fn=PLACEFILE):
    d = json.load(open(fn))
    return {k: tuple(v) for k, v in d['place'].items()}, d['pins'], d['order']


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'suche':
        search(int(sys.argv[2]), int(sys.argv[3]), sys.argv[4] if len(sys.argv) > 4 else PLACEFILE)
    else:
        pl, pins, order = load()
        b, w, f, occ = route(pl, pins, order)
        ascii(pl, pins, (b, w, f, occ))
        print('Brücken unten', sum(1 for x in b if x[3] == 'unten'), 'oben', sum(1 for x in b if x[3] == 'oben'), 'Drähte', len(w), 'offen', f)


def ascii(pl, pins, res):
    b, w, f, occ = res
    lab = {}
    for ref in PARTS:
        for pin, n in pad_nodes(ref, pl).items(): lab[n] = ref
    ab = {'GND': 'g', '3V3': '3', 'GATE': 'G', 'DISP_VCC': 'V', 'SCL': 'l', 'SDA': 'a', 'DC': 'd', 'CS': 'c', 'BLK': 'b',
          'CLK': 'K', 'DT': 'T', 'SW': 'S', 'KY_VCC': 'Y', 'VSENSE': 's', 'BAT_SW': 'w', 'BAT_RAW': 'r', 'NC': 'x'}
    for r in range(ROWS):
        print(f'{r:2d} ' + ' '.join(('#' if (c, r) in BLOCK else (ab[occ[(c, r)]].upper() if (c, r) in lab else ab[occ[(c, r)]]) if (c, r) in occ else '.') for c in range(COLS)))
    for x in w: print('Draht', x)
    for x in f: print('offen', x)


# ---------------------------------------------------------------- Verhandelndes Routing (PathFinder)
def route_nego(pl, pins, order=None, iters=40, verbose=False):
    """Wie route(), aber Netze dürfen sich anfangs Löcher teilen. Geteilte Löcher werden mit jeder Runde teurer,
    bis jedes Loch nur noch einem Netz gehört. Findet Umwege, die das gierige Routing verbaut."""
    nets = make_nets(pins)
    p2n = {p: n for n, ps in nets.items() for p in ps}
    pinnet = {}
    cov = {'oben': set(), 'unten': set()}
    for ref in PARTS:
        for pin, node in pad_nodes(ref, pl).items():
            if node in pinnet or not inside(node): return None
            pinnet[node] = p2n.get(f'{ref}.{pin}', 'NC')
        cov[PARTS[ref][2]] |= covered(ref, pl)
    order = order or sorted(nets, key=lambda n: (len(nets[n]), n))

    def side(a, b):
        if a not in cov['unten'] and b not in cov['unten']: return 'unten', 0.0
        if a not in cov['oben'] and b not in cov['oben']: return 'oben', 0.15
        return None, 0

    hist = {}
    use = {}                       # Loch -> {Netz}
    sol = {}                       # Netz -> (brücken, drähte, knoten)
    pf = 0.5

    def node_cost(m, net):
        u = len(use.get(m, ())) - (1 if net in use.get(m, ()) else 0)
        return (1 + hist.get(m, 0)) * (pf * u) + 0.2 * hist.get(m, 0)

    def route_one(net):
        pins_ = [pad_nodes(p.split('.')[0], pl)[p.split('.')[1]] for p in nets[net]]
        tree = {pins_[0]}; todo = set(pins_[1:])
        br, wi = [], []
        while todo:
            wt = set()
            for t in todo:
                for m in (t, (t[0] + 1, t[1]), (t[0] - 1, t[1]), (t[0], t[1] + 1), (t[0], t[1] - 1)):
                    if inside(m) and pinnet.get(m, net) == net and (m == t or side(m, t)[0]): wt.add(m)
            dist = {(n, None): 0 for n in tree}; prev = {}
            pq = [(0, i, n, None) for i, n in enumerate(tree)]; heapq.heapify(pq); cnt = len(pq)
            hit = None
            while pq:
                d, _i, n, k = heapq.heappop(pq)
                if d > dist.get((n, k), 1e9): continue
                if n in todo: hit = (n, k); break
                c, r = n
                moves = []
                for dc, dr in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    m = (c + dc, r + dr)
                    s, w = side(n, m)
                    if s:
                        kk = (dc, dr, s); moves.append((m, kk, STEP + w + (SEG if kk != k else 0)))
                for m in wt:
                    if m == n: continue
                    for s in ('unten', 'oben'):
                        if n not in cov[s] and m not in cov[s]:
                            moves.append((m, ('draht', s), WIRE0 + WIRE1 * ((m[0] - c) ** 2 + (m[1] - r) ** 2) ** 0.5 + (0.5 if s == 'oben' else 0)))
                            break
                for m, kk, w in moves:
                    if not inside(m) or pinnet.get(m, net) != net: continue
                    nd = d + w + node_cost(m, net)
                    if nd < dist.get((m, kk), 1e9):
                        dist[(m, kk)] = nd; prev[(m, kk)] = (n, k); cnt += 1; heapq.heappush(pq, (nd, cnt, m, kk))
            if hit is None: return None
            st = hit
            while st in prev:
                p = prev[st]; n, k = st
                if k[0] == 'draht': wi.append((net, p[0], n, k[1]))
                else: br.append((net, p[0], n, k[2]))
                tree.add(n); st = p
            tree.add(hit[0]); todo -= tree
        return br, wi, tree

    for it in range(iters):
        for net in order:
            if net in sol:
                for n in sol[net][2]: use[n].discard(net)
            r = route_one(net)
            if r is None: return None
            sol[net] = r
            for n in r[2]: use.setdefault(n, set()).add(net)
        over = [n for n, s in use.items() if len(s) > 1]
        if verbose: print('Runde', it, 'überbelegt', len(over))
        if not over: break
        for n in over: hist[n] = hist.get(n, 0) + 1
        pf *= 1.5
    else:
        return None
    bridges = [b for net in order for b in sol[net][0]]
    wires = [w for net in order for w in sol[net][1]]
    occ = dict(pinnet)
    for net in order:
        for n in sol[net][2]: occ[n] = net
    return bridges, wires, [], occ

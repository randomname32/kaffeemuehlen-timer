# Erzeugt kleinteile-platine.svg (PNG: convert -density 120 kleinteile-platine.svg kleinteile-platine.png)
# Lochraster-Plan: Schaltplan links, Bestückung rechts (Draufsicht Bauteilseite)
P = 44                      # Rasterabstand in px (= 2,54 mm)
OX, OY = 720, 250           # Loch (1,1)
COLS, ROWS = 7, 5
def h(c, r): return OX + (c - 1) * P, OY + (r - 1) * P
out = []
A = out.append
A('<svg xmlns="http://www.w3.org/2000/svg" width="1290" height="660" viewBox="0 0 1290 660" font-family="DejaVu Sans, Arial" font-size="14">')
A('<rect width="100%" height="100%" fill="white"/>')
A('<text x="645" y="34" text-anchor="middle" font-size="21" font-weight="bold">Kleinteile-Platine (Lochraster 2,54 mm, 7 × 5 Löcher)</text>')

# ---------------- Schaltplan links
A('<text x="30" y="80" font-size="16" font-weight="bold" fill="#1f5fbf">Schaltplan</text>')
A('<g stroke="#333" stroke-width="2" fill="none">')
# Display-Schalter
A('<line x1="60" y1="130" x2="300" y2="130"/>')                     # 3V3 -> S
A('<line x1="150" y1="130" x2="150" y2="155"/><rect x="140" y="155" width="20" height="50"/><line x1="150" y1="205" x2="150" y2="230"/>')  # R1
A('<line x1="60" y1="230" x2="300" y2="230"/>')                     # D9 -> G
A('<line x1="300" y1="130" x2="300" y2="160"/><line x1="300" y1="230" x2="300" y2="200"/>')
A('<rect x="285" y="160" width="60" height="40" rx="4"/>')
A('<line x1="345" y1="180" x2="400" y2="180"/>')                    # D -> out
A('</g>')
A('<text x="55" y="125" text-anchor="end" font-weight="bold">3V3</text><text x="55" y="235" text-anchor="end" font-weight="bold">D9</text>')
A('<text x="168" y="186">R1 100 kΩ</text>')
A('<text x="315" y="185" text-anchor="middle" font-size="12">Q1</text><text x="292" y="152" font-size="12">S</text><text x="292" y="218" font-size="12">G</text><text x="352" y="172" font-size="12">D</text>')
A('<text x="315" y="252" text-anchor="middle" font-size="12">AO3401A</text>')
A('<text x="405" y="176" font-weight="bold" fill="#1f5fbf">→ Display VCC</text><text x="405" y="196" font-weight="bold" fill="#1f5fbf">→ Display RES</text>')
# Akkustand
A('<g stroke="#333" stroke-width="2" fill="none">')
A('<line x1="60" y1="320" x2="110" y2="320"/><rect x="110" y="310" width="60" height="20"/><line x1="170" y1="320" x2="250" y2="320"/>')
A('<rect x="250" y="310" width="60" height="20"/><line x1="310" y1="320" x2="360" y2="320"/>')
A('<line x1="210" y1="320" x2="210" y2="370"/><line x1="196" y1="370" x2="224" y2="370"/><line x1="196" y1="378" x2="224" y2="378"/><line x1="210" y1="378" x2="210" y2="400"/>')
A('<line x1="210" y1="320" x2="210" y2="290"/><line x1="210" y1="290" x2="250" y2="290"/>')
A('</g><circle cx="210" cy="320" r="4" fill="#333"/>')
A('<text x="55" y="325" text-anchor="end" font-weight="bold">BAT+</text><text x="140" y="304" text-anchor="middle" font-size="12">R2 220 kΩ</text><text x="280" y="349" text-anchor="middle" font-size="12">R3 220 kΩ</text>')
A('<text x="365" y="325" font-weight="bold">GND</text><text x="230" y="378" font-size="12">C1 100 nF</text><text x="210" y="418" text-anchor="middle" font-weight="bold">GND</text>')
A('<text x="255" y="295" font-weight="bold" fill="#b9770e">→ D0</text>')
# GND-Verteiler
A('<g stroke="#333" stroke-width="2" fill="none"><line x1="60" y1="480" x2="300" y2="480"/><line x1="150" y1="480" x2="150" y2="520"/><line x1="300" y1="480" x2="300" y2="520"/></g>')
A('<text x="55" y="485" text-anchor="end" font-weight="bold">GND</text><text x="40" y="505" font-size="12" fill="#777">vom XIAO</text>')
A('<text x="150" y="540" text-anchor="middle">→ Display GND</text><text x="300" y="540" text-anchor="middle">→ KY-040 GND</text>')
A('<text x="30" y="590" font-size="12" fill="#555">Q1 auf einer SOT-23-Adapterplatine (3 Stifte im 2,54-mm-Raster). Ihre Nummern prüfen: 1 = G, 2 = S, 3 = D.</text>')
A('<text x="30" y="630" font-size="12" fill="#555">BAT+ läuft über die Platine: Schalter → D6 → D7 → BAT+-Pad am XIAO (Lade- und Betriebsstrom, Brücke dick verzinnen).</text>')
A('<text x="30" y="610" font-size="12" fill="#555">Widerstände stehend einlöten (beide Beinchen in benachbarte Löcher), C1 Raster 2,54 mm.</text>')

# ---------------- Bestückung rechts
A(f'<text x="{OX-40}" y="80" font-size="16" font-weight="bold" fill="#1f5fbf">Bestückung (Draufsicht, Bauteile oben)</text>')
x0, y0 = h(1, 1); x1, y1 = h(COLS, ROWS)
A(f'<rect x="{x0-30}" y="{y0-30}" width="{x1-x0+60}" height="{y1-y0+60}" rx="6" fill="#d9b77e" stroke="#8a6b3a"/>')
for c in range(1, COLS + 1):
    A(f'<text x="{h(c,1)[0]}" y="{y0-38}" text-anchor="middle" font-size="12" fill="#777">{c}</text>')
for r in range(1, ROWS + 1):
    A(f'<text x="{x0-40}" y="{h(1,r)[1]+4}" text-anchor="end" font-size="12" fill="#777">{"ABCDE"[r-1]}</text>')
# Lötbrücken unten (rot, dick)
bridges = [((1,1),(6,1)), ((5,2),(7,2)), ((5,2),(5,3)), ((1,3),(3,3)), ((1,4),(3,4)), ((2,5),(4,5)), ((5,4),(7,4))]
for a, b in bridges:
    (xa, ya), (xb, yb) = h(*a), h(*b)
    A(f'<line x1="{xa}" y1="{ya}" x2="{xb}" y2="{yb}" stroke="#c0392b" stroke-width="9" stroke-linecap="round" opacity=".55"/>')
for c in range(1, COLS + 1):
    for r in range(1, ROWS + 1):
        x, y = h(c, r); A(f'<circle cx="{x}" cy="{y}" r="7" fill="#c8a165" stroke="#8a6b3a"/><circle cx="{x}" cy="{y}" r="2.5" fill="#333"/>')
# Bauteile
def res(a, b, label, col="#3b7dd8"):
    (xa, ya), (xb, yb) = h(*a), h(*b)
    A(f'<line x1="{xa}" y1="{ya}" x2="{xb}" y2="{yb}" stroke="#555" stroke-width="3"/>')
    A(f'<circle cx="{xa}" cy="{ya}" r="11" fill="{col}" stroke="#222"/>')
    A(f'<text x="{(xa+xb)/2 + (16 if xa==xb else 0)}" y="{(ya+yb)/2 + (4 if xa==xb else -14)}" font-size="12" font-weight="bold">{label}</text>')
res((1, 4), (1, 3), "R1")            # stehend, Körper auf dem unteren Loch
res((5, 1), (5, 2), "R3")
res((5, 4), (5, 3), "R2")
# C1
(xa, ya), (xb, yb) = h(6, 1), h(6, 2)
A(f'<rect x="{xa-11}" y="{ya-6}" width="22" height="{yb-ya+12}" rx="9" fill="#e8b23a" stroke="#222"/><text x="{xa+16}" y="{(ya+yb)/2+4}" font-size="12" font-weight="bold">C1</text>')
# Q1 Adapter
(xa, ya), (xb, yb) = h(2, 3), h(2, 5)
A(f'<rect x="{xa-14}" y="{ya-14}" width="28" height="{yb-ya+28}" rx="3" fill="#1e7a46" stroke="#222"/>')
for r, n in [(3, "G"), (4, "S"), (5, "D")]:
    x, y = h(2, r); A(f'<text x="{x}" y="{y+4}" text-anchor="middle" font-size="11" font-weight="bold" fill="white">{n}</text>')
A(f'<text x="{xa}" y="{yb+34}" text-anchor="middle" font-size="12" font-weight="bold">Q1</text>')
# Anschlüsse (Kabel)
def term(c, r, text, color, side="right", dy=0):
    x, y = h(c, r)
    A(f'<circle cx="{x}" cy="{y}" r="7" fill="white" stroke="{color}" stroke-width="3"/>')
    return x, y
terms = [((1,1),"GND vom XIAO","#222"), ((2,1),"GND → Display","#222"), ((3,1),"GND → KY-040","#222"),
         ((7,2),"→ D0","#b9770e"), ((3,3),"D9 vom XIAO","#7d3cc0"), ((3,4),"3V3 vom XIAO","#c0392b"),
         ((6,4),"BAT+ vom Schalter","#c0392b"), ((7,4),"→ BAT+-Pad am XIAO","#c0392b"), ((3,5),"→ Display VCC","#1f5fbf"), ((4,5),"→ Display RES","#1f5fbf")]
lab = {(1,1):(-60,-80,"end"), (2,1):(0,-95,"middle"), (3,1):(60,-80,"start"),
       (7,2):(70,0,"start"), (3,3):(0,0,None), (3,4):(0,0,None), (6,4):(70,125,"start"), (7,4):(60,0,"start"), (3,5):(-40,70,"end"), (4,5):(30,70,"start")}
for (c, r), text, color in terms:
    x, y = term(c, r, text, color)
    dx, dy, anc = lab[(c, r)]
    if anc is None:       # Innen: Kabel nach oben weg, Beschriftung rechts außen
        continue
    A(f'<line x1="{x}" y1="{y}" x2="{x+dx*0.8}" y2="{y+dy*0.8}" stroke="{color}" stroke-width="2.5"/>')
    A(f'<text x="{x+dx}" y="{y+dy+ (4 if dy==0 else (-6 if dy<0 else 14))}" text-anchor="{anc}" font-weight="bold" fill="{color}">{text}</text>')
# D9 / 3V3 innen: Kabel nach rechts über die Platine hinaus beschriften
for (c, r), text, color in [((3,3),"D9 vom XIAO","#7d3cc0"), ((3,4),"3V3 vom XIAO","#c0392b")]:
    x, y = h(c, r)
    A(f'<path d="M{x} {y} L{x+22} {y-22}" stroke="{color}" stroke-width="2.5" fill="none"/>')
lx = h(COLS,1)[0] + 70
A(f'<text x="{lx}" y="{h(1,3)[1]-6}" font-weight="bold" fill="#7d3cc0">D9 vom XIAO (C3)</text>')
A(f'<text x="{lx}" y="{h(1,3)[1]+14}" font-weight="bold" fill="#c0392b">3V3 vom XIAO (D3)</text>')
# Legende
ly = h(1, ROWS)[1] + 120
A(f'<line x1="{OX-30}" y1="{ly}" x2="{OX+10}" y2="{ly}" stroke="#c0392b" stroke-width="9" opacity=".55" stroke-linecap="round"/><text x="{OX+20}" y="{ly+5}" font-size="13">Lötbrücke / Draht auf der Unterseite</text>')
A(f'<circle cx="{OX-10}" cy="{ly+26}" r="7" fill="white" stroke="#222" stroke-width="3"/><text x="{OX+20}" y="{ly+31}" font-size="13">Kabel anlöten (10 Anschlüsse: 3 × GND, 2 × BAT+)</text>')
A(f'<text x="{OX-30}" y="{ly+60}" font-size="12" fill="#555">Größe: 7 × 5 Löcher, also ca. 20 × 15 mm mit Rand. Unterseite ist gespiegelt: Spalte 1 liegt dort rechts.</text>')
A('</svg>')
open(__import__('pathlib').Path(__file__).with_name('kleinteile-platine.svg'), 'w').write('\n'.join(out))

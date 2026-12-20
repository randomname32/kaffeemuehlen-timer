#!/usr/bin/env python3
"""Baut vorschau.html (Display-Vorschau mit Simulator) aus vorschau.src.html, den U8g2-Schriften und den Symbolen.
Überträgt die Symbole außerdem in die App (../../steckdose/index.html) und die Firmware (../icons.h).
Schriften neu exportieren: gcc -O0 -w -I$U8G2 u8g2_export.c $U8G2/*.c -o /tmp/u8exp && /tmp/u8exp > /tmp/fonts.json
(U8G2 = src/clib der installierten U8g2-Bibliothek, Ort: arduino-cli lib list), dann: python3 build.py /tmp/fonts.json"""
import json, sys, os
here = os.path.dirname(os.path.abspath(__file__))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "fonts.json")
d = json.load(open(src))
out = {}
for name, f in d.items():
    if "g" not in f or name.startswith("open_iconic"):
        continue
    G = {}
    for c, (dx, gw, xo, px) in f["g"].items():
        pts = list(zip(px[0::2], px[1::2]))
        if not pts:
            G[c] = [dx, gw, xo]; continue
        x0 = min(p[0] for p in pts); y0 = min(p[1] for p in pts)
        x1 = max(p[0] for p in pts); y1 = max(p[1] for p in pts)
        w = x1 - x0 + 1; S = set(pts); rows = []
        for y in range(y0, y1 + 1):
            v = 0
            for x in range(x0, x1 + 1):
                v = (v << 1) | ((x, y) in S)
            rows.append(format(v, "0%dx" % ((w + 3) // 4)))
        G[c] = [dx, gw, xo, x0, y0, w, ".".join(rows)]
    out[name] = {"a": f["ascent"], "d": f["descent"], "g": G}
fonts = json.dumps(out, separators=(",", ":"))
def read_icons(path):
    icons, cur = {}, None
    for line in open(path):
        line = line.rstrip("\n")
        if not line.strip() or line.startswith("#"):
            continue
        if "|" in line:
            k, n = [x.strip() for x in line.split("|")]
            cur = icons[k] = {"name": n, "rows": []}
        else:
            cur["rows"].append(line.strip())
    for k, ic in icons.items():
        assert len(ic["rows"]) == 24 and all(len(r) == 24 for r in ic["rows"]), "Symbol %s ist nicht 24 x 24" % k
    return icons
icons = json.dumps(read_icons(os.path.join(here, "icons.txt")), separators=(",", ":"), ensure_ascii=False)
html = open(os.path.join(here, "vorschau.src.html")).read().replace("/*FONTS*/null", fonts).replace("/*ICONS*/null", icons)
open(os.path.join(here, "vorschau.html"), "w").write(html)
print("vorschau.html", len(html) // 1024, "KB")

# Dieselben Symbole in die App (index.html) und als XBM in die Fernbedienungs-Firmware (icons.h)
import re
icon_dict = read_icons(os.path.join(here, "icons.txt"))
app = os.path.join(here, "..", "..", "steckdose", "index.html")
a = open(app).read()
a2 = re.sub(r"/\*ICONS\*/.*?/\*/ICONS\*/", lambda m: "/*ICONS*/const ICONS = " + icons + ";/*/ICONS*/", a, flags=re.S)
if a2 != a:
    open(app, "w").write(a2)
    print("index.html: Symbole aktualisiert")
h = ["// Erzeugt von display/build.py aus display/icons.txt – nicht von Hand ändern.",
     "// 24 x 24 Pixel im XBM-Format für u8g2 drawXBMP.", "#pragma once", "#include <Arduino.h>", ""]
keys = list(icon_dict)
for k in keys:
    data = []
    for r in icon_dict[k]["rows"]:
        for b in range(3):                      # XBM: pro Zeile 3 Bytes, niedrigstes Bit = linkes Pixel
            v = 0
            for i in range(8):
                if r[b * 8 + i] == "#":
                    v |= 1 << i
            data.append("0x%02x" % v)
    h.append("static const uint8_t ICON_%s[] PROGMEM = {%s};" % (k.upper(), ",".join(data)))
h += ["", "struct IconDef { const char* key; const uint8_t* bits; };",
      "static const IconDef ICONS[] = {" + ", ".join('{"%s", ICON_%s}' % (k, k.upper()) for k in keys) + "};",
      "static const int ICON_COUNT = %d;" % len(keys), "",
      "inline const uint8_t* iconBits(const char* key) {",
      "  for (int i = 0; i < ICON_COUNT; i++) if (!strcmp(ICONS[i].key, key)) return ICONS[i].bits;",
      "  return ICON_TASSE;", "}", ""]
open(os.path.join(here, "..", "icons.h"), "w").write("\n".join(h))
print("icons.h:", len(keys), "Symbole")

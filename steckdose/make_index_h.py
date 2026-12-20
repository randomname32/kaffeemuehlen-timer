#!/usr/bin/env python3
"""Erzeugt index_html.h aus index.html (gzip-komprimiert). So liegt die App in der Firmware.

Nach jeder Änderung an index.html einmal ausführen:  python3 make_index_h.py
(flash.sh macht das automatisch.)
"""
import gzip
import os

here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, "index.html")
dst = os.path.join(here, "index_html.h")
raw = open(src, "rb").read()
gz = gzip.compress(raw, compresslevel=9, mtime=0)
lines = [", ".join(f"0x{b:02x}" for b in gz[i:i + 20]) for i in range(0, len(gz), 20)]
with open(dst, "w", encoding="utf-8") as f:
    f.write("// Automatisch erzeugt aus index.html mit make_index_h.py – nicht von Hand ändern.\n")
    f.write("#pragma once\n#include <pgmspace.h>\n")
    f.write(f"const size_t INDEX_HTML_GZ_LEN = {len(gz)};\n")
    f.write("const uint8_t INDEX_HTML_GZ[] PROGMEM = {\n  " + ",\n  ".join(lines) + "\n};\n")
print(f"{dst}: {len(raw)} Bytes → {len(gz)} Bytes gzip")

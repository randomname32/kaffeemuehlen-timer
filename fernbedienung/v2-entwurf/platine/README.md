# Hauptplatine v2 (Entwurf) auf Lochraster 5 × 7 cm

Hauptplatine für das Gehäuse v2 (`../gehaeuse/`), auf einer 5 × 7 cm-Lochrasterplatine (24 Spalten A … X, 18 Reihen).
Lage im Gehäuse: x -35.5 … 34.5, z 2.5 … 52.1. XIAO in den Spalten E/K, erste Pinreihe = Reihe 1 (z 5.5),
USB-Mitte x -11.92. Sechs Säulen: P1/P2 nach Maß gebohrt, P3–P6 = alle vier Ecklöcher. Kerbe fürs Displaykabel an der linken kurzen Seite
(x -35.5 … -33.3, z 10 … 21), Kerbe fürs Schalterkabel hinten rechts. Keine isolierten Drähte.

| Datei | Inhalt |
|---|---|
| `gen5.py` | Raster 5 × 7, Gehäusegrenzen, Säulen, Kerben, Netze, Router, Suche |
| `plan5.py` | `bauplan.svg/.png`, `MASSE.md`, `pinbelegung.md` |
| `placement.json` | gewählte Lösung |

```sh
python3 plan5.py                                                   # Bauplan, MASSE.md, pinbelegung.md
START=placement.json python3 gen5.py suche 2500 1 neu.json         # neue Platzierung suchen
```

Annahme: Die Seite mit den Buchstaben ist oben (zum Display), Spalte A links.

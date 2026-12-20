# Hauptplatine v2b auf 5 × 7 (schräg) – Maße für das Gehäuse

Erzeugt von `plan5.py` aus `placement.json`. Koordinaten wie in `../gehaeuse/gehaeuse.scad`
(x = Breite, Mitte 0; z = Tiefe ab der Rückwand-Außenseite; Draufsicht von oben).

## Platine

- Vorhandene Lochrasterplatine 5 × 7 cm: **x -35.50 … 34.50, z 2.50 … 52.10** (70.00 × 49.60 mm), 1,6 mm, Ebene y 26.4 … 28.0. Beschriftete Seite = oben (zum Display), Spalte A links, Reihe 1 hinten (Rückwand).
- **Kerbe Displaykabel** an der linken kurzen Seite: x -35.50 … -33.30, z 10.00 … 21.00 (2.20 tief × 11.00 lang, nur im Rand links von Spalte A; die ovalen Extra-Pads dort werden angeschnitten, sie sind unbenutzt). Das Displaykabel geht dort nach unten zu J1.
- **Kerbe Schalterkabel** hinten: x 13.00 … 25.00, z 2.50 … 4.50 (12.00 × 2.00 mm, nur im Rand vor Reihe 1). Das Schalterkabel geht dort nach unten zu J3.
- Raster: Loch Spalte c (A … X), Reihe r (1 … 18) bei x = -29.7 + 2,54·(c − A), z = 5.5 + 2,54·(r − 1). Rand bis zur ersten Lochmitte: 5,8 links/rechts, 3,0 hinten, 3,4 vorn.
- **6 Säulen** (Ø 5 von oben, M2 × 4 von unten, Loch Ø 2,2): P1 (4.6, 14.39), P2 (4.6, 47.41), P3 (-33.5, 50.1), P4 (32.5, 50.1), P5 (32.5, 4.5), P6 (-33.5, 4.5). P1/P2 zwischen den Spalten N/O nach Maß bohren (P1 zwischen Reihe 4/5, P2 zwischen Reihe 17/18). P3–P6 sind die Ecklöcher der Platine (Ø ≈ 2, ggf. auf 2,2 aufbohren). Im Umkreis 3 mm keine Teile und Lötstellen.

## Steckverbinder und Lötpunkte

| Teil | Seite | Lage (Pin-Mitten) | Höhe ab Platine |
|---|---|---|---|
| U1 XIAO in 2 × Buchsenleiste 1×7 | unten | Pinreihen x -19.54 (Spalte E) / -4.30 (Spalte K), USB-Mitte x -11.92, z 5.50 … 20.74; XIAO-Platine x -20.82 … -3.02, z 2.62 … 23.62 | 8,5 Buchse + 1,0 Platine + USB-C, tiefster Punkt y ≈ 13,4 |
| J1 Display JST-XH 8 | unten | SDA (-24.62, 13.12), CS (-24.62, 15.66), BLK (-24.62, 18.20), DC (-24.62, 20.74), RES (-24.62, 23.28), VCC (-24.62, 25.82), SCL (-24.62, 28.36), GND (-24.62, 30.90); Körper x -28.02 … -22.27, z 10.67 … 33.07; Stecker von unten | 7,0 Buchse, ca. 15 mit Stecker und Kabelbogen |
| J2 KY-040 JST-XH | unten | CLK (16.02, 8.04), DT (18.56, 8.04), SW (21.10, 8.04), + (23.64, 8.04), GND (26.18, 8.04); Körper x 13.57 … 28.47, z 5.69 … 11.44; Stecker von unten | 7,0 Buchse, ca. 15 mit Stecker und Kabelbogen |
| J3 Schalter JST-XH | unten | Akku (-6.84, 38.52), BAT+ (-9.38, 38.52); Körper x -11.79 … -4.39, z 35.12 … 40.87; Stecker von unten | 7,0 Buchse, ca. 15 mit Stecker und Kabelbogen |
| J4 Akku JST 1,25 | unten | + (-17.00, 43.60), - (-19.54, 43.60); Körper x -21.74 … -14.80, z 41.40 … 45.80; Stecker von unten | ca. 4,5 Buchse, ca. 7 mit Stecker |
| J5 XIAO-Akku JST-XH | unten | BAT+ (-9.38, 30.90), BAT- (-9.38, 28.36); Körper x -11.73 … -5.98, z 25.95 … 33.35; Stecker von unten | 7,0 Buchse, ca. 10 mit Stecker |

## Bauteile oben (unter dem Display)

| Teil | Körper x | Körper z | Höhe |
|---|---|---|---|
| Q1 AO3401A | -17.90 … -13.56 | 17.30 … 21.64 | 1.2 |
| R1 100k | -18.25 … -8.13 | 6.79 … 9.29 | 2.5 |
| R2 220k | -3.01 … 7.11 | 32.19 … 34.69 | 2.5 |
| R3 220k | 17.31 … 27.43 | 27.11 … 29.61 | 2.5 |
| C1 100n | -3.36 … 2.38 | 24.22 … 27.42 | 3.5 |

## Höchste Teile je Seite

- **Oben:** C1 3.5 mm (liegend gebogen), R1–R3 2,5 mm, Q1 1,2 mm. Keine Teile unter dem Schalter (1,5); unter dem KY nur R3 (2,5 ≤ 3,1), am Display-Stecker nur R1 (2,5 ≤ 4,9). Oben sonst nur Lötstellen und Brücken (≤ 1 mm).
- **Unten:** XIAO mit USB-C ca. 13 mm (bis y ≈ 13,4). J1/J2/J3 mit Stecker und Kabelbogen ca. 15 mm, J5 ca. 10 mm, J4 ca. 7 mm, alle außerhalb des Akkubereichs (x ≥ -0.8, z ≥ 15.3) und innerhalb der Platine. Sonst nur Lötstellen und Beinchen (≤ 2 mm).

## Kabelwege

- Display: Dupont-Buchse hinten (x -24 … -4, z ≈ 7), Kabel oben nach links zur Kerbe an der linken Seite (z 10 … 21), dort nach unten und unter der Platine zu J1 (Spalte C, Reihen 4–11). Pinfolge an J1 (Pin 1 hinten): SDA, CS, BLK, DC, RES, VCC, SCL, GND. Das Kabel wird an J1 so gecrimpt.
- Schalter: Kabel durch die rechte Kerbe nach unten zu J3 (unten, vor dem XIAO).
- KY-040: Kabel um die Vorderkante (12 mm frei) nach unten, dann zu J2 hinten rechts.
- Akku: Kabel vom Akku zu J4 unten. XIAO: Kabel von seinen BAT-Pads zu J5 vor dem XIAO.
- Gesteckt wird alles von unten, wenn die Platine an den Säulen sitzt und der Boden ab ist.

## Was noch offen ist

- Pinfolge an J2 = KY-040 (CLK, DT, SW, +, GND), an J3 egal (Schalter), J1 siehe oben.
- Durchmesser der Ecklöcher (P3–P6) nicht gemessen: M2 braucht ca. 2,2.
- Annahme: Die Seite mit den Buchstaben A … X ist oben. Ist sie unten, Bauplan spiegeln (A rechts).

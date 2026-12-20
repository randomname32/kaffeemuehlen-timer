// Testdruck 3: Displayfenster wie Testdruck 2 / Variante A, plus Schraubaufnahmen
//   - Fenster R5, 1 mm Richtung Pins aus der Glasmitte versetzt (Ergebnis Testdruck 2)
//   - Lötstellen-Aussparung nur so breit wie die Stiftleiste, vorn bleiben 0,6 mm
//   - 4 Kernlöcher 1,7 mm für M2-Schrauben (von hinten durch die Platine ins Plastik), Raster 26 × 43 mm
//   - Schraubauflagen 1 mm über der Rückseite: Platine bis Display-Auflage 2,6 mm (Testdruck 3 + 1 mm)
//
// Front liegt auf dem Druckbett, ohne Stützen. Schrauben: M2 × 4 (M2 × 5 stößt vorn an).
// Export: python3 ../build.py (-> ../stl/testdrucke/)

WALL   = 1;                     // Frontwand am Display (1 statt 2 mm)
AA_W   = 27.97; AA_H = 32.63;   // sichtbare Fläche
WIN_R  = 5;                     // Testdruck 1
WIN_DY = 1;                     // Testdruck 2: Fenster 1 mm Richtung Pins
GL_W   = 30.07; GL_H = 37.43;   // Glas
GL_T   = 1.6;                   // Glasdicke = Tiefe der Tasche
CLR    = 0.25;                  // Spiel je Seite in der Tasche
RIM    = 3;                     // Rand
PIN_L  = 7;                     // Lötstellen-Aussparung: Länge ab Glaskante
PIN_W  = 21;                    //   Breite (8 Pins im 2,54er-Raster + Lötzinn)
PIN_SKIN = 0.6;                 //   vorn bleiben 0,6 mm (3,0 mm Platz ab Platine; Testdruck 2 A: 3,4)
FPC_W  = 16; FPC_D = 1.5;       // Flachkabel an der Seite gegenüber den Pins
HOLE_DX = 26; HOLE_DY = 43;     // Lochraster der Platine (Mitte zu Mitte, gemessen)
HOLE_CY = 0;                    // Mitte des Lochrasters zur Glasmitte, + = Richtung Pins (geschätzt)
PILOT  = 1.7;                   // Kernloch für M2 in PLA/PETG
SKIN   = 0.6;                   // vorn bleibt die Front geschlossen
BOSS_H = 1;                     // Schraubauflagen stehen hinten so weit über
BOSS_D = 4.5;

T   = WALL + GL_T;
PKW = GL_W + 2*CLR;  PKH = GL_H + 2*CLR;
PW  = max(PKW, HOLE_DX + 2*RIM) + 2*RIM;
Y0  = min(-PKH/2, HOLE_CY - HOLE_DY/2) - RIM - 1;
Y1  = max(PKH/2 + PIN_L, HOLE_CY + HOLE_DY/2) + RIM;
$fn = 48;

module rrect(w, h, r) { offset(r = r) square([w - 2*r, h - 2*r], center = true); }

module holes() { for (sx = [-1, 1], sy = [-1, 1]) translate([sx * HOLE_DX/2, HOLE_CY + sy * HOLE_DY/2, 0]) children(); }

difference() {
  union() {
    translate([-PW/2, Y0, 0]) cube([PW, Y1 - Y0, T]);
    holes() translate([0, 0, T - 0.01]) cylinder(d = BOSS_D, h = BOSS_H + 0.01);
  }
  translate([0, WIN_DY, -1]) linear_extrude(T + 2) rrect(AA_W, AA_H, WIN_R);            // Fenster
  translate([0, 0, WALL]) linear_extrude(GL_T + 1) square([PKW, PKH], center = true);   // Glas
  translate([-PIN_W/2, PKH/2 - 0.01, PIN_SKIN]) cube([PIN_W, PIN_L + 0.01, T]); // Lötstellen
  translate([0, -(PKH/2 + FPC_D/2), WALL + GL_T/2 + 0.5]) cube([FPC_W, FPC_D + 0.02, GL_T + 1], center = true);
  holes() translate([0, 0, SKIN]) cylinder(d = PILOT, h = T + BOSS_H);                  // Schraublöcher
}

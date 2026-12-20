// Testdruck: Displayfenster für das 1,69"-Display (GERUI ST7789V3)
// Vier Fenster auf einer Platte. Front liegt auf dem Druckbett (glatte Fensterkante, ohne Stützen),
// hinten eine Tasche, in die das Display mit dem Glas nach vorn eingelegt wird.
//
//   1  sichtbare Fläche, Ecken R3
//   2  sichtbare Fläche, Ecken R4   (so ist es im Gehäuse geplant)
//   3  sichtbare Fläche, Ecken R5
//   4  0,3 mm größer je Seite, Ecken R4, vorn 1 mm angefast
//
// Export: python3 ../build.py (-> ../stl/testdrucke/)

WALL   = 2;                     // Frontwand wie im Gehäuse
AA_W   = 27.97; AA_H = 32.63;   // sichtbare Fläche (Maße vom Waveshare-Modul)
GL_W   = 30.07; GL_H = 37.43;   // Glas
GL_T   = 1.6;                   // Glasdicke = Tiefe der Tasche
AA_DY  = 0;                     // Versatz der sichtbaren Fläche im Glas (+ = Richtung FPC/Pins)
CLR    = 0.25;                  // Spiel je Seite in der Tasche
RIM    = 3;                     // Rand um die Tasche
FPC_W  = 16; FPC_D = 1.5;       // Aussparung an beiden Schmalseiten für das Flachkabel
LABEL  = 0.6;                   // Tiefe der Nummern auf der Rückseite

// [Fensterbreite-Zugabe je Seite, Eckradius, Fase vorn]
VARIANTS = [[0, 3, 0], [0, 4, 0], [0, 5, 0], [0.3, 4, 1]];

PW = GL_W + 2*CLR + 2*RIM;      // eine Zelle
PH = GL_H + 2*CLR + 2*RIM;
T  = WALL + GL_T;
$fn = 64;

module rrect(w, h, r) { offset(r = r) square([w - 2*r, h - 2*r], center = true); }

module cell(v, n) {
  grow = v[0]; r = v[1]; ch = v[2];
  difference() {
    translate([-PW/2, -PH/2, 0]) cube([PW, PH, T]);
    // Fenster, optional vorn angefast (wird zur Front hin breiter)
    translate([0, AA_DY, -1]) linear_extrude(T + 2) rrect(AA_W + 2*grow, AA_H + 2*grow, r);
    if (ch > 0)
      translate([0, AA_DY, 0]) hull() {
        translate([0, 0, -0.01]) linear_extrude(0.01) rrect(AA_W + 2*grow + 2*ch, AA_H + 2*grow + 2*ch, r + ch);
        translate([0, 0, ch]) linear_extrude(0.01) rrect(AA_W + 2*grow, AA_H + 2*grow, r);
      }
    // Tasche für das Glas
    translate([0, 0, WALL]) linear_extrude(GL_T + 1) square([GL_W + 2*CLR, GL_H + 2*CLR], center = true);
    // Flachkabel an den Schmalseiten
    for (s = [-1, 1]) translate([0, s * (GL_H/2 + CLR + FPC_D/2), WALL + GL_T/2 + 0.5])
      cube([FPC_W, FPC_D + 0.02, GL_T + 1], center = true);
    // Nummer hinten auf dem Rand (oben beim Drucken)
    translate([-PW/2 + RIM/2 + 0.2, PH/2 - RIM - 4, T - LABEL]) linear_extrude(LABEL + 1)
      rotate(-90) text(str(n), size = 2.6, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
  }
}

for (i = [0:3]) translate([(i % 2) * (PW - 0.01), -floor(i / 2) * (PH - 0.01), 0]) cell(VARIANTS[i], i + 1);

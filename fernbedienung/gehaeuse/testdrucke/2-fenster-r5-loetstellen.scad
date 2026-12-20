// Testdruck 2: Displayfenster R5 mit Aussparung für die Lötstellen der Stiftleiste
// Ergebnis Testdruck 1: Eckradius R5 passt am besten. Die Lötstellen der Pins stehen vorn auf der
// Platine über und drücken gegen den Rahmen, deshalb ist er an der Pin-Seite flacher.
//
//   A  Pin-Seite 2,4 mm ausgespart (vorn bleiben 1,2 mm)
//   B  Pin-Seite ganz offen (Schlitz durch die Platte)
//
// Front liegt auf dem Druckbett, ohne Stützen. Pin-Seite = die Seite mit der breiten Aussparung.
// Export: python3 ../build.py (-> ../stl/testdrucke/)

WALL   = 2;                     // Frontwand wie im Gehäuse
AA_W   = 27.97; AA_H = 32.63;   // sichtbare Fläche (Maße vom Waveshare-Modul)
WIN_R  = 5;                     // aus Testdruck 1
WIN_DY = 0;                      // Versatz Fenster zur Glasmitte, + = Richtung Pins
GL_W   = 30.07; GL_H = 37.43;   // Glas
GL_T   = 1.6;                   // Glasdicke = Tiefe der Tasche
CLR    = 0.25;                  // Spiel je Seite in der Tasche
RIM    = 3;                     // Rand um die Tasche
PIN_L  = 7;                     // Länge der Lötstellen-Aussparung ab Glaskante
FPC_W  = 16; FPC_D = 1.5;       // Flachkabel an der Seite gegenüber den Pins
LABEL  = 0.6;

// [Name, Tiefe der Pin-Aussparung von hinten]
VARIANTS = [["A", 2.4], ["B", 99]];

T   = WALL + GL_T;
PKW = GL_W + 2*CLR;  PKH = GL_H + 2*CLR;      // Tasche
PW  = PKW + 2*RIM;
Y0  = -PKH/2 - RIM;                            // untere Kante der Zelle
Y1  = PKH/2 + PIN_L + RIM;                     // obere Kante (Pin-Seite)
$fn = 64;

module rrect(w, h, r) { offset(r = r) square([w - 2*r, h - 2*r], center = true); }

module cell(v) {
  depth = min(v[1], T + 1);
  difference() {
    translate([-PW/2, Y0, 0]) cube([PW, Y1 - Y0, T]);
    translate([0, WIN_DY, -1]) linear_extrude(T + 2) rrect(AA_W, AA_H, WIN_R);          // Fenster
    translate([0, 0, WALL]) linear_extrude(GL_T + 1) square([PKW, PKH], center = true); // Glas
    // Lötstellen: über die ganze Taschenbreite, ab Glaskante PIN_L lang
    translate([-PKW/2, PKH/2 - 0.01, T - depth]) cube([PKW, PIN_L + 0.01, depth + 1]);
    // Flachkabel auf der Gegenseite
    translate([0, -(PKH/2 + FPC_D/2), WALL + GL_T/2 + 0.5]) cube([FPC_W, FPC_D + 0.02, GL_T + 1], center = true);
    // Kennbuchstabe hinten am unteren Rand
    translate([PW/2 - RIM/2 - 0.2, Y0 + 6, T - LABEL]) linear_extrude(LABEL + 1)
      rotate(90) text(v[0], size = 2.6, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
  }
}

for (i = [0:len(VARIANTS) - 1]) translate([i * (PW - 0.01), 0, 0]) cell(VARIANTS[i]);

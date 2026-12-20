// Testdruck Knopfbohrung: 5 kleine Ringe nur über den abgeflachten Teil der Achse.
// Ziel: die Bohrung finden, bei der der Knopf ohne Kleber fest sitzt.
// v3 (Spiel 0,1) ging nicht drauf, v4 (Spiel 0,4) rutscht ab -> dazwischen testen.
// Kennung: Anzahl Kerben außen = Nummer 1..5.
// Druck: liegend wie gezeichnet (Bohrung senkrecht), ohne Stützen.
//   python3 ../build.py (-> ../stl/testdrucke/5-knopf-passung.stl)

SHAFT_D = 6.0;     // Achse rund (gemessen)
SHAFT_F = 4.5;     // Achse über die Abflachung (gemessen)
CLR = [0.15, 0.20, 0.25, 0.30, 0.35];   // Spiel je Ring, auf Ø und Abflachung gleich
OD = 12;           // Außen-Ø, klein = wenig Filament
H = 10;            // Höhe (1 cm)
CH = 0.4;          // Einführfase unten gegen den Elefantenfuß
PITCH = 16;
$fn = 96;

module dprof(c) {
  d = SHAFT_D + c; f = SHAFT_F + c;
  intersection() { circle(d = d); translate([-d/2, -d/2]) square([d, f]); }
}

module ring(i) {
  c = CLR[i];
  difference() {
    cylinder(d = OD, h = H);
    translate([0, 0, -1]) linear_extrude(H + 2) dprof(c);
    // Fase unten
    translate([0, 0, -0.01]) cylinder(d1 = SHAFT_D + c + 2*CH, d2 = SHAFT_D + c - 0.01, h = CH + 0.01);
    // Kerben: Anzahl = Nummer, auf der runden Seite (gegenüber der Abflachung)
    for (k = [0:i]) rotate(-90 + (k - i/2) * 22) translate([OD/2, 0, -1]) cylinder(d = 1.6, h = H + 2, $fn = 16);
  }
}

for (i = [0:len(CLR) - 1]) translate([i * PITCH, 0, 0]) ring(i);

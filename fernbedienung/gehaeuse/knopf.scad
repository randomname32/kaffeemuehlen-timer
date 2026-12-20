// Drehknopf für den KY-040 (EC11, Achse Ø 6 mm)
// Druck: mit der Unterseite aufs Bett, ohne Stützen. Die Aussparung geht mit 45° in die Bohrung über.
//   python3 build.py -> stl/drehknopf.stl (D-Achse)
//   openscad -D 'SHAFT="riffel"' -o knopf-riffel.stl knopf.scad  (geriffelte Achse, nicht gebraucht)

SHAFT  = "D";      // "D" oder "riffel"
KD     = 25;       // Ø Knopf
KH     = 19;       // Höhe: Achse ragt 18 mm über die Front, Knopf schwebt 1 mm darüber
TOP_CH = 1;        // Fase oben
FLUTES = 24;       // Griffrillen
NUT_D  = 14;       // Aussparung unten für Mutter + Gewindehülse (Mutter M7: ca. 11 mm über Ecken)
NUT_H  = 3.5;      //   gerade Tiefe für Mutter + Scheibe (3–4 mm), darüber 45°-Kegel bis zur Bohrung
                   //   (Gewindehülse Ø 7 ragt bis ca. 5 mm in den Knopf, Kegel ist dort noch Ø 11)
BORE_D = 6.2;      // D-Achse Ø 6: Passungstest Ring 2 sitzt straff; 6,1 zu eng, 6,4 rutscht
FLAT   = 4.7;      //   Maß über die Abflachung (Achse 4,5), Ring 2
D_FROM = 8.5;      //   D-Profil erst ab hier (abgeflachter Teil: obere 9,5 mm der Achse), darunter rund
PRESS_D = 5.85;    // Riffelachse: Presssitz, die Riffeln drücken sich ins Plastik
TOP_SKIN = 1.2;    // über der Achse bleibt so viel stehen
MARK_W = 1.2; MARK_D = 0.6;   // Markierung oben
$fn = 96;

module bore2d() {
  if (SHAFT == "D") intersection() { circle(d = BORE_D); translate([-BORE_D/2, -BORE_D/2]) square([BORE_D, FLAT]); }
  else circle(d = PRESS_D);
}

difference() {
  union() {
    cylinder(d = KD, h = KH - TOP_CH);
    translate([0, 0, KH - TOP_CH]) cylinder(d1 = KD, d2 = KD - 2*TOP_CH, h = TOP_CH);
  }
  for (i = [0:FLUTES-1]) rotate(i * 360/FLUTES) translate([KD/2 + 0.5, 0, -1]) cylinder(r = 1.3, h = KH + 2, $fn = 24);
  translate([0, 0, -1]) cylinder(d = NUT_D, h = NUT_H + 1);
  translate([0, 0, NUT_H - 0.01]) cylinder(d1 = NUT_D, d2 = BORE_D + 0.1, h = (NUT_D - BORE_D - 0.1)/2 + 0.01);   // 45°
  if (SHAFT == "D") {
    step = BORE_D/2 + 0.05 - (FLAT - BORE_D/2);              // Stufe rund → abgeflacht, mit 45° überbrückt
    translate([0, 0, NUT_H - 0.01]) cylinder(d = BORE_D + 0.1, h = D_FROM - step - NUT_H + 0.02);
    hull() {
      translate([0, 0, D_FROM - step]) cylinder(d = BORE_D + 0.1, h = 0.01);
      translate([0, 0, D_FROM]) linear_extrude(0.01) bore2d();
    }
    translate([0, 0, D_FROM]) linear_extrude(KH - TOP_SKIN - D_FROM) bore2d();
  } else translate([0, 0, NUT_H - 0.01]) linear_extrude(KH - TOP_SKIN - NUT_H) bore2d();
  // Markierungslinie oben, zeigt in Richtung der Abflachung
  translate([-MARK_W/2, 2, KH - MARK_D]) cube([MARK_W, KD/2 - 4, MARK_D + 1]);
}

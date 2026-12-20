// Testdruck: Loch + Verdrehsicherung für den Drehgeber, wie in gehaeuse.scad (Wand 2 mm)
// Druck: Front aufs Bett (so wie hier), ohne Stützen. Drehgeber von der offenen Seite (oben) einstecken.
WALL = 2; HOLE_D = 8;          // v2: 7,5 war zu eng
$fn = 64;
difference() {
  translate([-12, -12, 0]) cube([24, 24, WALL]);
  translate([0, 0, -1]) cylinder(d = HOLE_D, h = WALL + 2);
  for (a = [0:90:270]) rotate(a) translate([-1.5, 4.6, 0.5]) cube([3, 3, 2]);
}

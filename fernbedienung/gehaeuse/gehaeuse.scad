// Gehäuse der Fernbedienung, Form D: flache Box, Oberseite 15° geneigt, Display links, Knopf rechts.
// Koordinaten wie in der 3D-Ansicht: x nach rechts, y nach oben, z nach vorne, Einheit mm.
// Die Maße kommen von build.py (-D ...); die Werte hier sind nur Vorgaben.
//
// Druckteile (alle ohne Stützen):
//   part="shell_print"  Gehäuse, Oberseite aufs Bett (Display und Knopf in der ersten Schicht)
//   part="lid_print"    Boden mit Akkuwanne und XIAO-Schienen, Außenseite aufs Bett
//   part="strap_print"  Akku-Bügel, flach
//   part="shell" / "lid" / "strap" = dieselben Teile in Einbaulage (für die 3D-Ansicht)
//   part="xiao_test"    dünne Platte mit 6 XIAO-Sitzen (Weite/Länge) zum Anprobieren
//   part="top_test"     nur die Oberseite als Testdruck (Display, Drehgeber, Schalter anprobieren)

part = "shell";
W = 76; WALL = 2; R = 3;           // Breite, Wand, Kantenradius außen
HF = 40; LS = 68.35; TT = 15;         // Höhe vorn, Länge der Oberseite, Neigung der Oberseite
D  = LS*cos(TT);                   // Tiefe (66)
HB = HF + LS*sin(TT);              // Höhe hinten (57,7)
$fn = 40;

// Display (Testdruck 3c): Fenstermitte bei (DISP_X, sDisp) auf der Oberseite, Pins nach hinten
DISP_X = -14; sDisp = 34.17;
WIN_W = 27.97; WIN_H = 32.63; WIN_R = 5; WIN_DY = 1;
FRONT_T = 1;                       // Deckwand am Display
GL_W = 30.07; GL_H = 37.43; GL_CLR = 0.25;
DH_DX = 26; DH_DY = 43; DH_SEAT = 2.6; DH_BOSS = 4.5;
PIN_W = 21; PIN_L = 5.5; PIN_SKIN = 0.6;
FPC_W = 16; FPC_D = 1.5;
// Drehgeber KY-040: Achse bei (K_X, sK), Platine Richtung hinten (Stiftseite hinten)
K_X = 18; sK = 21.17; HOLE_D = 8;
// Boden (= Deckel): Akku in einer Wanne, Bügel mit 2 × M2 × 8 von oben; XIAO auf zwei Schienen, USB-C hinten
BAT_L = 45; BAT_W = 25; BAT_T = 11; BAT_X0 = -25; BAT_Z0 = 7; BAT_CLR = 0.5; CR_H = 4;
STRAP_GAP = 1; STRAP_T = 2; STRAP_B = 7;
POST_W = 5.2; POST_D = 10;         // Säulen für den Bügel: quer 1,75 mm um das Kernloch (0,3 mm Luft zur Seitenwand), längs dicker (vorher 7)
XIAO_X = 15; XIAO_L = 22; XIAO_W = 18; XIAO_T = 1.2; XIAO_YB = 6;   // Unterkante Platine
// Kippschalter: Gewinde M5, Gehäuse 5,5 × 8 × 7, Beinchen 5, Sicherungsnase 6 mm neben der Achse.
// Sitzt oben hinten hinter dem KY-040 (dessen Stifte sind gekürzt, Kabel angelötet).
SW_X = 18; sSW = 52.17; SW_HOLE = 6;   // Variante B: genau hinter dem Knopf
DOME_LEN = 8;

USB_Y = XIAO_YB + XIAO_T + 1.6;    // Mitte USB-C-Buchse
BTOP = WALL + BAT_T;
STRAP_Y = BTOP + STRAP_GAP;        // Unterkante Bügel
STRAP_ZC = BAT_Z0 + BAT_L/2;
PX = [BAT_X0 - BAT_CLR - POST_W/2, BAT_X0 + BAT_W + BAT_CLR + POST_W/2];   // Säulen für den Bügel, direkt neben dem Akku
// Dome für die Bodenschrauben: weit genug innen, dass um die Senkung in der ersten Schicht ein ganzer Ring bleibt
DX = W/2 - WALL - 2.4; DZ = [WALL + 2.4, D - WALL - 2.4];

// Seitenprofil (z, y), über die Breite extrudiert und um "inset" geschrumpft
module core(inset)
  multmatrix([[0, 0, 1, -W/2 + inset], [0, 1, 0, 0], [1, 0, 0, 0], [0, 0, 0, 1]])
    linear_extrude(W - 2*inset) offset(delta = -inset) polygon([[0, 0], [D, 0], [D, HF], [0, HB]]);
module body(off) minkowski() { core(R); sphere(r = R - off, $fn = 24); }

// Oberseite: x quer, y (= s) von der Vorderkante nach hinten, z nach außen; z = 0 ist die Außenfläche
module top()
  multmatrix([[1, 0, 0, 0], [0, sin(TT), cos(TT), HF], [0, -cos(TT), sin(TT), D], [0, 0, 0, 1]]) children();
module top_inv()
  multmatrix([[1, 0, 0, 0], [0, sin(TT), -cos(TT), -(sin(TT)*HF - cos(TT)*D)], [0, cos(TT), sin(TT), -(cos(TT)*HF + sin(TT)*D)], [0, 0, 0, 1]]) children();

module ycyl(d, h, d2 = -1) rotate([-90, 0, 0]) cylinder(d1 = d, d2 = d2 < 0 ? d : d2, h = h);   // Zylinder entlang +y
module bottom_slab() translate([-W, -10, -10]) cube([2*W, 10 + WALL, D + 20]);

GY   = sDisp - WIN_DY;             // Glasmitte
PKW  = GL_W + 2*GL_CLR; PKH = GL_H + 2*GL_CLR;
SEAT = -(FRONT_T + DH_SEAT);
module disp_xy() for (sx = [-1, 1], sy = [-1, 1]) translate([DISP_X + sx*DH_DX/2, GY + sy*DH_DY/2, 0]) children();
module dome_xy() for (x = [-DX, DX], z = DZ) translate([x, 0, z]) children();

// Dome für die Bodenschrauben, ganz mit den beiden Wänden der Ecke verbunden. Oben läuft der Block
// schräg in die Ecke (≤ 30° zur Senkrechten, beim Druck steht er 15° schräg: bleibt ≤ 45°).
module domes() for (x = [-DX, DX], z = DZ) {
  cx = sign(x)*W/2; cz = z < D/2 ? 0 : D;                       // Außenecke
  hull() {
    translate([x, WALL, z]) ycyl(5.2, DOME_LEN);
    translate([min(x, cx), WALL, min(z, cz)]) cube([abs(cx - x), DOME_LEN, abs(cz - z)]);
    translate([cx - sign(x)*(WALL + 0.5), WALL + DOME_LEN + 10, cz - (cz > 0 ? 1 : -1)*(WALL + 0.5)]) cube(0.01, center = true);
  }
}

module shell() difference() {
  union() {
    // Innenraum nach unten durchziehen: body(WALL) beginnt sonst erst knapp über y = WALL (Haut)
    difference() { body(0); body(WALL); translate([0, -R, 0]) body(WALL); }
    intersection() { body(0); domes(); }
    top() disp_xy() translate([0, 0, SEAT]) cylinder(d = DH_BOSS, h = -SEAT - WALL + 0.5);   // Schraubauflagen Display
  }
  bottom_slab();
  dome_xy() translate([0, WALL - 0.1, 0]) ycyl(1.7, 7.5);                                   // Kernloch M2
  top() {
    translate([DISP_X, sDisp, -6]) linear_extrude(8) offset(r = WIN_R) square([WIN_W - 2*WIN_R, WIN_H - 2*WIN_R], center = true);
    translate([K_X, sK, -6]) cylinder(d = HOLE_D, h = 8);
    // Verdrehsicherung: vier Taschen 2 breit × 3 lang, von innen 1,5 mm tief
    for (a = [0:90:270]) translate([K_X, sK, 0]) rotate(a) translate([-1, 4.6, -WALL - 0.01]) cube([2, 3, 1.51]);
    translate([DISP_X, GY, -10]) linear_extrude(10 - FRONT_T) square([PKW, PKH], center = true);           // Deckwand am Display dünner
    translate([DISP_X - FPC_W/2, GY - PKH/2 - FPC_D, -10]) cube([FPC_W, FPC_D + 0.01, 10 - FRONT_T]);     // Flachkabel
    disp_xy() translate([0, 0, SEAT - 0.01]) cylinder(d = 1.7, h = -SEAT - PIN_SKIN + 0.01);               // Kernloch M2 × 4
    translate([SW_X, sSW, -6]) cylinder(d = SW_HOLE, h = 8);                                                // Kippschalter M5
    // Sicherungsnase: Taschen in allen vier Richtungen, innen, 1,5 tief, außen bleibt zu
    for (a = [0:90:270]) translate([SW_X, sSW, 0]) rotate(a) translate([-1.25, -7, -WALL - 0.01]) cube([2.5, 2, 1.51]);
  }
  intersection() {                                                                          // Lötstellen, außen bleiben PIN_SKIN
    top() translate([DISP_X - PIN_W/2, GY + PKH/2 - 0.01, SEAT]) cube([PIN_W, PIN_L, -SEAT]);
    body(PIN_SKIN);
  }
  // USB-C in der Rückwand, unten offen: die Buchse fährt beim Aufsetzen des Bodens von unten hinein
  translate([XIAO_X - 4.7, -1, -1]) cube([9.4, USB_Y + 1.75 + 1, WALL + 2]);
  translate([XIAO_X - 4.9, -1, WALL - 1]) cube([9.8, USB_Y + 1.95 + 1, 2]);                 // Tasche: Buchse ragt 1 mm über die Platine
}

// Boden: Außenkante gefast, 1 mm auf 2 mm Höhe (liegt beim Druck auf dem Bett)
module section2d() projection(cut = true) translate([0, 0, -WALL]) rotate([90, 0, 0]) body(0);
module lid_plate() rotate([-90, 0, 0]) hull() {
  translate([0, 0, WALL - 0.01]) linear_extrude(0.01) section2d();
  linear_extrude(0.01) offset(delta = -1.0) section2d();
}

// XIAO-Sitz: Auflage nur an den kurzen Seiten (je 1 mm), weil an den Längsseiten die Stiftleisten
// unten herausstehen. Seitenführungen ragen 1 mm über die Platine; links eine Lücke für das Akkukabel,
// das unter die Platine zu den BAT-Pads läuft. Hinten hält die USB-Lasche (z < WALL), vorn der Anschlag.
// y ab Bodenoberkante (WALL), z ab der Innenseite der Rückwand, x ab der Platinenmitte.
XG_W = XIAO_W + 0.10;              // lichte Weite zwischen den Seitenführungen: Testplatte B10 passt
XG_L = XIAO_L - 0.05;              // Rückwand bis Anschlag vorn: L0 passt, "einen Ticken kürzer"
XS_SUP = 1;                        // Breite der Auflagen
XS_GT = 1.2;                       // Dicke der Seitenführungen
XS_STOP = 1.5;                     // Tiefe des Anschlags vorn
XS_CAB = [3, 10];                  // Kabellücke in der linken Führung (z ab Rückwand)
module xiao_seat(gw, gl) {
  h = XIAO_YB - WALL;
  for (z = [0.2, gl - XS_SUP]) translate([-gw/2, 0, WALL + z]) cube([gw, h, XS_SUP]);                     // Auflagen (hinten 0,2 Luft zur Rückwand)
  translate([-gw/2 - XS_GT, 0, WALL + gl]) cube([gw + 2*XS_GT, h + XIAO_T + 0.8, XS_STOP]);              // Anschlag vorn
  translate([gw/2, 0, WALL + 0.5]) cube([XS_GT, h + XIAO_T + 1, gl - 0.5]);                               // Führung rechts
  for (zz = [[0.5, XS_CAB[0]], [XS_CAB[1], gl]])                                                             // Führung links, mit Kabellücke
    translate([-gw/2 - XS_GT, 0, WALL + zz[0]]) cube([XS_GT, h + XIAO_T + 1, zz[1] - zz[0]]);
}

// Testdruck XIAO-Sitz: dünne Platte mit mehreren Weiten/Längen, Aufschrift = Abweichung in 1/100 mm
XT_DW = [0.30, 0.20, 0.10];        // XG_W - XIAO_W
XT_DL = [0.10, 0.00];              // XG_L - XIAO_L
module xiao_test() {
  pw = XIAO_W + 2*XS_GT + 4; pl = WALL + XIAO_L + 0.1 + XS_STOP + 3;
  for (i = [0:len(XT_DW)-1], j = [0:len(XT_DL)-1]) translate([i*pw, 0, j*pl]) {
    gw = XIAO_W + XT_DW[i]; gl = XIAO_L + XT_DL[j];
    translate([-pw/2, 0, -1]) cube([pw, 1, pl]);                              // Platte 1 mm
    translate([0, 0.99, 0]) {                                                                                  // Sitz wie im Boden, Boden-Oberkante hier bei y = 1
      xiao_seat(gw, gl);
      translate([-4.6, 0, WALL - 1.8]) cube([9.2, USB_Y - 1.6 - 0.3 - WALL, 1.8]);                          // wie die USB-Lasche: Anschlag hinten
    }
    translate([0, 0.99, WALL + gl/2]) rotate([-90, 0, 0]) linear_extrude(0.4)
      text(str("B", round(XT_DW[i]*100), " L", round(XT_DL[j]*100)), size = 3, halign = "center", valign = "center");
  }
}

// Kleinteile-Platine: Lochraster 26,5 × 20,1 mm, 2 Löcher an einer kurzen Seite (16 mm auseinander,
// 2 mm vom Rand). Steht senkrecht vor dem XIAO-Halter, Bauteile nach vorn, und ist an einer Säule an der
// rechten Seite mit 2 × M2 × 6 verschraubt. Flach passt sie nicht: vorn rechts sitzt der Dom, links der Akku.
PB_L = 26.5; PB_H = 20.1; PB_T = 1.6;
PB_X1 = W/2 - WALL - 1.5;          // rechte Kante, 1,5 mm Luft zur Seitenwand: Platz für eine dicke Säule rechts vom Loch
PB_Y0 = WALL + 1;                  // Unterkante, 1 mm über dem Boden
PB_Z  = 33.4;                      // Rückseite (Lötseite) der Platine, vor der Säule für den XIAO-Halter
PB_HX = PB_X1 - 2.05;              // Löcher
PB_HY = [PB_Y0 + 2.05, PB_Y0 + 18.05];
PB_PD = 9;                         // Tiefe der Säule (vorher 5, brach beim Einschrauben). Schraube M2 × 6: 1,6 Platine + 4,4 im Kunststoff
module pb_post() difference() {
  translate([PB_HX - 4, WALL - 0.01, PB_Z - PB_PD]) cube([4 + W/2 - WALL - 0.4 - PB_HX, PB_HY[1] + 3 - WALL, PB_PD]);   // bis 0,4 an die Seitenwand
  for (y = PB_HY) translate([PB_HX, y, PB_Z - PB_PD - 0.5]) cylinder(d = 1.8, h = PB_PD + 1);
}
module perfboard() difference() {   // nur für die 3D-Ansicht und die Kollisionsprüfung
  translate([PB_X1 - PB_L, PB_Y0, PB_Z]) cube([PB_L, PB_H, PB_T]);
  for (y = PB_HY) translate([PB_HX, y, PB_Z - 1]) cylinder(d = 2.2, h = 4);
}

// Säule für den Bügel. Reicht die Kleinteile-Platine bis über die rechte Säule (kleines Gehäuse), endet diese 0,4 vor ihr.
module strap_post(x) {
  z0 = STRAP_ZC - POST_D/2;
  z1 = (x > 0 && PB_X1 - PB_L < x + POST_W/2 + 0.3) ? min(STRAP_ZC + POST_D/2, PB_Z - 0.4) : STRAP_ZC + POST_D/2;
  translate([x - POST_W/2, WALL - 0.01, z0]) cube([POST_W, STRAP_Y - WALL, z1 - z0]);
}

module lid() difference() {
  union() {
    lid_plate();
    // Akkuwanne: 1,2 mm Rand, CR_H hoch. Hinten nur ein Steg in der Mitte: Das Kabel kommt an einer Ecke der kurzen Seite raus
    translate([0, WALL - 0.01, 0]) difference() {
      translate([BAT_X0 - BAT_CLR - 1.2, 0, BAT_Z0 - BAT_CLR - 1.2]) cube([BAT_W + 2*BAT_CLR + 2.4, CR_H, BAT_L + 2*BAT_CLR + 2.4]);
      translate([BAT_X0 - BAT_CLR, -1, BAT_Z0 - BAT_CLR]) cube([BAT_W + 2*BAT_CLR, CR_H + 2, BAT_L + 2*BAT_CLR]);
      for (x = [BAT_X0 - BAT_CLR - 2, BAT_X0 + BAT_W - 6]) translate([x, -1, BAT_Z0 - 5]) cube([BAT_CLR + 8, CR_H + 2, 6]);
      dome_xy() translate([0, -1, 0]) ycyl(2*(2.6 + 0.3), CR_H + 2);   // Platz für die Dome
    }
    for (x = PX) strap_post(x);                                                                                       // Säulen für den Bügel
    translate([XIAO_X, WALL - 0.01, 0]) xiao_seat(XG_W, XG_L);                                                    // XIAO-Auflage und Führung
    translate([XIAO_X - XC_W/2 - 1.5, WALL - 0.01, XC_Z0]) cube([XC_W + 3, XC_Y - WALL, XC_PD]);                     // Säule für den XIAO-Halter
    pb_post();                                                                                                        // Säule für die Kleinteile-Platine
    translate([XIAO_X - 4.6, WALL - 0.01, 0.2]) cube([9.2, USB_Y - 1.6 - 0.3 - WALL, WALL - 0.2]);                    // füllt den USB-Schlitz unter der Buchse
  }
  dome_xy() { translate([0, -1, 0]) ycyl(2.4, WALL + 2); translate([0, -0.01, 0]) ycyl(4.2, 0.9, 2.4); }   // Senkkopf M2 × 8 (Kopf Ø 3,8)
  for (x = PX) translate([x, STRAP_Y - 7, STRAP_ZC]) ycyl(1.7, 7.1);                                         // Kernloch M2
  translate([XIAO_X, XC_Y - 7, XC_Z0 + XC_PD/2]) ycyl(1.7, 7.1);
}

// XIAO-Halter: quer geht nicht wegen der Stiftleisten. Deshalb ein Arm, der vorn auf einer Säule
// verschraubt ist (1 × M2 × 8) und frei nach hinten über die Platinenmitte ragt, zwischen den Stiftleisten.
// Er drückt über 1 mm Schaumpolster auf das Abschirmblech; USB-Buchse und U.FL bleiben frei.
XC_W = 8;                                             // Armbreite (Stiftleisten innen 13 mm auseinander, U.FL bei +5,8)
XC_Z0 = WALL + XG_L + XS_STOP;                        // Säule direkt vor dem Anschlag
XC_PD = 6.5;                                          // Säulentiefe
XC_Y = XIAO_YB + XIAO_T + 1.6 + 1;                    // Unterkante Arm: Abschirmblech 1,6 hoch + 1 mm Schaum
XC_T = 2.5;
module xclamp() difference() {
  union() {
    translate([XIAO_X - XC_W/2, XC_Y, WALL + 9]) cube([XC_W, XC_T, XC_Z0 + XC_PD - WALL - 9]);
    translate([XIAO_X - XC_W/2 - 1.5, XC_Y, XC_Z0]) cube([XC_W + 3, XC_T, XC_PD]);   // breiter über der Säule
  }
  translate([XIAO_X, XC_Y - 1, XC_Z0 + XC_PD/2]) ycyl(2.4, XC_T + 2);
}

module strap() difference() {
  translate([PX[0] - POST_W/2, STRAP_Y, STRAP_ZC - STRAP_B/2]) cube([PX[1] - PX[0] + POST_W, STRAP_T, STRAP_B]);
  for (x = PX) translate([x, STRAP_Y - 1, STRAP_ZC]) ycyl(2.4, STRAP_T + 2);
}

if (part == "shell") shell();
else if (part == "shell_print") rotate([0, 180, 0]) top_inv() shell();
else if (part == "top_test") rotate([0, 180, 0]) top_inv() intersection() {   // nur die Oberseite, 4,6 mm tief: Testdruck
  shell();
  top() translate([-W, -10, -4.6]) cube([2*W, LS + 20, 4.7]);
}
else if (part == "lid") lid();
else if (part == "lid_print") rotate([90, 0, 0]) lid();
else if (part == "strap_print") translate([0, 0, -STRAP_Y]) rotate([90, 0, 0]) strap();
else if (part == "xclamp") xclamp();
else if (part == "perfboard") perfboard();
else if (part == "xiao_test") rotate([90, 0, 0]) xiao_test();
else if (part == "xclamp_print") translate([0, 0, -XC_Y]) rotate([90, 0, 0]) xclamp();
else strap();

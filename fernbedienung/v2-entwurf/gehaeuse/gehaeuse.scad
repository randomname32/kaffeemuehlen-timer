// Gehäuse v2 der Fernbedienung (Entwurf, „v2b“): Form wie v1 +1 cm (Oberseite 15° geneigt, Display links, Knopf rechts),
// aber mit Hauptplatine v2b waagrecht auf 3 Säulen von oben, Display per Kabel, Wippschalter in der Rückwand.
// Abgeleitet von ../../gehaeuse/gehaeuse.scad (v1), das unverändert bleibt.
// Koordinaten: x nach rechts, y nach oben, z nach vorne (z = 0 Außenseite Rückwand), Einheit mm.
// Die Maße kommen von build.py (-D ...); die Werte hier sind nur Vorgaben.
//
// Teile: part="shell" / "lid" / "strap" (Einbaulage), "shell_print" / "lid_print" / "strap_print" (Drucklage),
//        "board" (Hauptplatine v2b, nur für die 3D-Ansicht und die Kollisionsprüfung)

part = "shell";
W = 76; WALL = 2; R = 3;
HF = 40; LS = 68.35; TT = 15;
D  = LS*cos(TT);
HB = HF + LS*sin(TT);
$fn = 40;

// Display wie v1 (Testdruck 3c), Stiftleiste hinten
DISP_X = -14; sDisp = 34.17;
WIN_W = 27.97; WIN_H = 32.63; WIN_R = 5; WIN_DY = 1;
FRONT_T = 1;
GL_W = 30.07; GL_H = 37.43; GL_CLR = 0.25;
DH_DX = 26; DH_DY = 43; DH_SEAT = 2.6; DH_BOSS = 4.5;
PIN_W = 21; PIN_L = 5.5; PIN_SKIN = 0.6;
FPC_W = 16; FPC_D = 1.5;
// Knopf mittig neben dem Display (gleiches s wie die Displaymitte)
K_X = 18; sK = 33.17; HOLE_D = 8;
// Akku rechts unter dem KY-040, Bügel wie v1
BAT_L = 45; BAT_W = 25; BAT_T = 11; BAT_X0 = 4.9; BAT_Z0 = 17.0; BAT_CLR = 0.5; CR_H = 4;
STRAP_GAP = 1; STRAP_T = 2; STRAP_B = 7;
POST_W = 5.2; POST_D = 10;
// Hauptplatine (../platine/MASSE.md)
HP_TOP = 28; HP_T = 1.6;
HP_X0 = -35.5; HP_X1 = 34.5; HP_Z0 = 2.5; HP_Z1 = 52.1;        // vorhandene 5 × 7-Platine, ../platine/MASSE.md
NOTCHES = [[-35.5, -33.3, 10.0, 21.0], [13.0, 25.0, 2.5, 4.5]];   // Kerben (x0, x1, z0, z1): Displaykabel links, Schalterkabel hinten
POSTS = [[4.6, 14.39], [4.6, 47.41], [-33.5, 50.1], [32.5, 50.1], [32.5, 4.5], [-33.5, 4.5]];   // P1, P2 gebohrt; P3–P6 Ecklöcher der Platine
HP_POST_D = 5;                                   // Säule Ø 5, oben zur Deckwand hin in z auf 9 mm verbreitert
// XIAO hängt unten an der Platine, USB-C hinten
XIAO_X = -11.92; XIAO_L = 22; XIAO_W = 18;
USB_Y = HP_TOP - HP_T - 11.3;                    // 15,1
USB_FILL = USB_Y - 1.6 - 0.3;                     // Oberkante Füllklotz (0,3 unter der Buchse)
USB_TG = 1.5;                                     // Feder/Nut: so viel breiter als der Schlitz, je Seite
// Wippschalter in der Rückwand (Modell offen): Ausschnitt B × H, Mitte (SW_X, SW_Y)
SW_X = 18.5; SW_Y = 40; SW_CW = 10; SW_CH = 15;
DOME_LEN = 8;
// Führungsstege im Boden: je Ecke 2 Stege innen an den Wänden, neben den Schraubdomen. Lang × dick × hoch, Luft zur Wand.
GD_L = 8; GD_T = 1.5; GD_H = 3.5; GD_CLR = 0.2; GD_CH = 1.2;   // GD_CH: Anlaufschräge oben außen
GD_SIDE_Z = [9, D - 9 - GD_L];                                  // an den Seitenwänden (z-Anfang)
GD_END_X = [-30, 22];                                           // an Rück- und Vorderwand (x-Anfang); vorn rechts liegt die Akkuwanne an

BTOP = WALL + BAT_T;
STRAP_Y = BTOP + STRAP_GAP;
STRAP_ZC = BAT_Z0 + BAT_L/2;
PX = [BAT_X0 - BAT_CLR - POST_W/2, BAT_X0 + BAT_W + BAT_CLR + POST_W/2];
DX = W/2 - WALL - 2.4; DZ = [WALL + 2.4, D - WALL - 2.4];

module core(inset)
  multmatrix([[0, 0, 1, -W/2 + inset], [0, 1, 0, 0], [1, 0, 0, 0], [0, 0, 0, 1]])
    linear_extrude(W - 2*inset) offset(delta = -inset) polygon([[0, 0], [D, 0], [D, HF], [0, HB]]);
module body(off) minkowski() { core(R); sphere(r = R - off, $fn = 24); }

module top()
  multmatrix([[1, 0, 0, 0], [0, sin(TT), cos(TT), HF], [0, -cos(TT), sin(TT), D], [0, 0, 0, 1]]) children();
module top_inv()
  multmatrix([[1, 0, 0, 0], [0, sin(TT), -cos(TT), -(sin(TT)*HF - cos(TT)*D)], [0, cos(TT), sin(TT), -(cos(TT)*HF + sin(TT)*D)], [0, 0, 0, 1]]) children();

module ycyl(d, h, d2 = -1) rotate([-90, 0, 0]) cylinder(d1 = d, d2 = d2 < 0 ? d : d2, h = h);
module bottom_slab() translate([-W, -10, -10]) cube([2*W, 10 + WALL, D + 20]);

GY   = sDisp - WIN_DY;
PKW  = GL_W + 2*GL_CLR; PKH = GL_H + 2*GL_CLR;
SEAT = -(FRONT_T + DH_SEAT);
module disp_xy() for (sx = [-1, 1], sy = [-1, 1]) translate([DISP_X + sx*DH_DX/2, GY + sy*DH_DY/2, 0]) children();
module dome_xy() for (x = [-DX, DX], z = DZ) translate([x, 0, z]) children();

module domes() for (x = [-DX, DX], z = DZ) {
  cx = sign(x)*W/2; cz = z < D/2 ? 0 : D;
  hull() {
    translate([x, WALL, z]) ycyl(5.2, DOME_LEN);
    translate([min(x, cx), WALL, min(z, cz)]) cube([abs(cx - x), DOME_LEN, abs(cz - z)]);
    translate([cx - sign(x)*(WALL + 0.5), WALL + DOME_LEN + 10, cz - (cz > 0 ? 1 : -1)*(WALL + 0.5)]) cube(0.01, center = true);
  }
}

// Säulen für die Hauptplatine: von der Deckwand bis zur Platinenoberseite. Unten Ø 5, oben breiter (Fuß an der Deckwand).
// Die Säule an der Wand (P3) ist mit der Seitenwand verbunden.
function top_y(z) = HF + (D - z)*tan(TT);
module hp_posts() for (p = POSTS) {
  x = p[0]; z = p[1]; yt = top_y(z) + 1;
  translate([x, HP_TOP, z]) ycyl(HP_POST_D, yt - HP_TOP);
  hull() for (dz = [-2, 2])                                          // Fuß: nur in z breiter (9 lang, 5 breit), daneben liegen Display und KY
    translate([x, 0, z + dz]) { translate([0, top_y(z) - WALL/cos(TT) - 7, 0]) ycyl(HP_POST_D, 0.01); translate([0, top_y(z) - 2, 0]) ycyl(HP_POST_D, 3); }
  if (abs(x) > W/2 - WALL - HP_POST_D)                               // an der Seitenwand: Steg zur Wand
    translate([min(x, sign(x)*(W/2 - 1)), HP_TOP, z - HP_POST_D/2 + 0.5]) cube([abs(sign(x)*(W/2 - 1) - x), yt - HP_TOP, HP_POST_D - 1]);
}

module shell() difference() {
  union() {
    difference() { body(0); body(WALL); translate([0, -R, 0]) body(WALL); }
    intersection() { body(0); domes(); }
    top() disp_xy() translate([0, 0, SEAT]) cylinder(d = DH_BOSS, h = -SEAT - WALL + 0.5);
    intersection() { body(0.5); hp_posts(); }
  }
  bottom_slab();
  dome_xy() translate([0, WALL - 0.1, 0]) ycyl(1.7, 7.5);
  for (p = POSTS) translate([p[0], HP_TOP - 0.1, p[1]]) ycyl(1.7, 6.5);                    // Kernloch M2 × 4 von unten
  top() {
    translate([DISP_X, sDisp, -6]) linear_extrude(8) offset(r = WIN_R) square([WIN_W - 2*WIN_R, WIN_H - 2*WIN_R], center = true);
    translate([K_X, sK, -6]) cylinder(d = HOLE_D, h = 8);
    for (a = [0:90:270]) translate([K_X, sK, 0]) rotate(a) translate([-1, 4.6, -WALL - 0.01]) cube([2, 3, 1.51]);
    translate([DISP_X, GY, -10]) linear_extrude(10 - FRONT_T) square([PKW, PKH], center = true);
    translate([DISP_X - FPC_W/2, GY - PKH/2 - FPC_D, -10]) cube([FPC_W, FPC_D + 0.01, 10 - FRONT_T]);
    disp_xy() translate([0, 0, SEAT - 0.01]) cylinder(d = 1.7, h = -SEAT - PIN_SKIN + 0.01);
  }
  intersection() {
    top() translate([DISP_X - PIN_W/2, GY + PKH/2 - 0.01, SEAT]) cube([PIN_W, PIN_L, -SEAT]);
    body(PIN_SKIN);
  }
  // USB-C in der Rückwand, unten offen: Der XIAO wird von unten auf die Platine gesteckt, die Buchse fährt dabei in den Schlitz.
  translate([XIAO_X - 4.7, -1, -1]) cube([9.4, USB_Y + 1.75 + 1, WALL + 2]);
  translate([XIAO_X - 4.9, -1, WALL - 1]) cube([9.8, USB_Y + 1.95 + 1, 2]);
  // Nut für die Feder des Füllklotzes: innere Wandhälfte unter der Buchse, je USB_TG breiter als der Schlitz
  translate([XIAO_X - 4.7 - USB_TG - 0.1, -1, WALL - 1]) cube([9.4 + 2*USB_TG + 0.2, USB_FILL + 0.2 + 1, 2]);
  // Wippschalter
  translate([SW_X - SW_CW/2, SW_Y - SW_CH/2, -1]) cube([SW_CW, SW_CH, WALL + 2]);
}

module section2d() projection(cut = true) translate([0, 0, -WALL]) rotate([90, 0, 0]) body(0);
module lid_plate() rotate([-90, 0, 0]) hull() {
  translate([0, 0, WALL - 0.01]) linear_extrude(0.01) section2d();
  linear_extrude(0.01) offset(delta = -1.0) section2d();
}

// Steg-Profil: X = Abstand von der Wand nach innen, Y = Höhe. Anlaufschräge oben an der Wandseite.
module guide_prof() polygon([[0, 0], [GD_T, 0], [GD_T, GD_H], [GD_CH*0.6, GD_H], [0, GD_H - GD_CH]]);
module guides() {
  xi = W/2 - WALL - GD_CLR; zi0 = WALL + GD_CLR; zi1 = D - WALL - GD_CLR;
  for (z = GD_SIDE_Z, m = [0, 1]) mirror([m, 0, 0])                                      // Seitenwände
    translate([-xi, WALL - 0.01, z]) linear_extrude(GD_L) guide_prof();
  for (x = GD_END_X) {                                                                    // Rückwand (und vorn links)
    translate([x, WALL - 0.01, zi0]) multmatrix([[0, 0, 1, 0], [0, 1, 0, 0], [1, 0, 0, 0], [0, 0, 0, 1]]) linear_extrude(GD_L) guide_prof();
    if (x < 0) translate([x, WALL - 0.01, zi1]) mirror([0, 0, 1]) multmatrix([[0, 0, 1, 0], [0, 1, 0, 0], [1, 0, 0, 0], [0, 0, 0, 1]]) linear_extrude(GD_L) guide_prof();
  }
}

module strap_post(x) {
  z0 = STRAP_ZC - POST_D/2;
  translate([x - POST_W/2, WALL - 0.01, z0]) cube([POST_W, STRAP_Y - WALL, POST_D]);
}

module lid() difference() {
  union() {
    lid_plate();
    translate([0, WALL - 0.01, 0]) difference() {
      translate([BAT_X0 - BAT_CLR - 1.2, 0, BAT_Z0 - BAT_CLR - 1.2]) cube([BAT_W + 2*BAT_CLR + 2.4, CR_H, BAT_L + 2*BAT_CLR + 2.4]);
      translate([BAT_X0 - BAT_CLR, -1, BAT_Z0 - BAT_CLR]) cube([BAT_W + 2*BAT_CLR, CR_H + 2, BAT_L + 2*BAT_CLR]);
      for (x = [BAT_X0 - BAT_CLR - 2, BAT_X0 + BAT_W - 6]) translate([x, -1, BAT_Z0 - 5]) cube([BAT_CLR + 8, CR_H + 2, 6]);   // Kabel hinten
      dome_xy() translate([0, -1, 0]) ycyl(2*(2.6 + 0.3), CR_H + 2);
    }
    for (x = PX) strap_post(x);
    guides();
    translate([XIAO_X - 4.6, WALL - 0.01, 0.2]) cube([9.2, USB_FILL - WALL, 1.0 - 0.2]);   // füllt den USB-Schlitz unter der Buchse (äußere Wandhälfte)
    translate([XIAO_X - 4.6 - USB_TG, WALL - 0.01, 1.0]) cube([9.2 + 2*USB_TG, USB_FILL - WALL, WALL - 1.0]);   // Feder: innere Wandhälfte, verdeckt den Spalt
  }
  dome_xy() { translate([0, -1, 0]) ycyl(2.4, WALL + 2); translate([0, -0.01, 0]) ycyl(4.2, 0.9, 2.4); }
  for (x = PX) translate([x, STRAP_Y - 7, STRAP_ZC]) ycyl(1.7, 7.1);
}

module strap() difference() {
  translate([PX[0] - POST_W/2, STRAP_Y, STRAP_ZC - STRAP_B/2]) cube([PX[1] - PX[0] + POST_W, STRAP_T, STRAP_B]);
  for (x = PX) translate([x, STRAP_Y - 1, STRAP_ZC]) ycyl(2.4, STRAP_T + 2);
}

module board() difference() {
  translate([HP_X0, HP_TOP - HP_T, HP_Z0]) cube([HP_X1 - HP_X0, HP_T, HP_Z1 - HP_Z0]);
  for (n = NOTCHES) translate([n[0] - 0.01, HP_TOP - HP_T - 1, n[2] - 1]) cube([n[1] - n[0] + 0.02, HP_T + 2, n[3] - n[2] + 1]);
  for (p = POSTS) translate([p[0], HP_TOP - HP_T - 1, p[1]]) ycyl(2.2, HP_T + 2);
}

if (part == "shell") shell();
else if (part == "shell_print") rotate([0, 180, 0]) top_inv() shell();
else if (part == "lid") lid();
else if (part == "lid_print") rotate([90, 0, 0]) lid();
else if (part == "strap") strap();
else if (part == "strap_print") translate([0, 0, -STRAP_Y]) rotate([90, 0, 0]) strap();
else if (part == "board") board();
else if (part == "parts") parts_check();

// Nur für die Kollisionsprüfung: Bauteile, die nicht als STL im Gehäuse stecken
module parts_check() {
  top() {
    translate([DISP_X - 15.75, GY - 23.5, -5.2]) cube([31.5, 47, 1.6]);                        // Displayplatine
    translate([DISP_X - 10.3, GY + 22.4 - 1.3, -5.2 - 2.5 - 14]) cube([20.6, 2.6, 16.5]);      // Stiftleiste + Dupont-Buchse
    translate([K_X - 9.5, sK - 22, -WALL - 6.5 - 1.6 - 1.5]) cube([19, 32, 1.6 + 1.5]);        // KY-Platine + Lötstellen unten
    translate([K_X - 6.2, sK - 6.3, -WALL - 6.5]) cube([12.4, 12.6, 6.5 - 0.01]);              // EC11
  }
  translate([SW_X - SW_CW/2 + 0.2, SW_Y - SW_CH/2 + 0.2, WALL + 0.01]) cube([SW_CW - 0.4, SW_CH - 0.4, 18]);   // Wippschalter innen
}

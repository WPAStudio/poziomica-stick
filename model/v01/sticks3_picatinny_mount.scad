// =====================================================================
//  Uchwyt Picatinny (MIL-STD-1913) dla M5Stack StickS3 (K150)
//  Anti-cant + timer.  OpenSCAD 2021+
//
//  Urzadzenie przykrecane od tylu 2 srubami M2 do otworow w obudowie.
//  Ekran do strzelca, boki i przod wolne (KEY1, KEY2, zasilanie, USB-C).
//  Zacisk: stala szczeka + ruchoma szczeka sciagana sruba M3, ktora
//  przechodzi przez rowek szyny (dziala jak bolec oporowy -> brak luzu).
//
//  Ukladu wspolrzednych: szyna wzdluz Y (+Y = w strone lufy), X = w prawo,
//  Z = w gore, gora szyny na Z=0, os szyny na X=0.
//
//  part = "assembly" (podglad), "body", "jaw", "print" (obie czesci do druku)
// =====================================================================

part = "assembly";              // [assembly, body, jaw, print]

// --- Urzadzenie ------------------------------------------------------
orientation = "usb_up";         // [usb_up, usb_down, landscape_left, landscape_right]
//   usb_up   = pionowo, USB-C na gorze (zalecane: wolny dostep do USB;
//              w menu Sticka ustaw "Ekran 180")
//   usb_down = pionowo, USB-C na dole (zwieksz lift, zeby wlozyc kabel)
dev_w   = 24.0;                 // szerokosc StickS3
dev_h   = 48.0;                 // dlugosc StickS3
dev_t   = 15.0;                 // grubosc (tylko podglad)
dev_r   = 3.0;                  // promien naroznikow
// otwory montazowe z tylu (od konca z USB-C), wg modelu M5 (K150 StickS3.stl)
hole_v  = 8.5;                  // odleglosc od konca z USB-C
hole_u  = [3.0, 21.0];          // odleglosc od lewej krawedzi (rozstaw 18 mm)

lift      = 3.0;                // przerwa miedzy gora zacisku a dolem urzadzenia
offset_x  = 0.0;                // przesuniecie urzadzenia w bok od osi szyny

// --- Plyta i sruby M2 -------------------------------------------------
plate_t     = 4.0;              // grubosc plyty
m2_clear    = 2.4;              // otwor przelotowy M2
m2_head_d   = 4.2;              // gniazdo lba (DIN 912 / ISO 7380 M2)
m2_head_dep = 2.0;              // glebokosc gniazda -> sruba M2x4 wchodzi ~2 mm w obudowe

// --- Szyna Picatinny (MIL-STD-1913) ----------------------------------
rail_top_w  = 15.67;            // gorna plaszczyzna (0.617")
rail_max_w  = 21.21;            // szerokosc na wierzcholkach "V" (0.835")
rail_v_z    = -(rail_max_w - rail_top_w) / 2;   // -2.77 (45 stopni)
slot_w      = 5.23;             // rowek (0.206")
slot_depth  = 3.0;              // glebokosc rowka (0.118")
slot_pitch  = 10.01;

clr         = 0.20;             // luz na skosach 45 st. (druk)
v_clr       = 0.30;             // luz na wierzcholkach V

// --- Zacisk -----------------------------------------------------------
clamp_len   = 20.0;             // dlugosc wzdluz szyny
clamp_half  = 16.5;             // polowa szerokosci
top_t       = 5.0;              // grubosc nad szyna
jaw_bot     = -5.0;             // dol szczek (powyzej szyjki szyny)
pocket_h    = 2.0;              // kieszen na ruchoma szczeke (w korpusie)
pocket_in   = 9.5;              // jak daleko do srodka moze wejsc szczeka
jaw_gap     = 0.6;              // poczatkowy luz szczeki w kieszeni

m3_d        = 3.4;              // otwor M3
m3_z        = -slot_depth + 1.5 + 0.15;        // sruba M3 lezy w rowku szyny (nad jego dnem)
m3_head_d   = 6.0;  m3_head_dep = 3.5;         // leb M3 (DIN 912)
m3_nut_af   = 5.6;  m3_nut_dep  = 3.5;         // nakretka M3 (5.5 mm)
bolt_y      = clamp_len - 5.5;                 // sruba M3 w jednym rowku...
lug_y       = bolt_y - slot_pitch;             // ...a bolec oporowy w sasiednim
lug_w       = 5.0;  lug_h = 2.5;               // bolec 5 mm (rowek 5.23 mm)

// --- Wzmocnienia ------------------------------------------------------
gusset_t    = 3.0;
gusset_len  = clamp_len - plate_t - 1;

$fn = 48;
eps = 0.01;

// =====================================================================
//  Geometria urzadzenia (w ukladzie plyty: X w bok, Z w gore)
// =====================================================================
landscape = (orientation == "landscape_left" || orientation == "landscape_right");
box_w = landscape ? dev_h : dev_w;      // szerokosc w X
box_h = landscape ? dev_w : dev_h;      // wysokosc w Z
dev_z0 = top_t + lift;                  // dolna krawedz urzadzenia

// pozycje otworow (x, z) po obrocie urzadzenia
function hole_xz(u) =
    orientation == "usb_up"          ? [offset_x + u - dev_w/2,           dev_z0 + dev_h - hole_v] :
    orientation == "usb_down"        ? [offset_x + dev_w/2 - u,           dev_z0 + hole_v] :
    orientation == "landscape_left"  ? [offset_x - dev_h/2 + hole_v,      dev_z0 + u] :
                                       [offset_x + dev_h/2 - hole_v,      dev_z0 + dev_w - u];

module rounded_rect(w, h, r) {
    offset(r) offset(-r) square([w, h]);
}

// obrys urzadzenia w plaszczyznie XZ (do plyty i podgladu)
module dev_outline2d() {
    translate([offset_x - box_w/2, dev_z0]) rounded_rect(box_w, box_h, dev_r);
}

// =====================================================================
//  Profil zacisku (XZ), wyciagany wzdluz Y
// =====================================================================
// os wewnetrznej powierzchni szczeki (prawa strona; lewa = lustro)
lip_x_at_v   = rail_max_w/2 + clr * sqrt(2);              // ~10.89 na wysokosci V
lip_x_at_bot = lip_x_at_v + (jaw_bot - rail_v_z);         // skos 45 st.

module fixed_jaw_profile() {   // lewa szczeka (czesc korpusu)
    mirror([1, 0]) polygon([
        [rail_max_w/2 + v_clr, 0],
        [clamp_half, 0],
        [clamp_half - 1.0, jaw_bot],        // lekka faza zewnetrzna
        [lip_x_at_bot, jaw_bot],
        [lip_x_at_v, rail_v_z],
        [rail_max_w/2 + v_clr, rail_v_z]
    ]);
}

module body_profile() {
    union() {
        // plyta nad szyna z fazami
        polygon([
            [-clamp_half, 0], [clamp_half, 0],
            [clamp_half, top_t - 1.2], [clamp_half - 1.2, top_t],
            [-clamp_half + 1.2, top_t], [-clamp_half, top_t - 1.2]
        ]);
        fixed_jaw_profile();
    }
}

module jaw_profile() {         // prawa, ruchoma szczeka
    polygon([
        [rail_max_w/2 + v_clr + jaw_gap, pocket_h - 0.15],
        [clamp_half, pocket_h - 0.15],
        [clamp_half, jaw_bot + 1.0],
        [clamp_half - 1.0, jaw_bot],
        [lip_x_at_bot + jaw_gap, jaw_bot],
        [lip_x_at_v + jaw_gap, rail_v_z],
        [rail_max_w/2 + v_clr + jaw_gap, rail_v_z]
    ]);
}

// =====================================================================
//  Korpus
// =====================================================================
module m3_bolt_path() {
    translate([0, bolt_y, m3_z]) rotate([0, 90, 0]) cylinder(d = m3_d, h = 4 * clamp_half, center = true);
}

module body() {
    difference() {
        union() {
            // zacisk
            rotate([90, 0, 0]) translate([0, 0, -clamp_len]) linear_extrude(clamp_len) body_profile();
            // plyta pod urzadzenie (na tylnym koncu zacisku, Y = 0..plate_t)
            plate();
            // wzmocnienia
            gussets();
            // bolec oporowy w rowku szyny (precyzyjnie ustala polozenie wzdluz szyny)
            translate([-7, lug_y - lug_w / 2, -lug_h]) cube([14, lug_w, lug_h + eps]);
        }
        // kieszen na ruchoma szczeke
        translate([pocket_in, -1, -eps]) cube([clamp_half + 1, clamp_len + 2, pocket_h]);
        // kanal na srube M3 w spodzie (sruba wystaje nad rowek szyny)
        m3_bolt_path();
        // gniazdo lba M3 w lewej szczece
        translate([-clamp_half - eps, bolt_y, m3_z]) rotate([0, 90, 0]) cylinder(d = m3_head_d, h = m3_head_dep);
        // otwory M2 w plycie (lby od strony lufy, +Y)
        for (u = hole_u) {
            p = hole_xz(u);
            translate([p[0], -1, p[1]]) rotate([-90, 0, 0]) cylinder(d = m2_clear, h = plate_t + 2);
            translate([p[0], plate_t - m2_head_dep, p[1]]) rotate([-90, 0, 0]) cylinder(d = m2_head_d, h = m2_head_dep + 1);
        }
    }
}

module plate() {
    // plyta = obrys urzadzenia + noga do zacisku
    rotate([90, 0, 0]) translate([0, 0, -plate_t])
    linear_extrude(plate_t) {
        offset(-0.3) dev_outline2d();
        // noga laczaca z zaciskiem (lagodne przejscie)
        hull() {
            translate([offset_x - box_w/2 + 1, dev_z0 + 4]) square([box_w - 2, 1]);
            translate([-clamp_half + 1.2, top_t - 1]) square([2 * clamp_half - 2.4, 1]);
        }
    }
}

module gusset2d(h, l) {
    // trojkat z wkleslym zaokragleniem (lepszy wyglad i mniej naprezen)
    difference() {
        square([l, h]);
        translate([l, h]) scale([l - 1.5, h - 1.5]) circle(r = 1, $fn = 96);
    }
}

module gussets() {
    gh = min(box_h * 0.55, 26);
    // jesli otwory na sruby sa nisko, boczne zebra zaslanialyby lby -> jedno zebro na srodku
    low_holes = min([for (u = hole_u) hole_xz(u)[1]]) < top_t + gh + 4;
    xs = low_holes ? [offset_x]
                   : [for (sx = [-1, 1]) offset_x + sx * (min(box_w, 2 * clamp_half) / 2 - gusset_t / 2 - 2)];
    for (x = xs)
        translate([x - gusset_t / 2, plate_t - eps, top_t - eps])
            rotate([90, 0, 90]) linear_extrude(gusset_t) gusset2d(gh, gusset_len);
}

// =====================================================================
//  Ruchoma szczeka
// =====================================================================
module jaw() {
    difference() {
        rotate([90, 0, 0]) translate([0, 0, -clamp_len]) linear_extrude(clamp_len) jaw_profile();
        m3_bolt_path();
        // gniazdo nakretki M3 (szesciokat) od zewnatrz
        translate([clamp_half - m3_nut_dep + eps, bolt_y, m3_z]) rotate([0, 90, 0]) rotate([0, 0, 30])
            cylinder(d = m3_nut_af / cos(30), h = m3_nut_dep + 1, $fn = 6);
    }
}

// =====================================================================
//  Podglad: szyna i urzadzenie
// =====================================================================
module rail_profile2d() {
    polygon([
        [-rail_top_w/2, 0], [rail_top_w/2, 0],
        [rail_max_w/2, rail_v_z], [rail_top_w/2, 2 * rail_v_z],
        [rail_top_w/2, -9.4], [-rail_top_w/2, -9.4],
        [-rail_top_w/2, 2 * rail_v_z], [-rail_max_w/2, rail_v_z]
    ]);
}

module rail_ghost(len = 70) {
    color("dimgray") difference() {
        translate([0, -15, 0]) rotate([90, 0, 0]) translate([0, 0, -len]) linear_extrude(len) rail_profile2d();
        for (i = [-1 : 5])
            translate([-15, bolt_y + i * slot_pitch - slot_w / 2, -slot_depth]) cube([30, slot_w, 5]);
    }
}

module device_ghost() {
    color("orange", 0.55)
    translate([0, eps, 0]) rotate([90, 0, 0]) linear_extrude(dev_t) dev_outline2d();
}

// =====================================================================
if (part == "assembly") {
    color("SteelBlue") body();
    color("LightSteelBlue") jaw();
    %device_ghost();
    %rail_ghost();
} else if (part == "body") {
    // do druku: strona przylegajaca do Sticka na stole, zacisk do gory, bez podpor
    rotate([90, 0, 0]) body();
} else if (part == "jaw") {
    rotate([90, 0, 0]) translate([-rail_max_w / 2, 0, 0]) jaw();
} else if (part == "print") {
    rotate([90, 0, 0]) body();
    translate([max(box_w, 2 * clamp_half) / 2 + 8, 0, 0]) rotate([90, 0, 0]) translate([-rail_max_w / 2, 0, 0]) jaw();
}

// =====================================================================
//  Uchwyt Picatinny (MIL-STD-1913) dla M5Stack StickS3 (K150) - montaz BOCZNY
//  Anti-cant + timer.
//  v2: urzadzenie obok szyny (domyslnie z lewej), na ramieniu, ekran do strzelca
//
//  Urzadzenie przykrecane od tylu 2 srubami M2 do otworow w obudowie.
//  Boki, przod i USB-C wolne (KEY1, KEY2, zasilanie, ladowanie).
//  Zacisk: stala szczeka (od strony ramienia) + ruchoma szczeka sciagana
//  sruba M3 przez rowek szyny; obok bolec 5 mm w sasiednim rowku.
//
//  Uklad: szyna wzdluz Y (+Y = w strone lufy), X = w prawo, Z = w gore,
//  gora szyny Z=0, os szyny X=0.
//
//  part = "assembly" (podglad), "body", "jaw", "print" (obie czesci do druku)
// =====================================================================

part = "assembly";              // [assembly, body, jaw, print]

// --- Urzadzenie ------------------------------------------------------
side        = "left";           // [left, right]  strona karabinka (patrzac od strzelca)
orientation = "usb_down";       // [usb_down, usb_up, landscape_left, landscape_right]
//   usb_down = pionowo, USB-C na dole - wolne, bo Stick wisi obok szyny ("Ekran 0")
//   usb_up   = pionowo, USB-C na gorze ("Ekran 180")
dev_w   = 24.0;                 // szerokosc StickS3
dev_h   = 48.0;                 // dlugosc StickS3
dev_t   = 15.0;                 // grubosc (tylko podglad)
dev_r   = 3.0;                  // promien naroznikow
// otwory montazowe z tylu (od konca z USB-C), wg modelu M5 (K150 StickS3.stl)
hole_v  = 8.5;                  // odleglosc od konca z USB-C
hole_u  = [3.0, 21.0];          // odleglosc od lewej krawedzi (rozstaw 18 mm)

gap_x     = 8.0;                // odstep krawedzi Sticka od zacisku (miejsce na komore zamka)
dev_zc    = 4.0;                // wysokosc srodka Sticka wzgledem gornej powierzchni szyny
arm_len   = 8.0;                // dlugosc ramienia wzdluz szyny

// --- Luneta (tylko podglad / sprawdzenie odstepow) --------------------
show_scope    = true;
scope_tube_d  = 30;             // tubus 30 mm (lub 34)
scope_axis_h  = 30;             // wysokosc osi lunety nad szyna (pierscienie)
scope_eye_d   = 44;             // okular
scope_obj_d   = 56;             // obiektyw
ring_y        = [-35, 45];      // pierscienie (przod/tyl zacisku)

// --- Plyta i sruby M2 -------------------------------------------------
plate_t     = 4.0;              // grubosc plyty
plate_grow  = 1.2;              // plyta wieksza od Sticka (ramka; grubsza scianka przy lbach M2)
plate_chamf = 0.8;              // faza krawedzi od strony lufy
m2_clear    = 2.4;              // otwor przelotowy M2
m2_head_d   = 4.0;              // gniazdo lba (DIN 912 M2: leb 3.8 mm)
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
jaw_bot     = -5.3;             // dol szczek (powyzej szyjki szyny na -5.54)
pocket_h    = 2.0;              // kieszen na ruchoma szczeke (w korpusie)
pocket_in   = 9.5;              // jak daleko do srodka moze wejsc szczeka
jaw_gap     = 0.6;              // poczatkowy luz szczeki w kieszeni

m3_d        = 3.4;              // otwor M3
m3_z        = -slot_depth + 1.5 + 0.15;        // sruba M3 lezy w rowku szyny (nad jego dnem)
m3_head_d   = 5.8;  m3_head_dep = 3.5;         // leb M3 (DIN 912: 5.5 mm)
m3_nut_af   = 5.6;  m3_nut_dep  = 3.5;         // nakretka M3 (5.5 mm)
bolt_y      = clamp_len - 5.5;                 // sruba M3 w jednym rowku...
lug_y       = bolt_y - slot_pitch;             // ...a bolec oporowy w sasiednim
lug_w       = 5.0;  lug_h = 2.5;               // bolec 5 mm (rowek 5.23 mm)

$fn = 48;
eps = 0.01;

// =====================================================================
//  Geometria urzadzenia (w plaszczyznie plyty: X w bok, Z w gore)
//  Liczone dla montazu z LEWEJ; prawa strona = lustro calosci.
// =====================================================================
landscape = (orientation == "landscape_left" || orientation == "landscape_right");
box_w  = landscape ? dev_h : dev_w;
box_h  = landscape ? dev_w : dev_h;
dev_cx = -(clamp_half + gap_x + box_w / 2);   // srodek Sticka
dev_z0 = dev_zc - box_h / 2;                  // dolna krawedz Sticka
dev_right = dev_cx + box_w / 2;               // krawedz Sticka od strony szyny

function hole_xz(u) =
    orientation == "usb_up"          ? [dev_cx + u - dev_w/2,      dev_z0 + dev_h - hole_v] :
    orientation == "usb_down"        ? [dev_cx + dev_w/2 - u,      dev_z0 + hole_v] :
    orientation == "landscape_left"  ? [dev_cx - dev_h/2 + hole_v, dev_z0 + u] :
                                       [dev_cx + dev_h/2 - hole_v, dev_z0 + dev_w - u];

module rounded_rect(w, h, r) { offset(r) offset(-r) square([w, h]); }

// obrys Sticka; shrink < 0 = powiekszony
module dev_outline2d(shrink = 0) {
    translate([dev_cx - box_w/2 + shrink, dev_z0 + shrink])
        rounded_rect(box_w - 2*shrink, box_h - 2*shrink, max(dev_r - shrink, 0.5));
}

// =====================================================================
//  Profil zacisku (XZ), wyciagany wzdluz Y
// =====================================================================
lip_x_at_v   = rail_max_w/2 + clr * sqrt(2);
lip_x_at_bot = lip_x_at_v + (jaw_bot - rail_v_z);

module fixed_jaw_profile() {   // lewa szczeka (czesc korpusu, od strony ramienia)
    mirror([1, 0]) polygon([
        [rail_max_w/2 + v_clr, 0], [clamp_half, 0], [clamp_half, jaw_bot],
        [lip_x_at_bot, jaw_bot], [lip_x_at_v, rail_v_z], [rail_max_w/2 + v_clr, rail_v_z]
    ]);
}

module body_profile() {
    union() {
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
        [rail_max_w/2 + v_clr + jaw_gap, pocket_h - 0.15], [clamp_half, pocket_h - 0.15],
        [clamp_half, jaw_bot + 1.0], [clamp_half - 1.0, jaw_bot],
        [lip_x_at_bot + jaw_gap, jaw_bot], [lip_x_at_v + jaw_gap, rail_v_z],
        [rail_max_w/2 + v_clr + jaw_gap, rail_v_z]
    ]);
}

// bryla wzdluz Y (y0..y1) z profilu 2D w XZ
module extrude_y(y0, y1) { translate([0, y1, 0]) rotate([90, 0, 0]) linear_extrude(y1 - y0) children(); }

// =====================================================================
//  Korpus
// =====================================================================
module m3_bolt_path() {
    translate([0, bolt_y, m3_z]) rotate([0, 90, 0]) cylinder(d = m3_d, h = 4 * clamp_half, center = true);
}

module plate() {
    // plyta pod Sticka (ramka plate_grow) z faza od strony lufy
    hull() {
        extrude_y(0, plate_t - plate_chamf) dev_outline2d(-plate_grow);
        extrude_y(0, plate_t)               dev_outline2d(-plate_grow + plate_chamf);
    }
}

module arm() {
    // ramie: od stalej szczeki do plyty, nizsze przy zacisku, wyzsze przy plycie
    arm_z0 = max(dev_z0 + 4, -7);
    arm_z1 = min(dev_z0 + box_h - 4, 9);
    hull() {
        translate([-clamp_half - eps, 0, jaw_bot + 0.6]) cube([2.5, arm_len, top_t - jaw_bot - 1.4]);
        translate([dev_right - 2.5, 0, arm_z0])         cube([3.5, arm_len - 2, arm_z1 - arm_z0]);
    }
}

module body() {
    difference() {
        union() {
            extrude_y(0, clamp_len) body_profile();
            plate();
            arm();
            // bolec oporowy w rowku szyny
            translate([-7, lug_y - lug_w / 2, -lug_h]) cube([14, lug_w, lug_h + eps]);
        }
        // kieszen na ruchoma szczeke
        translate([pocket_in, -1, -eps]) cube([clamp_half + 1, clamp_len + 2, pocket_h]);
        // sruba M3 + gniazdo lba w lewej szczece
        m3_bolt_path();
        translate([-clamp_half - eps, bolt_y, m3_z]) rotate([0, 90, 0]) cylinder(d = m3_head_d, h = m3_head_dep);
        // otwory M2 (lby od strony lufy, +Y)
        for (u = hole_u) {
            p = hole_xz(u);
            translate([p[0], -1, p[1]]) rotate([-90, 0, 0]) cylinder(d = m2_clear, h = plate_t + 2);
            translate([p[0], plate_t - m2_head_dep, p[1]]) rotate([-90, 0, 0]) cylinder(d = m2_head_d, h = m2_head_dep + 1);
        }
    }
}

// =====================================================================
//  Ruchoma szczeka
// =====================================================================
module jaw() {
    difference() {
        extrude_y(0, clamp_len) jaw_profile();
        m3_bolt_path();
        // gniazdo nakretki M3 od zewnatrz
        translate([clamp_half - m3_nut_dep + eps, bolt_y, m3_z]) rotate([0, 90, 0]) rotate([0, 0, 30])
            cylinder(d = m3_nut_af / cos(30), h = m3_nut_dep + 1, $fn = 6);
    }
}

// =====================================================================
//  Podglad: szyna, urzadzenie, luneta
// =====================================================================
module rail_profile2d() {
    polygon([
        [-rail_top_w/2, 0], [rail_top_w/2, 0],
        [rail_max_w/2, rail_v_z], [rail_top_w/2, 2 * rail_v_z],
        [rail_top_w/2, -9.4], [-rail_top_w/2, -9.4],
        [-rail_top_w/2, 2 * rail_v_z], [-rail_max_w/2, rail_v_z]
    ]);
}

module rail_ghost(len = 70, start = -15) {
    difference() {
        extrude_y(start, start + len) rail_profile2d();
        for (i = [floor((start - bolt_y) / slot_pitch) : ceil((start + len - bolt_y) / slot_pitch)])
            translate([-15, bolt_y + i * slot_pitch - slot_w / 2, -slot_depth]) cube([30, slot_w, 5]);
    }
}

module long_rail_ghost() { rail_ghost(260, -110); }

module device_ghost() { extrude_y(-dev_t, 0) dev_outline2d(); }

// luneta: okular od strony strzelca (-Y), obiektyw w strone lufy (+Y)
module scope_ghost() {
    translate([0, 0, scope_axis_h]) rotate([-90, 0, 0]) {
        translate([0, 0, -70])  cylinder(d = scope_tube_d, h = 170, $fn = 64);
        translate([0, 0, -125]) cylinder(d = scope_eye_d, h = 55, $fn = 64);
        translate([0, 0, 100])  cylinder(d1 = scope_tube_d, d2 = scope_obj_d, h = 25, $fn = 64);
        translate([0, 0, 125])  cylinder(d = scope_obj_d, h = 35, $fn = 64);
    }
}

module rings_ghost() {
    for (y = ring_y) translate([0, y, 0]) difference() {
        union() {
            translate([0, 0, scope_axis_h]) rotate([-90, 0, 0]) cylinder(d = scope_tube_d + 8, h = 14, center = true, $fn = 64);
            translate([-(scope_tube_d + 8) / 2 + 3, -7, 0]) cube([scope_tube_d + 2, 14, scope_axis_h]);
        }
        translate([0, 0, scope_axis_h]) rotate([-90, 0, 0]) cylinder(d = scope_tube_d + 0.2, h = 20, center = true, $fn = 64);
    }
}

// =====================================================================
module sided() { if (side == "right") mirror([1, 0, 0]) children(); else children(); }

if (part == "assembly") {
    sided() {
        color("SteelBlue") body();
        color("LightSteelBlue") jaw();
        %color("orange", 0.5) device_ghost();
    }
    %color("dimgray") long_rail_ghost();
    if (show_scope) { %color("DarkSlateGray") scope_ghost(); %color("Black") rings_ghost(); }
} else if (part == "body") {
    // do druku: strona przylegajaca do Sticka na stole, zacisk do gory, bez podpor
    sided() rotate([90, 0, 0]) body();
} else if (part == "jaw") {
    sided() rotate([90, 0, 0]) translate([-rail_max_w / 2, 0, 0]) jaw();
} else if (part == "print") {
    sided() {
        rotate([90, 0, 0]) body();
        translate([clamp_half + 8, 0, 0]) rotate([90, 0, 0]) translate([-rail_max_w / 2, 0, 0]) jaw();
    }
}

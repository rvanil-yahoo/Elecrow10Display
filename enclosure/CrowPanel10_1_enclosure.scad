/*
 * Printable enclosure for the Elecrow CrowPanel Advanced 10.1" ESP32-P4.
 *
 * Mechanical source:
 * - Panel/PCB envelope: 248 x 147 mm
 * - Four mounting holes: 3.2 mm diameter at +/-120.5 x +/-70.5 mm
 * - Export one part at a time with the "part" variable.
 * - The stand uses four M4 fasteners through the rear shell's 75 x 75 VESA pattern.
 * - A long M4 hinge bolt clamps the tilt plate; use a nyloc nut and washer.
 * - Tape 19 x 17 x 3 mm weights to the removable plate and screw it to the stand.
 */

$fn = 64;

part = "front"; // "front", "rear", "stand", "weight_plate", "tilt_plate", or "preview"
viewing_tilt = 12; // Degrees; preview both the hinge plate and enclosure together.

panel_w = 248;
panel_h = 147;
panel_thickness = 2.4;

outer_w = 260;
outer_h = 159;
corner_radius = 8;
front_thickness = 4.2;
panel_recess = 2.6;

window_w = 236;
window_h = 146;
window_radius = 2.5;

shell_depth = 13;
wall = 3;
floor = 2.8;

mount_x = 120.5;
mount_y = 70.5;
panel_hole_d = 3.4;
boss_od = 10;
insert_pilot_d = 4.2;
insert_depth = 7;

usb_c_w = 14;
usb_c_h = 8;
usb_c_y = [-18.47, 2.47];
service_w = 92;
service_h = 20;
service_y = -57;

module rounded_prism(w, h, d, r) {
    hull() {
        for (x = [-w/2 + r, w/2 - r])
            for (y = [-h/2 + r, h/2 - r])
                translate([x, y, 0])
                    cylinder(h = d, r = r);
    }
}

module weight_plate() {
    plate_w = 190;
    plate_d = 120;
    plate_t = 4;
    side_h = 15;
    side_wall = 4;
    pocket_w = 19.4;
    pocket_d = 17.4;
    pocket_depth = 0.8;

    difference() {
        union() {
            rounded_prism(plate_w, plate_d, plate_t, 7);

            // Four sides hide and retain the adhesive weights inside the box.
            difference() {
                rounded_prism(plate_w, plate_d, plate_t + side_h, 7);
                translate([0, 0, plate_t])
                    rounded_prism(plate_w - 2*side_wall, plate_d - 2*side_wall,
                                  side_h + 0.2, 3);
            }
        }

        for (x = [-78, -39, 39, 78])
            for (y = [-44, 44]) {
                translate([x, y, -0.2])
                    cylinder(h = plate_t + 0.4, d = 3.4);
                translate([x, y, -0.2])
                    cylinder(h = 1.7, d = 6.4);
            }

        // Shallow locator wells do not trap support material and fit 19 x 17 mm
        // wheel weights with 0.2 mm clearance on each side.
        for (x = [-66 : 22 : 66])
            for (y = [-27 : 18 : 27])
                translate([x - pocket_w/2, y - pocket_d/2, plate_t - pocket_depth])
                    rounded_box(pocket_w, pocket_d, pocket_depth + 0.2, 1.5);
    }
}

module rounded_box(w, d, h, r) {
    translate([w/2, d/2, 0])
        rounded_prism(w, d, h, r);
}

module tilt_plate() {
    plate_y = 39;
    plate_z = 124;
    plate_w = 92;
    plate_h = 92;
    plate_t = 6;
    hinge_y = 48;
    hinge_z = 124;

    difference() {
        union() {
            // The VESA face bolts directly to the enclosure rear shell.
            translate([0, plate_y, plate_z])
                rotate([90, 0, 0])
                    translate([0, 0, -plate_t/2])
                        rounded_prism(plate_w, plate_h, plate_t, 5);

            // The center knuckle fits between the stand's fixed hinge ears.
            translate([-18.5, hinge_y, hinge_z])
                rotate([0, 90, 0])
                    cylinder(h = 37, d = 14);
            translate([-18.5, plate_y - 2, hinge_z - 7])
                cube([37, 13, 14]);
        }

        for (x = [-37.5, 37.5])
            for (z = [-37.5, 37.5])
                translate([x, plate_y + 8, plate_z + z])
                    rotate([90, 0, 0])
                        cylinder(h = 16, d = 4.6);

        translate([-20.5, hinge_y, hinge_z])
            rotate([0, 90, 0])
                cylinder(h = 41, d = 4.4);
    }
}

module rounded_slot(w, h, d, r) {
    hull() {
        for (x = [-w/2 + r, w/2 - r])
            translate([x, 0, 0])
                cylinder(h = d, r = r);
    }
    // h is retained for explicit slot-height readability.
    if (h < 2*r)
        assert(false, "rounded_slot height must be at least twice its radius");
}

module four_mounts() {
    for (x = [-mount_x, mount_x])
        for (y = [-mount_y, mount_y])
            translate([x, y, 0])
                children();
}

module front_bezel() {
    difference() {
        rounded_prism(outer_w, outer_h, front_thickness + panel_recess, corner_radius);

        translate([0, 0, -0.2])
            rounded_prism(window_w, window_h, front_thickness + panel_recess + 0.4,
                           window_radius);

        translate([0, 0, front_thickness])
            rounded_prism(panel_w + 0.8, panel_h + 0.8, panel_recess + 0.2, 2);

        four_mounts() {
            translate([0, 0, -0.2])
                cylinder(h = front_thickness + panel_recess + 0.4, d = panel_hole_d);
            translate([0, 0, -0.2])
                cylinder(h = 1.6, d = 6.4);
        }
    }
}

module rear_shell() {
    difference() {
        rounded_prism(outer_w, outer_h, shell_depth, corner_radius);

        translate([0, 0, floor])
            rounded_prism(outer_w - 2*wall, outer_h - 2*wall,
                           shell_depth - floor + 0.2, corner_radius - wall);

        // General service opening for UART, headers, SD, and speaker wiring.
        translate([0, service_y, -0.2])
            rounded_prism(service_w, service_h, floor + 0.4, 4);

        // Two USB-C openings sit on the left edge, shifted 8 mm toward the bottom.
        for (connector_y = usb_c_y)
            translate([-outer_w/2 - 0.2, connector_y, shell_depth - usb_c_h - 2])
                cube([wall + 0.4, usb_c_w, usb_c_h]);

        // Rear ventilation rows, kept away from board-mounting bosses.
        for (x = [-92 : 23 : 92])
            for (y = [-35 : 17 : 35])
                translate([x, y, -0.2])
                    rounded_prism(12, 4, floor + 0.4, 2);

        // VESA-style 75 x 75 pattern for a wall/arm adapter.
        for (x = [-37.5, 37.5])
            for (y = [-37.5, 37.5])
                translate([x, y, -0.2])
                    cylinder(h = floor + 0.4, d = 4.4);
    }

    four_mounts()
        difference() {
            cylinder(h = shell_depth - panel_thickness, d = boss_od);
            translate([0, 0, shell_depth - panel_thickness - insert_depth - 0.2])
                cylinder(h = insert_depth + 0.4, d = insert_pilot_d);
        }

    // Inward gussets and rectangular wall ties prevent boss twist without
    // extending beyond the enclosure at the four corner mounts.
    for (x = [-mount_x, mount_x])
        for (y = [-mount_y, mount_y]) {
            translate([x, y, 0]) {
                rotate([0, 0, x > 0 ? 180 : 0])
                    hull() {
                        translate([boss_od/2 - 1, -wall/2, floor - 0.2])
                            cube([10, wall, 0.8]);
                        translate([boss_od/2 - 1, -wall/2, floor - 0.2])
                            cube([0.8, wall, 8]);
                    }
                rotate([0, 0, y > 0 ? 270 : 90])
                    hull() {
                        translate([boss_od/2 - 1, -wall/2, floor - 0.2])
                            cube([10, wall, 0.8]);
                        translate([boss_od/2 - 1, -wall/2, floor - 0.2])
                            cube([0.8, wall, 8]);
                    }
            }

            // Straight rectangular ties merge the boss into the nearest walls.
            translate([x, y, floor - 0.2])
                translate([x > 0 ? 0 : -8, -wall/2, 0])
                    cube([8, wall, 8]);
            translate([x, y, floor - 0.2])
                translate([-wall/2, y > 0 ? 0 : -8, 0])
                    cube([wall, 8, 8]);
        }

    // Stiffening ribs between the rear floor and board.
    for (x = [-86, 86])
        translate([x - 1.6, -(outer_h - 16)/2, floor])
            cube([3.2, outer_h - 16, 8]);
}

module desktop_stand() {
    base_w = 190;
    base_d = 120;
    base_t = 20;
    cavity_ceiling = base_t - 5;
    label_text = "FAMILY";
    label_size = 15;
    label_depth = 2;
    arm_y = 39;
    arm_w = 42;
    arm_z = 110;
    hinge_y = 48;
    hinge_z = 124;

    difference() {
        union() {
            // Open-bottom base: a 5 mm roof on support columns makes trapped
            // support material inaccessible and leaves weights easy to glue in.
            translate([0, 0, cavity_ceiling])
                rounded_prism(base_w, base_d, base_t - cavity_ceiling, 7);

            for (x = [-78, -39, 39, 78])
                for (y = [-44, 44])
                    difference() {
                        translate([x, y, 0])
                            cylinder(h = cavity_ceiling, d = 10);
                        translate([x, y, -0.2])
                            cylinder(h = cavity_ceiling + 0.4, d = 2.7);
                    }

            // The arm leans back and is tied into the base by a broad gusset.
            hull() {
                translate([-arm_w/2, arm_y - 21, cavity_ceiling - 0.2])
                    cube([arm_w, 48, base_t - cavity_ceiling + 0.2]);
                translate([-arm_w/2, arm_y - 5, arm_z - 8])
                    cube([arm_w, 18, 8]);
            }

            translate([0, -48, base_t - 0.1])
                linear_extrude(height = label_depth + 0.1)
                    text(label_text, size = label_size, halign = "center",
                         valign = "center", font = "Lucida Calligraphy:style=Regular");

            // Two fixed knuckles form the outer halves of the tilting hinge.
            for (x = [-36, 19]) {
                translate([x, hinge_y, hinge_z])
                        rotate([0, 90, 0])
                            cylinder(h = 17, d = 14);

                hull() {
                        translate([x, arm_y - 7, arm_z - 10])
                            cube([17, 18, 10]);
                        translate([x, hinge_y, hinge_z])
                            rotate([0, 90, 0])
                                cylinder(h = 17, d = 14);
                }
            }
        }

        // Clearance hole for an M4 hinge bolt and shallow washer seats.
        translate([-38, hinge_y, hinge_z])
            rotate([0, 90, 0])
                cylinder(h = 76, d = 4.4);
        for (x = [-36.1, 33.1])
            translate([x, hinge_y, hinge_z])
                rotate([0, 90, 0])
                    cylinder(h = 3, d = 9);

        // Cable pass-through beside the support arm so it does not weaken the root.
        translate([65, base_d/2 - 18, base_t - 2])
            rounded_prism(36, 12, 4, 4);
    }
}

module preview_assembly() {
    color([0.22, 0.12, 0.38])
        translate([0, -124, 3]) {
            rotate([-90, 0, 0])
                desktop_stand();

            color([0.35, 0.28, 0.12])
                rotate([-90, 0, 0])
                    translate([0, 0, -4])
                        weight_plate();

            color([0.10, 0.55, 0.62])
                rotate([-90, 0, 0])
                    translate([0, 48, 124])
                        rotate([viewing_tilt, 0, 0])
                            translate([0, -48, -124])
                                tilt_plate();
        }

    // Rotate the complete enclosure around the same hinge axis as the plate.
    translate([0, 0, -45])
        rotate([viewing_tilt, 0, 0])
            translate([0, 0, 45]) {
                color([0.10, 0.10, 0.11])
                    front_bezel();

                color([0.18, 0.18, 0.20])
                    translate([0, 0, -shell_depth - 8])
                        rear_shell();
            }
}

if (part == "front")
    front_bezel();
else if (part == "rear")
    rear_shell();
else if (part == "stand")
    desktop_stand();
else if (part == "weight_plate")
    weight_plate();
else if (part == "tilt_plate")
    tilt_plate();
else
    preview_assembly();

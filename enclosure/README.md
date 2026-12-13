# CrowPanel 10.1-inch Enclosure

Printable enclosure for the Elecrow CrowPanel Advanced 10.1-inch ESP32-P4
panel.

The mechanical fit is based on the vendor STEP model:

- Panel/PCB envelope: 248 x 147 mm
- Mount pattern: +/-120.5 x +/-70.5 mm
- Mount holes: 3.2 mm
- Front viewing window: 236 x 146 mm

## Parts

- `front`: removable front bezel and display retaining frame
- `rear`: vented rear shell, M3 panel bosses, 75 x 75 wall/arm holes, and two
  dedicated left-edge USB-C openings
- `stand`: compact 190 x 120 x 20 mm weighted monitor-arm base with a
  clamping hinge
- `weight_plate`: removable 190 x 120 x 19 mm open-top weight box with 28
  recessed locators for 19 x 17 x 3 mm adhesive weights
- `tilt_plate`: hinged 75 x 75 mm VESA plate for the rear shell
- `preview`: assembled 12-degree-tilt view

Select a part by editing `part` at the top of
`CrowPanel10_1_enclosure.scad`. STL exports are also included in `stl/`.

## Assembly

1. Insert M3 heat-set inserts into the four rear-shell bosses. If using
   self-tapping screws, drill the 4.2 mm pilots to the appropriate size first.
2. Place the panel in the rear shell with the screen facing the open side.
3. Fit the front bezel over the panel.
4. Secure through the bezel, panel, and into the rear bosses with four M3
   x 16 mm screws.
5. Route the two USB-C cables through the dedicated left-edge openings. UART,
   SD, and accessory wiring can use the rear service opening.
6. Bolt the `tilt_plate` to the rear shell's 75 x 75 mm pattern with four M4
   screws.
7. Fit the plate's center hinge knuckle between the stand's two outer knuckles.
   Pass an M4 bolt through the complete hinge and tighten a nyloc nut and washer
   until the display holds the desired angle.
8. Apply the 19 x 17 x 3 mm weights with their double-sided tape into the
   locator pockets on `weight_plate`.
9. Secure the weight box under the stand through its eight countersunk holes
   with M3 x 16 mm self-tapping screws into the matching 2.7 mm column pilots.
   Its four 15 mm walls close the side gaps and retain the weights. Place more weight
   toward the rear for the best tip resistance.

The front and rear are designed for the panel to be clamped as a single
sandwich, avoiding fragile plastic-only snap features.

## Recommended printing

- Material: PETG for a warm/continuously powered enclosure
- Layer height: 0.24 mm
- Walls: 4 perimeters
- Top/bottom: 5 layers
- Infill: 20-30% gyroid
- Supports: print the rear shell flat on its rear surface and the stand upright
  with its eight columns on the bed. The stand underside remains open, so any
  generated support can be removed without reaching into an enclosed cavity.
  Print the tilt plate on its VESA face; enable supports only where the slicer
  identifies the I/O opening
- Brim: 5-8 mm for the rear shell because of its 260 mm footprint
- Horizontal expansion: start at 0.0 mm, then adjust the header `0.4-0.8 mm`
  fit dimensions if needed

## Fit check before the full print

Print a paper or cardboard 248 x 147 mm rectangle and confirm the four
3.2 mm hole coordinates. Connector placement and speaker/battery accessories
vary by hardware revision. The rear service opening is intentionally generous;
use the `service_w`, `service_h`, and `service_y` parameters for a tighter fit.

The rear shell is 13 mm deep. The 14 mm-wide by 8 mm-high USB-C openings cut
through the left wall, shifted 8 mm toward the display's lower edge
(`y = -18.47 mm` and `y = 2.47 mm`). They begin 2 mm below the rear shell's
top edge. Increase `usb_c_w` or `usb_c_h` if your cable plug needs more
clearance.

The enclosure exposes the rear of the PCB for cooling. Do not cover the SD
slot, C6 antenna, or ventilation slots with metal.

The display tilt is clamped by the M4 hinge bolt, not by a plastic snap. Start
with the included `viewing_tilt = 12` preview and adjust that value only to
visualize another assembled angle.

The compact stand has an open underside, so no enclosed ballast or removable
tray is present. The separate weight box has four 15 mm walls and 28 shallow, 19.4 x 17.4 mm
locator pockets for 19 x 17 mm adhesive wheel weights plus eight countersunk
M3 mounting holes. Fill as many locators as needed for stability, keeping the
heavier ballast toward the rear of the base. The box prints open-side-up
without trapped supports and can be removed to change the ballast later.

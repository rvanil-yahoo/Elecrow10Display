# Elecrow 10.1-inch Offline Photo Frame

Offline digital photo frame for the Elecrow CrowPanel Advanced 10.1-inch
ESP32-P4. The firmware displays JPEG photos from an SD card on the 1024 x 600
MIPI-DSI panel with no cloud service or network connection required.

The repository also includes a printable enclosure, tilting monitor-style stand,
and removable weighted base.

## Hardware

- Elecrow CrowPanel Advanced 10.1-inch ESP32-P4
- 1024 x 600 MIPI-DSI display using the EK79007 controller
- GT911 capacitive touch controller
- SD card connected through the board's one-bit SDMMC bus
- 16 MB flash and PSRAM

## Firmware features

- Fully offline slideshow
- JPEG photos with `.jpg` or `.jpeg` extensions
- Random photo selection without immediately repeating the current photo
- Aspect-ratio-preserving fit and bilinear down/up-scaling to the 1024 x 600 panel
- Photos centered on a black background
- 10-second slideshow interval by default
- Double-tap the touchscreen to advance to another photo
- Backlight startup brightness set to 50%
- Automatic retry while an SD card is unavailable
- Missing/unsupported JPEG files are skipped and remain on the card
- JPEG decode work uses PSRAM-backed RGB565 buffers
- Serial diagnostics at 115200 baud

The firmware has no Wi-Fi, OneDrive, Graph, OAuth, cloud, or C6 dependency.

## SD card layout

Use a FAT32 SD card and create a top-level `photos` directory:

```text
/photos/
    image01.jpg
    image02.jpeg
```

The directory is created automatically when a writable SD card is mounted, but
an absent `/photos` directory is best created before inserting the card.

## Configuration

Main runtime values are in
[`src/FrameConfig.h`](src/FrameConfig.h):

- Photo directory: `/photos`
- Slide duration: 10 seconds
- Backlight brightness: 50%
- SDMMC clock, command, and data pins
- SDMMC clock frequency
- Double-tap timing and distance limits
- Display output enable/disable

## Build and upload

The project uses PlatformIO and defaults to the `BOARD_CUSTOM` environment.

```powershell
$env:PLATFORMIO_CORE_DIR = "$PWD\.pio-core"
.pio-core\penv\Scripts\platformio.exe run -e BOARD_CUSTOM
.pio-core\penv\Scripts\platformio.exe run -e BOARD_CUSTOM --target upload --upload-port COM17
```

Replace `COM17` with the detected USB serial or JTAG port. USB-C cables must
support data, not power only.

## Printable enclosure

Mechanical files are under [`enclosure/`](enclosure/), with generated STL
files in [`enclosure/stl/`](enclosure/stl/).

The enclosure includes:

- Front retaining bezel
- Compact 13 mm-deep ventilated rear shell
- Reinforced M3 heat-set insert bosses
- 75 x 75 mm VESA mounting pattern
- Offset USB-C openings
- Reinforced tilting VESA plate with M4 clamp hinge
- Compact monitor-style stand
- Raised 15 mm Lucida Calligraphy `FAMILY` script, 2 mm deep
- Open underside for accessible support removal
- Screw-on enclosed weight box with 28 locations for 19 x 17 x 3 mm adhesive
  wheel weights



See [`enclosure/README.md`](enclosure/README.md) for dimensions, assembly,
printing guidance, and weight-box instructions. OpenSCAD previews are included
for the front, rear, stand, tilt plate, weight box, and assembled frame.

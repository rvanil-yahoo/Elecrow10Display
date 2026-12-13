# Offline SD Photo Frame for Elecrow ESP32-P4

Firmware for the Elecrow CrowPanel Advanced 10.1-inch ESP32-P4 panel. It
mounts the SD card, reads JPEG photos from `/photos`, and runs an
aspect-ratio-preserving slideshow.

## Hardware

- 1024 x 600 MIPI-DSI panel using EK79007
- GT911 capacitive touch controller
- SD card on the board's one-bit SDMMC bus
- 16 MB flash and 32 MB PSRAM

## Features

- Fully offline operation
- JPEG slideshow from `/photos`
- Automatic cycling in SD directory order
- Images fitted and centered on a black background
- Missing SD card and empty-folder messages on screen
- No Wi-Fi, OneDrive, Graph, OAuth, SQLite, or C6 firmware dependency

## SD card layout

Use a FAT32 SD card and create:

```text
/photos/
    image01.jpg
    image02.jpeg
```

Unreadable or unsupported JPEG files are skipped without being deleted.

## Build and upload

```powershell
$env:PLATFORMIO_CORE_DIR = "$PWD\.pio-core"
python -m platformio run
python -m platformio run --target upload --upload-port COM17
```

## Configuration

Review [FrameConfig.h](src/FrameConfig.h):

- `kPhotoDirectory`
- SDMMC pins and clock
- `kSlideDurationMs`

The normal serial monitor speed is 115200 baud.

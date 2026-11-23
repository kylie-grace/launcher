# Freenove FNK0104S — experimental

This profile targets the **4-inch** board, not the FNK0104B 2.8-inch or
FNK0104N 3.5-inch models. Read-only USB inspection confirmed an ESP32-S3 rev0.2,
16 MB flash and 8 MB embedded PSRAM on the owner's board. PCB revision and all
display/touch/SD functions still require physical validation. Pin values below
come from source and official hardware documents, not electrical measurements.

The pinout matches Launcher's ES3C40P. Reuse `boards/ES3C28P/interface.cpp`,
the FT6X36 shared HAL (SensorLib), Arduino_GFX ST7796 through DisplayDrivers,
the backlight HAL, and existing 4-bit SD_MMC support. No new driver or bootloader.

| Function | GPIO / configuration |
| --- | --- |
| MCU / memory | ESP32-S3, detected 16 MB flash, 8 MB embedded PSRAM; qio_opi |
| Display | ST7796-family, portrait 320 x 480; rotation 1 gives 480 x 320 |
| SPI MOSI / MISO / SCK / CS / DC | 11 / 13 / 12 / 10 / 46 |
| Display reset / backlight | no GPIO reset (-1) / 45, active high |
| Touch | FT6336-family, I2C 0x38 |
| SDA / SCL / reset / interrupt | 16 / 15 / 18 / 17 |
| SD_MMC CLK / CMD / D0 / D1 / D2 / D3 | 38 / 40 / 39 / 41 / 48 / 47 |
| BOOT / RGB LED / battery divider ADC | 0 active low / WS2812 42 / 9 |
| Audio enable | 1, held high by shared interface (audio disabled) |
| Native USB | ESP32-S3 D- 19 / D+ 20; verify actual unit and cable |

Display SPI and SD_MMC are separate buses. The shared interface keeps TFT CS
high during initial setup, disables audio, extinguishes the RGB LED, sets BOOT
as input pull-up, then initializes touch and backlight after display startup.
The existing touch transforms match FM1 Buddy's rotation-1 swap-X/Y and mirror-Y
orientation. The FT6X36 mirror now uses dimension minus one minus coordinate for
its zero-based pixels; corner/edge coordinates still require physical validation.
The shared interface raises touch threshold to 40.
The interface explicitly releases retained backlight/touch-reset GPIO holds
before initialization. FM1 Buddy holds those pads across deep sleep; a wake into
Launcher must reclaim them. This handoff remains untested on physical hardware.

The Freenove README labels FNK0104S as ST7789; FM1 Buddy's dedicated `cyd-s3-4`
configuration and official FNK0104S setup archive both select ST7796. The official
four-inch schematic agrees with the pin mapping above. Do not pick an ST7789
driver from the README label alone. Owner box confirms FNK0104S; board photos
show no revision identifier (record unknown/no visible marking). Basic physical
display operation passed; controller silicon ID was not independently read.

## Sources inspected on 2026-11-22

- [FM1 Buddy platformio.ini](https://github.com/konsumer/fm1buddy/blob/5077872f0e6a5ffbc1bfa087a69e84f4ec717ef8/platformio.ini)
  and `src/s3/display.cpp`, `src/s3/touch.cpp`: working upstream implementation.
  GPL-3.0-only; no driver source copied into this MIT repository.
- [Freenove official hardware](https://github.com/Freenove/Freenove_ESP32_S3_Display/tree/90004f874ed567b3c09d534d021172cb716e61a1):
  README, datasheets, FNK0104S library/setup archive and 4-inch schematic.
  Vendor repository declares CC BY-NC-SA 3.0; reference originals are kept outside
  this repository. No schematic, branding or vendor driver is redistributed here.
- Launcher `boards/ES3C28P/ES3C40P.ini`, `boards/ES3C28P/interface.cpp` and
  `src/hal/README.md` at upstream `6b432e4e185ceaebad14fb902d750d699b380bbd`.

## Bring-up and recovery gates

Build with `pio run -e freenove-fnk0104s`. Env remains commented in default builds
and CI until qualified. This build uses Launcher's existing 16 MB table: NVS at
0x9000 (0x5000), OTA metadata at 0xE000, Launcher test app at 0x10000 (0x180000),
coredump at 0x190000. Later application slots are dynamically managed upstream.
This initial Launcher layout is now deployed and independently verified; the
original FM1 Buddy layout is preserved in the complete original backups.

The upstream keyboot source at `myLibBuilder` commit
`c0132d43f00d819254e6d519d278e5e333c191ec` (last bootloader edit before the pinned
SDK release) gates configured keys on `on_key_gpio > 0`, excluding this board's
GPIO0. The profile therefore does not expose a configurable keyboot setting.
The same source enters the Launcher test partition on power-on and, by default,
deep-sleep wake. The retained SDK ELF regenerates an identical candidate
bootloader, and disassembly confirms the GPIO gate. Test these routes physically
before relying on them to recover a failed application.
GPIO0 held at power-on can enter ROM download mode; document the timing and
distinguish ROM recovery from Launcher recovery. A compiled image alone proves
neither route. Preserve a full verified flash and SD backup before approval to
flash. Coordination, approval procedure and test tracking:
https://gitea.katrax.xyz/katrax/esp32-platform

## Physical qualification progress — 2026-11-22

Initial source 0f54fa8 was approved, sparsely flashed and independently verified.
Boot/serial identity, visible landscape UI, touch wake and CFG/Main Menu navigation
passed; FT6336U detected. SD mounted first/repeat boot, configuration persisted,
and original FM1 NVS records remained intact. Touch corners, PSRAM integrity,
FM1 application return subsequently passed; MIDI and recovery remain incomplete. Default dimmer was
disabled during bring-up. Full original flash and relevant SD files are verified.

Native USB MSC enumerated and read 93 backed-up files, but exposed two defects
before any firmware-library copy: advertised capacity smaller than MBR extent,
and missing native serial after safe eject. Candidate code f6253d6 compiles with
physical card-size reporting and S3 hardware-CDC PHY reclaim on exit. These changes
were approved, flashed application-only and independently verified. Capacity now
covers the full partition and native serial returns after eject without RESET;
see coordinating USB_FIX_FLASH_PROPOSAL and evidence.
The generic fixes are separate commits/branches for possible future upstream review.

FM1 Buddy v0.1.44-launcher.1 is installed through the SD browser. Actual table/
application verification passed; original FM1 settings records retained. Owner
confirms FM1 display/boot and working touch wake into Launcher from FM1 deep sleep,
which qualifies the retained-pad release path once. Installed-app menu relaunch
also passed. Real FM1 USB/MIDI and deliberate recovery/full restore remain pending.

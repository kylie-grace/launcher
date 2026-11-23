# Freenove FNK0104S — experimental

This profile targets the **4-inch** board, not the FNK0104B 2.8-inch or
FNK0104N 3.5-inch models. Read-only USB inspection confirmed an ESP32-S3 rev0.2,
16 MB flash and 8 MB embedded PSRAM on the owner's board. Packaging confirms
FNK0104S with code A1B0; no PCB revision marking was visible in the owner's board
photos. Basic landscape display, touch navigation/wake and SD operation have
passed on physical hardware. Dedicated PSRAM integrity, touch-edge precision and
color calibration remain untested. Pin values below come from source and
official hardware documents, not electrical measurements.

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
| Native USB | ESP32-S3 D- 19 / D+ 20; native CDC/MSC observed on the actual unit |

Display SPI and SD_MMC are separate buses. The shared interface keeps TFT CS
high during initial setup, disables audio, extinguishes the RGB LED, sets BOOT
as input pull-up, then initializes touch and backlight after display startup.
The existing touch transforms match FM1 Buddy's rotation-1 swap-X/Y and mirror-Y
orientation. The FT6X36 mirror now uses dimension minus one minus coordinate for
its zero-based pixels; corner/edge coordinates still require physical validation.
The shared interface raises touch threshold to 40.
The interface explicitly releases retained backlight/touch-reset GPIO holds
before initialization. FM1 Buddy holds those pads across deep sleep; a wake into
Launcher must reclaim them. FM1 sleep followed by a real touchscreen wake into a
responsive Launcher passed once, including display/backlight and touch. This does
not qualify every cold-power, reset or wake path.

The Freenove README labels FNK0104S as ST7789; FM1 Buddy's dedicated `cyd-s3-4`
configuration and official FNK0104S setup archive both select ST7796. The official
four-inch schematic agrees with the pin mapping above. Do not pick an ST7789
driver from the README label alone. Owner box confirms FNK0104S; board photos
show no revision identifier (record unknown/no visible marking). Basic physical
display operation passed; controller silicon ID was not independently read.

## Large-touch home and appearance

The Freenove profile opts into `LARGE_TOUCH_HOME`; other board profiles retain
their existing UI. Source commits `c670439` and `697f8f3` implement the behavior
below. At this documentation update the new UI build is in progress, and the new
UI has **not yet been physically validated**. Earlier physical results below
refer to the deployed pre-redesign firmware, not this candidate.

The home screen puts installed applications first, with readable names and a
single tap to launch after the finger is released. `FM1Buddy` is presented as
**FM1 Buddy** without changing its partition or registry name. Landscape shows
up to four app cards per page; portrait shows up to two. Page arrows expose
additional installed applications. Existing registry/partition and boot helpers
remain responsible for finding and launching apps.

| Home control | Existing function reached |
| --- | --- |
| Library | SD firmware browser/installer; attempts to mount the card when tapped |
| Settings | Existing settings menu, including **Appearance / Color** |
| Tools | Installed-app management, USB storage, web interface, advanced partitions and power off |

Home footer controls and page arrows have 44-pixel-high touch targets. The shared
list UI uses at least 40 pixels of row content plus 4 pixels of spacing, with the
whole row tappable and a separate 44-pixel-high **Back** button below the list.
List rows also activate on the first tap after release; boards that do not opt
in retain the previous behavior of selecting a row before tapping it again.
Touch and legacy navigation flags are consumed together under the input mutex.
Fast touch polling remains enabled while tracking a tap. Dispatch waits for
160 ms without a touch report to avoid a held finger activating the next screen.
Actual touch feel still needs physical testing.

Choose **Settings → Appearance / Color** to select an accent. The palette keeps
white foreground text, a black background and subdued gray list bands; the home
screen reads the current accent rather than capturing an old menu color. The
boot animation and startup shortcut also follow the selected accent.

| Preset | RGB565 accent |
| --- | --- |
| Electric Pink (default) | `0xF8B2` |
| Violet | `0xB81F` |
| Blue | `0x3D5F` |
| Mint | `0x07D5` |
| Amber | `0xFD20` |
| Red | `0xF800` |
| White | `0xFFFF` |

Electric Pink uses RGB565 `0xF8B2`, derived from the source color `#FF1493` and
quantized to the display's color format. It is the default for missing settings
and is available explicitly in the selector; saved settings are still loaded.
Selection uses existing configuration persistence, with no new configuration
store. Firmware navigation and palette selection are implemented, not claims
that the new firmware has passed build or hardware acceptance.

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
bootloader, and disassembly confirms the GPIO gate. FM1 deep-sleep/touch return
and one RESET recovery were physically observed, within the specific scope below;
broader cold-power/startup-cancellation behavior remains untested.
GPIO0 held at power-on is the hardware ROM download route; physical button timing
has not been separately qualified. Native USB ROM read/programming has been used
successfully. Distinguish ROM recovery from Launcher recovery, and preserve full
verified flash and SD backups before programming. The coordinating project
records the owner's later authorization for routine firmware transfers/flashing;
public publication remains unauthorized. Coordination and test tracking:
https://gitea.katrax.xyz/katrax/esp32-platform

## Physical qualification progress — 2026-11-22

Initial source 0f54fa8 was approved, sparsely flashed and independently verified.
Boot/serial identity, visible landscape UI, touch wake and CFG/Main Menu navigation
passed; FT6336U detected. SD mounted first/repeat boot, configuration persisted,
and original FM1 NVS records remained intact. FM1 application return subsequently
passed as described below. Touch corners, PSRAM integrity and real FM1 USB/MIDI
remain incomplete. Default dimmer was disabled during bring-up. Full original
flash and relevant SD files are verified.

Native USB MSC enumerated and read 93 backed-up files, but exposed two defects
before any firmware-library copy: advertised capacity smaller than MBR extent,
and missing native serial after safe eject. Candidate code f6253d6 compiles with
physical card-size reporting and S3 hardware-CDC PHY reclaim on exit. These changes
were approved, flashed application-only and independently verified. Capacity now
covers the full partition and native serial returns after eject without RESET;
one observed return took 0.44 seconds. A later Windows Shell eject did not
complete; a locked/cache-flushed dismount/eject fallback restored serial. These
results do not qualify every OS eject path. See coordinating
USB_FIX_FLASH_PROPOSAL and evidence.
The generic fixes are separate commits/branches for possible future upstream review.

FM1 Buddy v0.1.44-launcher.1 is installed through the SD browser. Actual table/
application verification passed; original FM1 settings records retained. Owner
confirms FM1 display/boot and working touch wake into Launcher from FM1 deep sleep,
which qualifies the retained-pad release path once. Installed-app menu relaunch
also passed, and normal restart retained FM1 selection. Real FM1 USB/MIDI requires
the owner's separate manual test because the pedal uses the same USB connector
as the workstation.

The guarded recovery fixture was installed and intentionally panicked. It was
then stopped in independent ROM; the owner's subsequent physical RESET returned
to a responsive Launcher. The temporary `recove` menu entry remained until it
was removed through Launcher's native partition-delete operation. That removed
the table reference, not the unreferenced image bytes. Launcher and FM1 slots
remain allocated, with free space beginning at `0x3C0000`. This is a narrowly
observed RESET recovery and cleanup, not automatic fault-app deletion or proof
of full rollback. Full-original and full-platform restoration tests were deferred
under the owner's usability priority and remain **not performed**; verified
original/current recovery images are retained by the coordinating project.

## Optional UART staging

`flash firmware <name> <bytes> --no-reboot` and `flash overwrite <name> <bytes>
--no-reboot` use the existing native raw-app installer but remain in Launcher
once the image/table/OTA selection are committed. The reply is `OK flashed,
staged`. This permits independent ROM verification before an app takes over USB
host mode. Without the flag, existing automatic reboot behavior is unchanged.
This is staging, not rollback or atomic updating; `overwrite` replaces the old
slot bytes. Retain verified host images/data before updating. Never send a factory
image through this raw-app command. Qualification is recorded in the umbrella
project rather than inferred from a successful compile.

## Launcher moon button

The title-row moon control has a 44 × 44 pixel touch target. On this profile,
`HAS_TOUCH_SLEEP` enables deep sleep with FT6336U IRQ17 as an active-low EXT0 wake
source. The touch controller stays powered and scanning; its controller-sleep
command is deliberately unused. Backlight45 is held low, touch reset18 high and
audio enable1 high. The SD mount closes before sleeping. Input polling pauses
between complete I2C transactions, and a console guard refuses sleep while a host
command (including installation) is active. An unavailable touch controller,
unreleased IRQ or failed preparation leaves the unit awake.

A touch wakes through the existing bootloader into Launcher. This is a restart,
not resume at the previous program counter. Existing home-entry release gating
consumes the wake contact before allowing a new app selection. RTC IRQ ownership
and retained output pads are released on startup to support repeated cycles.
No partition, app-selection or theme change is needed. Measured sleep current
is not established. Build and physical qualification are recorded separately in
the coordinating project's TESTING/STATUS and issue9.

## Battery estimate and charging visibility

The [official 4-inch schematic at reference revision 90004f8](https://github.com/Freenove/Freenove_ESP32_S3_Display/blob/90004f874ed567b3c09d534d021172cb716e61a1/Schematic/4.0inch_ESP32-S3_Display_Schematic.pdf),
page 1, "Battery Charge and Discharge Circuit", shows BAT+ through R14=100K
to BAT_ADC and R15=100K to ground. BAT_ADC reaches ESP32-S3 GPIO9, so the
calibrated ADC millivolts are multiplied by two. No vendor code or artwork is
copied. The board uses a TP4054 charger; its CHRG output is not routed to an
ESP32 input, nor is there a VBUS sense input. This schematic does not expose
software-readable charge current, charge completion or cell presence.

The owner reports a MakerFocus 3000 mAh battery on the BAT connector. The
[manufacturer's matching product family](https://www.makerfocus.com/products/makerfocus-3-7v-3000mah-lithium-rechargeable-battery-1s-3c-lipo-battery-pack-of-4)
is a 3.7 V / 1S LiPo. Capacity does not turn this voltage measurement into a
fuel gauge. The displayed `~` estimate maps 3.30 V to 0% and 4.15 V to 100%,
clamps within 0..100, and reports unavailable outside 2.5..4.4 V. Eight calibrated
samples are averaged and cached for one second. Load, charging, divider/ADC
error and the cell's discharge curve affect the estimate; physical accuracy
and usable runtime have not been qualified.

`getBatteryStatus()` keeps measured charging **Unknown**. The owner subsequently
requested a practical USB/rising-voltage indication instead of `Charge: n/a`.
A separate `chargingEstimate` field now drives a bolt and `USB power` caption
when a data host is detected, or `Charging ~` after three successive10s windows
each rising at least8mV. It clears on USB disconnect, invalid/stale data, a
meaningful drop or30s without further rise. One load step/noisy sample does not
qualify. No hint leaves that caption blank. The legacy `isCharging()` hook uses
this same explicitly requested estimate; it is not measured charge current.

USB data cannot detect a plain wall adapter; voltage rise is a fallback there.
The BAT node can also rise without a cell, so none of this proves cell presence,
current or charge completion. Legacy `getBattery()` callers receive0 for
unavailable readings, while the typed API retains-1. Other ES3C profiles keep
their existing behavior.

### Declaring whether a battery is installed

On this large-touch profile, **Settings → Battery installed** is a single
checkbox. It starts **Off** for fresh/missing NVS, including the first upgrade
from a build without this choice. Leave it Off while the BAT connector is empty:
the home header shows a power symbol and `USB` / `USB power` when a data host is
detected, otherwise `Power`. It shows no percentage or charging-battery hint.

After reconnecting the supported 1S battery, turn the checkbox On to restore the
existing approximate `~%` voltage display and requested charging estimate. This
is a user declaration, not a new cell-presence sensor. Raw BAT voltage remains
available for diagnostics; charger-rail readings with no cell must not be used
to tune a battery-percentage offset. Charge Mode requires this checkbox On.

The choice uses the existing settings paths: JSON boolean `batteryInstalled`,
and `batInstalled` in the existing `launcher` NVS namespace. Missing or invalid
legacy JSON preserves the loaded NVS/current choice; explicit factory reset
returns it to Off. SD default-recovery does not erase the hardware choice.
Other board profiles, application settings and the typed measured-charge state
are unchanged.

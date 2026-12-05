# Launcher — Freenove platform integration

This branch preserves the original project and adds a documented downstream
integration. Upstream README content remains below its entry-point link.
The guide does not change source/dependency license boundaries.

- Original source: https://github.com/bmorcelli/Launcher
- Retained base: 6b432e4e185ceaebad14fb902d750d699b380bbd
- Reviewed development head: 64dbdae87df5d033a6d49611d8a3912bb2f3a8e3
- Qualified code checkpoint: 64dbdae87df5d033a6d49611d8a3912bb2f3a8e3
- Root source license: MIT; dependencies/assets remain separate.

## Downstream changes and date

Modified by ESP32 Platform contributors during 2026-11-22 through 2026-12-05;
this integration/publication note was prepared 2026-12-05. Original authorship,
source history and required notices are retained.

Adds the FNK0104S board profile through existing HAL support, warm GPIO/USB handoff and SD handling fixes. The larger touch home has selectable accent color (electric pink preferred), clear utility controls, neutral app cards except while pressed, clean startup, sleep/wake and estimated battery status.

## Build and source

Use `pio run -e freenove-fnk0104s`. Keep the platform/custom keyboot SDK and dependencies pinned by the source configuration. Read [board wiring](boards/freenove-fnk0104s/connections.md), [board profile](boards/freenove-fnk0104s/platformio.ini) and [new board guide](boards/NEW_BOARD_GUIDE.md).

The maintained workstation builds are recorded; a fresh external developer
machine has not been qualified. A documentation/notice-only publication commit
is not a new firmware build or physical result.

## Integration and data ownership

Launcher owns installation, table allocation and boot selection. Keep APP_TEST at the qualified reserved address with the existing compatible keyboot configuration. Do not reclaim another application’s owned data store or allocate all free space for one new app.

On managed firmware install only a measured/checksummed ESP32-S3 raw app through
Launcher after verified current flash/SD backups and live ownership checks.
Never substitute a generated factory image, bootloader or partition table.
Use dynamic allocation rather than reserving all remaining flash for an app.

## Qualification

Installed; owner accepts home, touch, sleep and return.

Source inspection, host tests, successful compilation, ROM image verification
and actual hardware/owner use are distinct. Detailed pedal/update/store, second
Mac, outage/hold/profile and full-image restoration checks must not be inferred
from another result. Public binary/license clearance is separate from source
publication. No private backups, runtime pairing state or test ZIPs are included
as approved public artifacts.

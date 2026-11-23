#ifndef LAUNCHER_BATTERY_STATUS_H
#define LAUNCHER_BATTERY_STATUS_H

#include <cstdint>

struct LauncherBatteryStatus {
    enum class ChargeState : uint8_t { Unknown, NotCharging, Charging };
    int millivolts = 0;
    int percent = -1; // voltage estimate only; -1 means implausible/unavailable
    ChargeState chargeState = ChargeState::Unknown;
    bool usbDataConnected = false; // data-host detection, never charge current
};

// Coarse 1S LiPo estimate using the existing Launcher's voltage endpoints.
// 3.30 V maps to 0%, 4.15 V to 100%; load/charging shift voltage, so callers
// should show "~". There is no cell-presence or coulomb-counting information.
inline int launcherBatteryPercentFromMillivolts(uint32_t millivolts) {
    if (millivolts < 2500 || millivolts > 4400) return -1;
    if (millivolts <= 3300) return 0;
    if (millivolts >= 4150) return 100;
    return static_cast<int>((millivolts - 3300) * 100 / (4150 - 3300));
}

#endif

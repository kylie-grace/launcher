#ifndef LAUNCHER_BATTERY_STATUS_H
#define LAUNCHER_BATTERY_STATUS_H

#include <cstdint>

struct LauncherBatteryStatus {
    enum class ChargeState : uint8_t { Unknown, NotCharging, Charging };
    int millivolts = 0;
    int percent = -1; // voltage estimate only; -1 means implausible/unavailable
    ChargeState chargeState = ChargeState::Unknown;
    bool usbDataConnected = false; // data-host detection, never charge current
    bool chargingEstimate = false; // requested USB/rising-voltage hint, not measured current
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

// A data host gives an immediate external-power hint. For a wall charger with
// no USB data, require three successive 10s rises of at least 8mV, rather than
// turning one noisy reading or a load-step into a charging indication.
class LauncherBatteryChargeEstimate {
    bool initialized = false;
    bool previousUsb = false;
    bool rising = false;
    unsigned riseWindows = 0;
    int checkpointMv = 0;
    uint32_t checkpointAt = 0;
    uint32_t lastRiseAt = 0;

public:
    bool update(int millivolts, bool usbDataConnected, uint32_t now) {
        const bool valid = millivolts >= 2500 && millivolts <= 4400;
        if (!valid || !initialized || usbDataConnected != previousUsb ||
            uint32_t(now - checkpointAt) > 20000) {
            initialized = valid;
            previousUsb = usbDataConnected;
            rising = false;
            riseWindows = 0;
            checkpointMv = millivolts;
            checkpointAt = lastRiseAt = now;
            return usbDataConnected;
        }

        if (millivolts < checkpointMv - 25) {
            // Clear promptly after a meaningful voltage drop, including unplug.
            rising = false;
            riseWindows = 0;
            checkpointMv = millivolts;
            checkpointAt = now;
        } else if (uint32_t(now - checkpointAt) >= 10000) {
            const int delta = millivolts - checkpointMv;
            if (delta >= 8) {
                if (riseWindows < 3) ++riseWindows;
                lastRiseAt = now;
                if (riseWindows >= 3) rising = true;
            } else {
                riseWindows = 0;
                if (delta <= -8 || uint32_t(now - lastRiseAt) >= 30000) rising = false;
            }
            checkpointMv = millivolts;
            checkpointAt = now;
        }
        return usbDataConnected || rising;
    }
};

#endif

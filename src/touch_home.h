#pragma once
#include <stdint.h>

// Consume contacts that were already down when a screen opened. A new view
// becomes interactive only after the entry gesture has completely lifted.
class LauncherTouchEntryGate {
    uint32_t lastContact;
    bool armed = false;
public:
    static constexpr uint32_t QuietMs = 160;
    explicit LauncherTouchEntryGate(uint32_t now) : lastContact(now) {}
    bool ready() const { return armed; }
    bool update(bool pressed, uint32_t now) {
        if (!armed) {
            if (pressed) lastContact = now;
            else if (uint32_t(now - lastContact) >= QuietMs) armed = true;
        }
        return armed;
    }
};

// Large touchscreen home, enabled only by a board's LARGE_TOUCH_HOME profile.
void launcherTouchHome();

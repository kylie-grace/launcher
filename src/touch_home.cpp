#if defined(LARGE_TOUCH_HOME)

#include "touch_home.h"
#include "app_registry.h"
#include "display.h"
#include "idf/launcher_platform.h"
#include "massStorage.h"
#include "mykeyboard.h"
#include "partitioner.h"
#include "powerSave.h"
#include "sd_functions.h"
#include "settings.h"
#include "webInterface.h"
#include <interface.h>

#include <algorithm>

namespace {
constexpr unsigned long kTouchReleaseQuietMs = LauncherTouchEntryGate::QuietMs;

uint16_t blend(uint16_t base, uint16_t ink, unsigned amount) {
    const unsigned r = (((base >> 11) & 31) * (100 - amount) + ((ink >> 11) & 31) * amount) / 100;
    const unsigned g = (((base >> 5) & 63) * (100 - amount) + ((ink >> 5) & 63) * amount) / 100;
    const unsigned b = ((base & 31) * (100 - amount) + (ink & 31) * amount) / 100;
    return (r << 11) | (g << 5) | b;
}

int homeHeight() { return (rotation & 1) ? panelWidth() : panelHeight(); }
int appsPerPage() { return tftWidth >= 400 ? 4 : 2; }

#if defined(ANALOG_BAT_PIN)
void refreshBatteryHeader(bool force) {
    static int lastPercent = -2;
    static LauncherBatteryStatus::ChargeState lastCharge = LauncherBatteryStatus::ChargeState::Unknown;
    static bool lastEstimate = false, lastUsb = false, lastInstalled = false;
    const bool installed = launcherBatteryInstalled();
    const LauncherBatteryStatus status = getBatteryStatus();
    if (!force && installed == lastInstalled && status.usbDataConnected == lastUsb &&
        (!installed || (status.percent == lastPercent && status.chargeState == lastCharge &&
                        status.chargingEstimate == lastEstimate))) return;
    lastInstalled = installed;
    lastPercent = status.percent;
    lastCharge = status.chargeState;
    lastEstimate = status.chargingEstimate;
    lastUsb = status.usbDataConnected;
    const int x = tftWidth - 180;
    const uint16_t foreground = getComplementaryColor(BGCOLOR);
    const uint16_t muted = blend(BGCOLOR, foreground, 56);
    tft->fillRect(x, 4, 112, 44, BGCOLOR);
    if (!installed) {
        // The board cannot sense cell presence. User-declared USB-only mode
        // hides charger-rail "capacity" and never draws a charging battery.
        tft->drawCircle(x + 13, 21, 10, ALCOLOR);
        tft->fillRect(x + 9, 9, 8, 10, BGCOLOR);
        tft->drawLine(x + 13, 9, x + 13, 22, ALCOLOR);
        tft->drawLine(x + 14, 9, x + 14, 22, ALCOLOR);
        tft->setTextSize(2);
        tft->setTextColor(foreground);
        tft->drawString(status.usbDataConnected ? "USB" : "Power", x + 34, 11);
        tft->setTextSize(1);
        tft->setTextColor(muted);
        tft->drawString(status.usbDataConnected ? "USB power" : "Battery off", x, 33);
        if (!force) tft->display(false);
        return;
    }
    tft->drawRoundRect(x, 14, 25, 14, 2, ALCOLOR);
    tft->fillRect(x + 25, 18, 3, 6, ALCOLOR);
    if (status.percent >= 0)
        tft->fillRect(x + 3, 17, 19 * status.percent / 100, 8, ALCOLOR);
    const bool charging = status.chargeState == LauncherBatteryStatus::ChargeState::Charging ||
                          status.chargingEstimate;
    if (charging) {
        // Contrasting lightning bolt within the gauge; the text explains its source.
        const int cx = x + 13, cy = 21;
        tft->fillTriangle(cx + 2, cy - 6, cx - 5, cy + 2, cx + 1, cy + 2, BGCOLOR);
        tft->fillTriangle(cx - 2, cy + 6, cx + 5, cy - 2, cx - 1, cy - 2, BGCOLOR);
        tft->fillTriangle(cx + 1, cy - 5, cx - 3, cy + 1, cx + 1, cy + 1, foreground);
        tft->fillTriangle(cx - 1, cy + 5, cx + 3, cy - 1, cx - 1, cy - 1, foreground);
    }
    const String percent = status.percent >= 0 ? "~" + String(status.percent) + "%" : "--%";
    tft->setTextSize(2);
    tft->setTextColor(foreground);
    tft->drawString(percent, x + 34, 11);
    const char *charge = status.usbDataConnected ? "USB power" : status.chargingEstimate ? "Charging ~" : "";
    if (status.chargeState == LauncherBatteryStatus::ChargeState::Charging) charge = "Charging";
    else if (status.chargeState == LauncherBatteryStatus::ChargeState::NotCharging) charge = "Not charging";
    tft->setTextSize(1);
    tft->setTextColor(muted);
    tft->drawString(charge, x, 33);
    if (!force) tft->display(false);
}
#endif

void clearInput() {
    launcherInputLock();
    resetGlobals();
    launcherInputUnlock();
}

void prepareChildScreen() {
    LongPress = false;
    clearInput();
    tft->fillScreen(BGCOLOR);
    tft->display(false);
}

String appTitle(const LauncherAppMetadata &app) {
    const String name = app.name.isEmpty() ? app.label : app.name;
    return name == "FM1Buddy" ? String("FM1 Buddy") : name;
}

void text(const String &value, int x, int y, int size, uint16_t color) {
    tft->setTextSize(size);
    tft->setTextColor(color);
    tft->drawString(value, x, y);
}

void centered(const String &value, int x, int y, int size, uint16_t color) {
    tft->setTextSize(size);
    tft->setTextColor(color);
    tft->drawCentreString(value, x, y);
}

void appName(const String &name, int x, int y, int width, int size, uint16_t color) {
    tft->setTextSize(size);
    if (tft->textWidth(name) <= width) {
        text(name, x, y, size, color);
        return;
    }
    int split = name.length() - 1;
    while (split > 1 && tft->textWidth(name.substring(0, split)) > width) --split;
    const int space = name.lastIndexOf(' ', split);
    if (space > 0 && tft->textWidth(name.substring(space + 1)) <= width) split = space;
    String tail = name.substring(split);
    tail.trim();
    if (tft->textWidth(tail) > width) {
        while (tail.length() > 0 && tft->textWidth(tail + "...") > width) tail.remove(tail.length() - 1);
        tail += "...";
    }
    text(name.substring(0, split), x, y, size, color);
    text(tail, x, y + size * 8 + 3, size, color);
}

void showTools() {
    bool done = false;
    std::vector<Option> items = {
        {"Manage installed apps", []() { launcherShowAppLauncher(); }},
#if defined(SOC_USB_OTG_SUPPORTED) && !defined(DISABLE_MASS_STORAGE)
        {"USB storage", []() {
             if (setupSdCard()) MassStorage();
             else displayError("Insert an SD card");
         }},
#endif
        {"Web interface", []() { loopOptionsWebUi(); }},
        {"Partitions (advanced)", []() { partList(); }},
        {"Power off", []() { powerOff(); }},
        {"Back to apps", [&done]() { done = true; }},
    };
    while (!done) {
        returnToMenu = false;
        if (loopOptions(items) < 0 || returnToMenu) break;
    }
}

std::vector<MenuOptions> controlsFor(
    const std::vector<LauncherAppMetadata> &apps, int &page, int pages
) {
    std::vector<MenuOptions> controls;
    const int width = tftWidth;
    const int height = homeHeight();
    const int footerY = height - 58;
    const int cardsY = pages > 1 ? 110 : 70;
    const int first = page * appsPerPage();
    const int count = std::min(appsPerPage(), static_cast<int>(apps.size()) - first);
    const int cols = count == 1 || width < 400 ? 1 : 2;
    const int rows = count > 0 ? (count + cols - 1) / cols : 1;
    const int cardWidth = (width - 32 - (cols - 1) * 12) / cols;
    const int cardHeight = (footerY - cardsY - 12 - (rows - 1) * 12) / rows;

    for (int i = 0; i < count; ++i) {
        const auto &app = apps[first + i];
        const String label = app.label;
        const String title = appTitle(app);
        controls.push_back({title, "Tap to launch", [label]() { launcherBootAppByLabel(label.c_str()); }});
        controls.back().setCoords(16 + (i % cols) * (cardWidth + 12), cardsY + (i / cols) * (cardHeight + 12),
                                  cardWidth, cardHeight);
    }

    const int buttonWidth = (width - 52) / 3;
    controls.push_back({"Library", "Install firmware", []() {
                            if (setupSdCard()) loopSD(false);
                            else displayError("Insert an SD card");
                        }});
    controls.back().setCoords(16, footerY, buttonWidth, 44);
    controls.push_back({"Settings", "Color & screen", []() { settings_menu(); }});
    controls.back().setCoords(26 + buttonWidth, footerY, buttonWidth, 44);
    controls.push_back({"Tools", "USB & advanced", []() { showTools(); }});
    controls.back().setCoords(36 + buttonWidth * 2, footerY, buttonWidth, 44);

#if defined(HAS_TOUCH_SLEEP)
    controls.push_back({"Sleep", "", []() {
                            if (!sleepForTouch()) displayError("Could not sleep. Try again.");
                        }});
    controls.back().setCoords(width - 60, 4, 44, 44);
#endif

    if (pages > 1) {
        controls.push_back({"<", "", [&page]() { --page; }, page > 0});
        controls.back().setCoords(width / 2 - 78, 52, 44, 44);
        controls.push_back({">", "", [&page]() { ++page; }, page + 1 < pages});
        controls.back().setCoords(width / 2 + 34, 52, 44, 44);
    }
    return controls;
}

void drawHome(
    const std::vector<LauncherAppMetadata> &apps, const std::vector<MenuOptions> &controls,
    int selected, int pressedIndex, int page, int pages
) {
    const int width = tftWidth;
    const uint16_t foreground = getComplementaryColor(BGCOLOR);
    const uint16_t muted = blend(BGCOLOR, foreground, 56);
    const int appCount = std::min(appsPerPage(), static_cast<int>(apps.size()) - page * appsPerPage());
    tft->fillScreen(BGCOLOR);
    tft->fillRoundRect(16, 14, 5, 24, 2, ALCOLOR);
    const int titleSize = width < 400 ? 2 : 3;
    text("Launcher", 31, titleSize == 3 ? 13 : 17, titleSize, foreground);
    const int subtitleY = pages > 1 ? 70 : 54;
    text(width < 400 && pages > 1 ? "Apps" : "Choose an app", 18, subtitleY, 1, muted);
    const String count = String(static_cast<unsigned>(apps.size())) +
                         (width < 400 && pages > 1 ? " apps" :
                          apps.size() == 1 ? " app installed" : " apps installed");
    tft->setTextSize(1);
    text(count, width - 18 - tft->textWidth(count), subtitleY, 1, muted);
    if (pages > 1) centered(String(page + 1) + "/" + String(pages), width / 2, 70, 1, muted);
#if defined(ANALOG_BAT_PIN)
    refreshBatteryHeader(true);
#endif

    if (apps.empty()) {
        tft->fillRoundRect(16, 70, width - 32, homeHeight() - 140, 10,
                           blend(BGCOLOR, foreground, 5));
        centered("Your apps live here", width / 2, 119, 2, foreground);
        centered(sdcardMounted ? "Open Library to install firmware" : "Insert an SD card to get started",
                 width / 2, 151, 1, muted);
    }

    for (size_t i = 0; i < controls.size(); ++i) {
        const auto &item = controls[i];
        const bool focused = static_cast<int>(i) == selected && item.active;
        const bool appCard = static_cast<int>(i) < appCount;
        const bool emphasized = appCard ? static_cast<int>(i) == pressedIndex && item.active : focused;
        const uint16_t surface = blend(BGCOLOR, emphasized ? ALCOLOR : foreground, emphasized ? 15 : 6);
        const uint16_t outline = appCard || focused ? ALCOLOR : blend(BGCOLOR, foreground, 20);
        const uint16_t labelColor = item.active ? foreground : blend(BGCOLOR, foreground, 30);
        tft->fillRoundRect(item.x, item.y, item.w, item.h, 9, surface);
        tft->drawRoundRect(item.x, item.y, item.w, item.h, 9, outline);
        if (focused) tft->drawRoundRect(item.x + 1, item.y + 1, item.w - 2, item.h - 2, 8, ALCOLOR);

        if (static_cast<int>(i) < appCount) {
            const int font = appCount == 1 ? 3 : 2;
            const bool compact = item.h < 80;
            const int titleY = item.y + (item.h > 100 ? (item.h - font * 8 - 25) / 2 : compact ? 8 : 14);
            appName(item.name, item.x + 17, titleY, item.w - 58, font, labelColor);
            text(item.text, item.x + 18, item.y + item.h - (compact ? 15 : 27), compact ? 1 : 2, muted);
            const int arrowX = item.x + item.w - 23;
            const int arrowY = item.y + item.h / 2;
            tft->drawLine(arrowX - 5, arrowY - 7, arrowX + 2, arrowY, ALCOLOR);
            tft->drawLine(arrowX + 2, arrowY, arrowX - 5, arrowY + 7, ALCOLOR);
        } else if (item.name == "Sleep") {
            const int cx = item.x + item.w / 2;
            const int cy = item.y + item.h / 2;
            tft->fillCircle(cx, cy, 11, item.active ? ALCOLOR : muted);
            tft->fillCircle(cx + 5, cy - 4, 10, surface);
        } else if (item.text.isEmpty()) {
            centered(item.name, item.x + item.w / 2, item.y + 11, 2, labelColor);
        } else {
            const int font = item.w >= 110 ? 2 : 1;
            centered(item.name, item.x + item.w / 2, item.y + 6, font, labelColor);
            centered(item.text, item.x + item.w / 2, item.y + 28, 1,
                     item.active ? muted : blend(BGCOLOR, foreground, 25));
        }
    }
    tft->display(false);
}
} // namespace

void launcherTouchHome() {
    static int page = 0;
    LauncherPartitionTable table;
    if (launcherPartitionReadCurrent(table)) launcherPruneAppRegistry(table);
    const std::vector<LauncherAppMetadata> apps = launcherListInstalledApps();
    const int pages = std::max(1, (static_cast<int>(apps.size()) + appsPerPage() - 1) / appsPerPage());
    page = std::max(0, std::min(page, pages - 1));
    std::vector<MenuOptions> controls = controlsFor(apps, page, pages);
    int selected = 0;
    int pendingTouch = -1;
    bool trackingTouch = false;
    unsigned long lastTouchAt = 0;
    bool redraw = true;
#if defined(ANALOG_BAT_PIN)
    unsigned long lastBatteryAt = launcherMillis();
#endif
    LauncherTouchEntryGate entryGate(launcherMillis());
    LongPress = true; // sample held entry contacts continuously until they lift
    clearInput();

    while (true) {
        if (redraw) {
            drawHome(apps, controls, selected, trackingTouch ? pendingTouch : -1, page, pages);
            redraw = false;
        }
#if defined(ANALOG_BAT_PIN)
        if (launcherMillis() - lastBatteryAt >= 2000) {
            lastBatteryAt = launcherMillis();
            refreshBatteryHeader(false);
        }
#endif

        int touchX = 0, touchY = 0;
        bool touched = false;
        bool entryHeld = false;
        bool next = false, previous = false, select = false, back = false;
        launcherInputLock();
        entryHeld = touchPoint.pressed || NextPress || PrevPress || UpPress || DownPress ||
                    SelPress || EscPress || AnyKeyPress;
        if (touchPoint.pressed) {
            touched = true;
            touchX = touchPoint.x;
            touchY = touchPoint.y;
        } else if (!trackingTouch && entryGate.ready()) {
            next = NextPress || DownPress;
            previous = PrevPress || UpPress;
            select = SelPress;
            back = EscPress;
        }
        // Consume touch and its legacy footer/ESC heat-map flags atomically. Only
        // this snapshot may trigger an action; a later poll belongs to the next frame.
        resetGlobals();
        launcherInputUnlock();

        if (!entryGate.ready()) {
            if (entryGate.update(entryHeld, launcherMillis())) LongPress = false;
            checkReboot();
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        int activate = -1;
        if (touched) {
            const int previouslyPressed = trackingTouch ? pendingTouch : -1;
            trackingTouch = true;
            LongPress = true; // asks the shared board input handler to poll held touches
            lastTouchAt = launcherMillis();
            pendingTouch = -1;
            for (size_t i = 0; i < controls.size(); ++i) {
                if (controls[i].active && controls[i].contain(touchX, touchY)) {
                    pendingTouch = i;
                    if (selected != pendingTouch) redraw = true;
                    selected = pendingTouch;
                    break;
                }
            }
            if (pendingTouch != previouslyPressed) redraw = true;
        } else if (trackingTouch) {
            if (launcherMillis() - lastTouchAt >= kTouchReleaseQuietMs) {
                trackingTouch = false;
                LongPress = false;
                activate = pendingTouch;
                pendingTouch = -1;
                redraw = true;
                clearInput();
            }
        } else {
            if (next) {
                selected = (selected + 1) % controls.size();
                wakeUpScreen();
                redraw = true;
            }
            if (previous) {
                selected = (selected + controls.size() - 1) % controls.size();
                wakeUpScreen();
                redraw = true;
            }
            if (select) activate = selected;
            if (back) {
                prepareChildScreen();
                showTools();
                return;
            }
        }

        if (activate >= 0 && controls[activate].active) {
            wakeUpScreen();
            prepareChildScreen();
            returnToMenu = false;
            controls[activate].action();
            return; // re-read app registry, geometry and live theme after a child screen
        }
        checkReboot();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

#endif // LARGE_TOUCH_HOME

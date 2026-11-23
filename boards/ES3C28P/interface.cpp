#include "hal/bright/bright.h"
#include "hal/device.h"
#include "hal/inputs/touch.h"
#include "idf/launcher_platform.h"
#include "powerSave.h"
#include <Wire.h>
#include <driver/gpio.h>
#include <interface.h>
#if defined(LARGE_TOUCH_HOME) && defined(ANALOG_BAT_PIN)
#include <mutex>
#include <soc/soc_caps.h>
#if SOC_USB_SERIAL_JTAG_SUPPORTED
#include <driver/usb_serial_jtag.h>
#endif
#endif
#if defined(HAS_TOUCH_SLEEP)
#include "sd_functions.h"
#include "serial_console.h"
#include <atomic>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#endif

// ES3C28P — ESP32-S3 + 2.8" ILI9341V (SPI) + FT6336G capacitive touch (I2C).
// The SD card is wired to the SDIO interface, not SPI; the pins live in
// platformio.ini and sd_functions.cpp mounts it in 4-bit mode from there.

// BOOT button (GPIO0) — the only physical key on the module, used as Esc.
#define BOOT_BTN 0

#if defined(HAS_TOUCH_SLEEP)
// Cooperative pause, acknowledged only between complete input/I2C polls.
// CAS prevents a cancelled request from receiving a late acknowledgement.
static std::atomic<uint32_t> sleepInputState{0}; // 0 running, 1 requested, 2 quiescent
static bool touchWakeReady = false;
#endif

static DeviceTouch touchCfg() {
    DeviceTouch cfg;
    cfg.pin_sda = TOUCH_SDA;
    cfg.pin_scl = TOUCH_SCL;
    cfg.pin_rst = TOUCH_RST;
    cfg.pin_irq = TOUCH_INT;
    // rotation:        0      1      2      3
    bool swapXY[4] = {false, true, false, true};
    bool mirrorX[4] = {false, false, true, true};
    bool mirrorY[4] = {false, true, true, false};
    for (int i = 0; i < 4; i++) {
        cfg.SwapXY[i] = swapXY[i];
        cfg.MirrorX[i] = mirrorX[i];
        cfg.MirrorY[i] = mirrorY[i];
    }
    return cfg;
}

void _setup_gpio() {
#if defined(HAS_TOUCH_SLEEP)
    // EXT0 selects the RTC mux. Restore digital input on every wake, including
    // repeated sleep cycles, before SensorLib configures the same IRQ pad.
    gpio_deep_sleep_hold_dis();
    rtc_gpio_deinit(static_cast<gpio_num_t>(TOUCH_INT));
    launcherGpioInputPullup(TOUCH_INT);
    gpio_hold_dis(static_cast<gpio_num_t>(AUDIO_EN_PIN));
#endif
    // A previous app can retain these pads across deep sleep. Reclaim them
    // before display/touch initialization so wake-up cannot leave them held off.
    gpio_hold_dis(static_cast<gpio_num_t>(TFT_BL));
    gpio_hold_dis(static_cast<gpio_num_t>(TOUCH_RST));

    // TFT CS high so the bus is quiet while everything else comes up
    pinMode(TFT_CS, OUTPUT);
    digitalWrite(TFT_CS, HIGH);

    // Audio codec disabled by default (Audio_EN is active LOW)
    pinMode(AUDIO_EN_PIN, OUTPUT);
    digitalWrite(AUDIO_EN_PIN, HIGH);

    // WS2812 status LED off. neopixelWrite() ships with the Arduino core, so the
    // board needs no external LED library.
    neopixelWrite(RGB_LED_PIN, 0, 0, 0);

    // BOOT button doubles as the Esc key
    launcherGpioInputPullup(BOOT_BTN);
}

void _post_setup_gpio() {
    // Backlight PWM — must be done after tft.init()
    hal_bright_attach(TFT_BL);
    hal_bright_set(TFT_BL, bright);

    // Capacitive touch. Raise the touch threshold (chip default ~22) to
    // reduce phantom touches when the module sits in a case.
#if defined(HAS_TOUCH_SLEEP)
    touchWakeReady = hal_touch_init(touchCfg());
#else
    hal_touch_init(touchCfg());
#endif
    hal_touch_set_threshold(40);
}

void _setBrightness(uint8_t brightval) { hal_bright_set(TFT_BL, brightval); }

#if defined(LARGE_TOUCH_HOME) && defined(ANALOG_BAT_PIN)
LauncherBatteryStatus getBatteryStatus() {
    static std::mutex lock;
    std::lock_guard<std::mutex> guard(lock); // UI and read-only UART diagnostics
    static bool initialized = false, sampled = false;
    static uint32_t lastSample = 0;
    static LauncherBatteryStatus cached;
    static LauncherBatteryChargeEstimate estimate;
    if (!initialized) {
        launcherGpioInput(ANALOG_BAT_PIN);
        analogSetPinAttenuation(ANALOG_BAT_PIN, ADC_11db);
        (void)analogReadMilliVolts(ANALOG_BAT_PIN);
        initialized = true;
    }
    const uint32_t now = launcherMillis();
    if (!sampled || now - lastSample >= 1000) {
        uint32_t sum = 0;
        for (unsigned sample = 0; sample < 8; ++sample) sum += analogReadMilliVolts(ANALOG_BAT_PIN);
        // Official FNK0104S schematic: R14=R15=100K, BAT_ADC on GPIO9.
        cached.millivolts = static_cast<int>((sum * 2 + 4) / 8);
        cached.percent = launcherBatteryPercentFromMillivolts(cached.millivolts);
        sampled = true;
        lastSample = now;
    }
    // TP4054 CHRG and VBUS are not routed to an ESP32 sense input. The BAT
    // node can also rise with no cell attached, so neither voltage nor USB
    // data traffic establishes cell presence, charging, or charge completion.
    cached.chargeState = LauncherBatteryStatus::ChargeState::Unknown;
#if SOC_USB_SERIAL_JTAG_SUPPORTED
    cached.usbDataConnected = usb_serial_jtag_is_connected();
#endif
    cached.chargingEstimate = estimate.update(cached.millivolts, cached.usbDataConnected, now);
    return cached;
}

int getBattery() {
    const int percent = getBatteryStatus().percent;
    return percent < 0 ? 0 : percent; // legacy callers expect a 0..100 integer
}

// Use the owner's requested hint consistently; measured chargeState stays Unknown.
bool isCharging() { return getBatteryStatus().chargingEstimate; }
#endif

void InputHandler(void) {
#if defined(HAS_TOUCH_SLEEP)
    uint32_t requested = 1;
    if (sleepInputState.compare_exchange_strong(requested, 2) || requested == 2) return;
#endif
    static long tm = launcherMillis();
    if (launcherMillis() - tm > 250 || LongPress) {
        LTouchPoint t;
        checkPowerSaveTime();
        if (hal_touch_read(touchCfg(), t)) {
            tm = launcherMillis();
            if (!hal_touch_apply(t)) return;
        } else if (launcherGpioRead(BOOT_BTN) == LOW) {
            tm = launcherMillis();
            if (!wakeUpScreen()) {
                AnyKeyPress = true;
                EscPress = true;
            }
        }
    }
}

#if defined(HAS_TOUCH_SLEEP)
bool sleepForTouch() {
    const auto irq = static_cast<gpio_num_t>(TOUCH_INT);
    if (!touchWakeReady || !rtc_gpio_is_valid_gpio(irq) || !xHandle ||
        xTaskGetCurrentTaskHandle() == xHandle || !launcherSerialTryPause())
        return false;
    // Read the boot policy only after excluding a concurrent settings command.
    if (DDLB) {
        launcherSerialResume();
        return false;
    }

    const bool wasSleeping = isSleeping;
    const bool wasMounted = sdcardMounted;
    bool rtcOwned = false, wakeArmed = false, blDetached = false, deepHold = false;
    bool blHeld = false, rstHeld = false, audioHeld = false;
    isSleeping = true; // prevents the input task's idle dimmer changing PWM
    sleepInputState = 1;

    auto cancel = [&]() {
        if (wakeArmed) esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_EXT0);
        if (deepHold) gpio_deep_sleep_hold_dis();
        if (blHeld) gpio_hold_dis(static_cast<gpio_num_t>(TFT_BL));
        if (rstHeld) gpio_hold_dis(static_cast<gpio_num_t>(TOUCH_RST));
        if (audioHeld) gpio_hold_dis(static_cast<gpio_num_t>(AUDIO_EN_PIN));
        if (rtcOwned) {
            rtc_gpio_deinit(irq);
            launcherGpioInputPullup(TOUCH_INT);
        }
        if (wasMounted && !sdcardMounted) setupSdCard(); // never auto-formats
        if (blDetached) hal_bright_attach(TFT_BL);
        hal_bright_set(TFT_BL, isScreenOff ? 0 : dimmer ? 5 : bright);
        isSleeping = wasSleeping;
        sleepInputState = 0;
        launcherSerialResume();
        return false;
    };

    const uint32_t pauseAt = launcherMillis();
    while (sleepInputState.load() != 2 && launcherMillis() - pauseAt < 500) launcherDelayMs(1);
    if (sleepInputState.load() != 2) return cancel();

    // FT6X36 initialization uses SensorLib interruptPolling(): G_MODE=0. Keep
    // the controller active; its sleep() requires reset and cannot touch-wake.
    // Allow the activating finger to lift, then require a stable released IRQ.
    uint32_t releasedAt = launcherMillis();
    const uint32_t releaseDeadline = releasedAt;
    while (launcherMillis() - releasedAt < 100) {
        if (launcherGpioRead(TOUCH_INT) == LOW) releasedAt = launcherMillis();
        if (launcherMillis() - releaseDeadline >= 1000) return cancel();
        launcherDelayMs(5);
    }

    if (rtc_gpio_init(irq) != ESP_OK) return cancel();
    rtcOwned = true;
    if (rtc_gpio_set_direction(irq, RTC_GPIO_MODE_INPUT_ONLY) != ESP_OK ||
        rtc_gpio_pullup_en(irq) != ESP_OK || rtc_gpio_pulldown_dis(irq) != ESP_OK ||
        rtc_gpio_get_level(irq) == LOW || esp_sleep_enable_ext0_wakeup(irq, 0) != ESP_OK)
        return cancel();
    wakeArmed = true;

    // Home has no open file operations; the held console guard excludes its
    // background installer/settings commands. Cleanly unmount before CPU sleep.
    if (sdcardMounted) {
        SDM.end();
        sdcardMounted = false;
    }
    launcherConsoleFlush();
    neopixelWrite(RGB_LED_PIN, 0, 0, 0);
    launcherGpioOutput(AUDIO_EN_PIN);
    launcherGpioWrite(AUDIO_EN_PIN, HIGH);
    launcherGpioOutput(TOUCH_RST);
    launcherGpioWrite(TOUCH_RST, HIGH);
    hal_bright_set(TFT_BL, 0);
    ledcDetach(TFT_BL);
    blDetached = true;
    launcherGpioOutput(TFT_BL);
    launcherGpioWrite(TFT_BL, LOW);
    blHeld = gpio_hold_en(static_cast<gpio_num_t>(TFT_BL)) == ESP_OK;
    rstHeld = gpio_hold_en(static_cast<gpio_num_t>(TOUCH_RST)) == ESP_OK;
    audioHeld = gpio_hold_en(static_cast<gpio_num_t>(AUDIO_EN_PIN)) == ESP_OK;
    if (!blHeld || !rstHeld || !audioHeld || rtc_gpio_get_level(irq) == LOW) return cancel();
    gpio_deep_sleep_hold_en();
    deepHold = true;
    // A new touch after this check simply causes an immediate legitimate wake.
    // DDLB=false routes that wake through existing keyboot to Launcher's home.
    esp_deep_sleep_start();
    return cancel(); // defensive only: the hardware call normally never returns
}
#endif

void powerOff() {
    neopixelWrite(RGB_LED_PIN, 0, 0, 0);
    esp_deep_sleep_start();
}

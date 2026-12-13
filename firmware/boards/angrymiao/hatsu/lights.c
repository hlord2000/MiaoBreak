// SPDX-License-Identifier: MIT
// AW20216S channels from the Hatsu board traces. Keep SPI off the key event path.
#include <zephyr/init.h>
#include <hal/nrf_power.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/sys/atomic.h>
#include <zmk/workqueue.h>
#include <zmk/battery.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/events/position_state_changed.h>
#include "effects.h"
#include "power_policy.h"

static const struct spi_dt_spec spi =
    SPI_DT_SPEC_GET(DT_NODELABEL(lights), SPI_WORD_SET(8) | SPI_TRANSFER_MSB, 0);
static const struct gpio_dt_spec enable = GPIO_DT_SPEC_GET(DT_NODELABEL(lights), en_gpios);
static const uint8_t keys[] = {
    36, 37, 38, 39, 40, 41, 42, 46, 54, 55, 56, 57, 58,
    59, 60, 64, 72, 73, 74, 75, 76, 77, 78, 82, 92, 93,
};
static const uint8_t red_channels[] = {17, 125, 161, 197};
static atomic_t fn_on;
static atomic_t charge_until;
static atomic_t mode = ATOMIC_INIT(HATSU_FN);
static atomic_t start, effect_epoch, last_active;
// Only local presses are needed. Never send extra split packets for typing.
static atomic_t strikes[26];
#define RIGHT_SIDE IS_ENABLED(CONFIG_BOARD_HATSU_RIGHT)
BUILD_ASSERT(ARRAY_SIZE(keys) == ARRAY_SIZE(fx_position[0]));
static atomic_t bar_state, transition, feedback;
static uint8_t cached[216];
static bool ready;

static int write_reg(uint8_t page, uint8_t reg, uint8_t value) {
    uint8_t data[] = {0xa0 | (page << 1), reg, value};
    struct spi_buf buf = {.buf = data, .len = sizeof(data)};
    const struct spi_buf_set tx = {.buffers = &buf, .count = 1};
    return spi_write_dt(&spi, &tx);
}

static int initialize(bool usb) {
    if (!spi_is_ready_dt(&spi) || !gpio_is_ready_dt(&enable) ||
        gpio_pin_configure_dt(&enable, GPIO_OUTPUT_ACTIVE) < 0) {
        return -ENODEV;
    }
    k_msleep(2);
    if (write_reg(0, 0x2f, 0xae)) {
        return -EIO;
    }
    k_msleep(2);
    // Keep global and key scaling unchanged. Only the USB bar uses 150.
    if (write_reg(0, 1, 96)) {
        return -EIO;
    }
    for (int i = 0; i < ARRAY_SIZE(keys); i++) {
        if (write_reg(2, keys[i], 96)) {
            return -EIO;
        }
    }
    for (int i = 0; i < ARRAY_SIZE(red_channels); i++) {
        for (int c = 0; c < 3; c++) {
            if (write_reg(2, red_channels[i] - c, usb ? 150 : 96)) {
                return -EIO;
            }
        }
    }
    memset(cached, 0, sizeof(cached));
    return write_reg(0, 0, 0xf1);
}

static int pwm(uint8_t channel, uint8_t level) {
    if (cached[channel] == level) {
        return 0;
    }
    int err = write_reg(1, channel, level);
    if (!err) {
        cached[channel] = level;
    }
    return err;
}

static void paint(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(redraw, paint);

static void schedule(void) {
    k_work_reschedule_for_queue(zmk_workqueue_lowprio_work_q(), &redraw, K_NO_WAIT);
}

static int on_key(const zmk_event_t *event) {
    const struct zmk_position_state_changed *key = as_zmk_position_state_changed(event);
    int m = atomic_get(&mode);
    if (key && key->state && key->source == ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL &&
        (m == FX_RIPPLE || m == FX_REACTIVE)) {
        int i = fx_channel(RIGHT_SIDE, key->position);
        if (i >= 0) {
            atomic_set(&strikes[i], k_uptime_get_32() | 1u);
            schedule();
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(hatsu_key_light, on_key);
ZMK_SUBSCRIPTION(hatsu_key_light, zmk_position_state_changed);

static void clear_strikes(void) {
    for (int i = 0; i < ARRAY_SIZE(strikes); ++i) {
        atomic_clear(&strikes[i]);
    }
}

static bool render_strikes(int m, uint32_t now, unsigned tick, uint8_t *levels) {
    bool pending = false;
    for (int i = 0; i < ARRAY_SIZE(strikes); ++i) {
        uint32_t stamp = atomic_get(&strikes[i]);
        if (!stamp) {
            continue;
        }
        int32_t delta = (int32_t)(now - (stamp & ~1u));
        unsigned age = delta > 0 ? (unsigned)delta / tick : 0;
        if (age >= (m == FX_REACTIVE ? 16 : 24)) {
            atomic_cas(&strikes[i], stamp, 0);
            continue;
        }
        pending = true;
        if (m == FX_REACTIVE) {
            levels[i] = fx_reactive(age);
        } else {
            for (int j = 0; j < ARRAY_SIZE(keys); ++j) {
                unsigned ring = fx_ring(RIGHT_SIDE, i, j, age);
                levels[j] = MAX(levels[j], ring);
            }
        }
    }
    return pending;
}

static void sleep_lights(void) {
    if (gpio_is_ready_dt(&enable)) {
        gpio_pin_configure_dt(&enable, GPIO_OUTPUT_INACTIVE);
    }
    ready = false;
}

static void paint(struct k_work *work) {
    static bool last_usb;
    static bool charging;
    static uint32_t last_check;
    uint32_t now = k_uptime_get_32();
    uint32_t elapsed = now - (uint32_t)atomic_get(&start);
    int current = atomic_get(&mode);
    if (current == HATSU_TEST && elapsed >= ARRAY_SIZE(keys) * 600) {
        unsigned saved = FX_STATE_MODE((uint32_t)atomic_get(&bar_state));
        atomic_cas(&mode, HATSU_TEST, fx_mode(saved) ? saved : HATSU_FN);
        current = atomic_get(&mode);
    }
    bool active = zmk_activity_get_state() == ZMK_ACTIVITY_ACTIVE;
    uint32_t status = atomic_get(&bar_state);
    // Central refreshes every 10 s while typing. A missed idle message must
    // not leave the other half lit indefinitely.
    active |= (status & FX_ACTIVE) && now - (uint32_t)atomic_get(&last_active) < 14000;
    uint32_t age = now - (uint32_t)atomic_get(&transition);
    unsigned fade = age < 640 ? 640 - age : 0;
    bool signal = (status & BAR_ENABLED) && now - (uint32_t)atomic_get(&feedback) < 3000;
    bool fn = atomic_get(&fn_on);
    int32_t remaining = (int32_t)((uint32_t)atomic_get(&charge_until) - now);
    bool display = remaining > 0 && remaining <= 3000 && hatsu_gauge_valid();
    uint32_t phase = now - (uint32_t)atomic_get(&effect_epoch);
    unsigned tick = fx_tick(status);
    bool ambient = current == HATSU_WAVE || current == FX_RAIN || current == FX_BREATHE;
    bool strikes_mode = current == FX_RIPPLE || current == FX_REACTIVE;
    uint8_t levels[ARRAY_SIZE(keys)] = {0};
    bool pending = strikes_mode && render_strikes(current, now, tick, levels);
    bool motion = ambient || current == HATSU_TEST || pending;
    bool illuminate = active && (motion || (fn && current == HATSU_FN));
    bool bar = (active || signal) && current != HATSU_DARK && current != HATSU_TEST;
    if (!bar && !illuminate && !display) {
        sleep_lights();
        return;
    }
    // Read local VBUS even on the right half, which has no USB HID interface.
    bool usb = nrf_power_usbregstatus_vbusdet_get(NRF_POWER);
    if ((!ready || usb != last_usb) && initialize(usb)) {
        sleep_lights();
        return;
    }
    last_usb = usb;
    if (bar && (!ready || now - last_check >= 5000)) {
        charging = hatsu_charging();
        last_check = now;
    }
    ready = true;
    unsigned sum = 0;
    for (int i = 0; i < ARRAY_SIZE(keys); i++) {
        uint8_t value = 0;
        if (illuminate) {
            value = ambient ? fx_ambient(current, RIGHT_SIDE, i, phase / tick) :
                    strikes_mode ? levels[i] : hatsu_level(current, fn, i, elapsed, RIGHT_SIDE);
            if (current != HATSU_TEST) {
                value = fx_scale(value, status);
            }
        }
        levels[i] = value;
        sum += value;
    }
    for (int i = 0; i < ARRAY_SIZE(keys); i++) {
        uint8_t value = budget_level(levels[i], sum, usb || current == HATSU_TEST);
        if (pwm(keys[i], value)) {
            sleep_lights();
            return;
        }
    }
    static const uint8_t colors[][3] = {{120, 0, 0}, {120, 45, 0}, {48, 120, 0}, {0, 120, 0}};
    int soc = hatsu_gauge_valid() ? zmk_battery_state_of_charge() : -1;
    int band = hatsu_charge_band(soc);
    for (int i = 0; i < ARRAY_SIZE(red_channels); i++) {
        uint8_t rgb[3];
        for (int c = 0; c < 3; c++) {
            uint8_t level = bar ? bar_pixel(status, i, c, now, charging, soc, fade) : 0;
            rgb[c] = display && band >= 0 ? colors[band][c] : level;
        }
        bar_output(rgb, usb);
        for (int c = 0; c < 3; c++) {
            // Battery checks and low-charge warnings remain legible at any setting.
            if (!display && !(soc >= 0 && soc <= 15 && !charging)) {
                rgb[c] = fx_scale(rgb[c], status);
            }
            if (pwm(red_channels[i] - c, rgb[c])) {
                sleep_lights();
                return;
            }
        }
    }
    // Schedule, never replace an immediate redraw already queued by a key event.
    if (bar || (illuminate && motion) || display) {
        uint32_t delay = current == HATSU_TEST ? 600 - elapsed % 600 :
                         ambient || pending ? tick - phase % tick :
                         ((status & BAR_ENABLED) &&
                         (fade || bar_tick(status) == 80)) ? 80 : 160;
        if (display) {
            delay = illuminate && motion ? MIN(delay, remaining) : remaining;
        }
        k_work_schedule_for_queue(zmk_workqueue_lowprio_work_q(), &redraw, K_MSEC(delay));
    }
}

void hatsu_lights_command(uint32_t command, uint32_t phase_ms) {
    if (command == HATSU_KEEP_AWAKE) {
        hatsu_power_peer_activity();
        return;
    }
    if (command & BAR_ENABLED) {
        bool restart = command & FX_RESTART;
        command &= ~FX_RESTART;
        if (command & FX_ACTIVE) {
            if (!IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)) {
                hatsu_power_peer_activity();
            }
            atomic_set(&last_active, k_uptime_get_32());
        }
        uint32_t old = atomic_set(&bar_state, command);
        unsigned next = FX_STATE_MODE(command);
        if (fx_mode(next)) {
            // Sync from the central clock at mode changes and on reconnect.
            // Leave small BLE delivery jitter out of the running animation.
            uint32_t origin = k_uptime_get_32() - phase_ms;
            int32_t drift = (int32_t)(origin - (uint32_t)atomic_get(&effect_epoch));
            if (restart || !old || drift > 80 || drift < -80) {
                atomic_set(&effect_epoch, origin);
            }
            if (restart || (atomic_get(&mode) != HATSU_TEST && atomic_get(&mode) != next)) {
                clear_strikes();
                atomic_set(&mode, next);
                atomic_clear(&charge_until);
            }
        }
        if (old == command && !restart) {
            return;
        }
        atomic_set(&fn_on, (command & BAR_FN) != 0);
        if ((old ^ command) & ~FX_ACTIVE) {
            atomic_set(&feedback, k_uptime_get_32());
        }
        if (BAR_LAYER(old) != BAR_LAYER(command)) {
            atomic_set(&transition, k_uptime_get_32());
        }
    } else if (command == 0) {
        atomic_set(&charge_until, k_uptime_get_32() + 3000);
    } else if (command <= 2) {
        atomic_set(&fn_on, command == 1);
    } else if (command == HATSU_TEST || fx_mode(command)) {
        clear_strikes();
        if (command != HATSU_TEST) {
            atomic_set(&effect_epoch, k_uptime_get_32());
        }
        atomic_set(&start, k_uptime_get_32());
        atomic_set(&mode, command);
        atomic_clear(&charge_until);
    } else {
        return;
    }
    schedule();
}

static int refresh(const zmk_event_t *event) {
#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    const struct zmk_split_peripheral_status_changed *link =
        as_zmk_split_peripheral_status_changed(event);
    if (link && link->connected) {
        // Stock never sends an extended snapshot. Forget any previous central.
        atomic_clear(&bar_state);
        atomic_set(&mode, HATSU_FN);
        clear_strikes();
    } else if (link) {
        if (atomic_get(&bar_state) & BAR_ENABLED) {
            atomic_set(&bar_state, BAR_ENABLED | BAR_LOST);
            atomic_set(&feedback, k_uptime_get_32());
        }
        atomic_clear(&fn_on);
        if (atomic_get(&mode) != HATSU_DARK) {
            atomic_set(&mode, HATSU_FN);
        }
    }
#endif
    schedule();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(hatsu_lights, refresh);
ZMK_SUBSCRIPTION(hatsu_lights, zmk_activity_state_changed);
#if !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
ZMK_SUBSCRIPTION(hatsu_lights, zmk_split_peripheral_status_changed);
#endif

static int start_dark(void) {
    sleep_lights();
    k_work_schedule_for_queue(zmk_workqueue_lowprio_work_q(), &redraw, K_SECONDS(1));
    return 0;
}
SYS_INIT(start_dark, APPLICATION, 80);

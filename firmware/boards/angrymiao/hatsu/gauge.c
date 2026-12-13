// SPDX-License-Identifier: MIT
// Read the integer SOC byte only. Never write charger, MODE or profile registers.
#define DT_DRV_COMPAT cellwise_cw2015
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/atomic.h>
#include "hatsu.h"

static const struct i2c_dt_spec bus = I2C_DT_SPEC_INST_GET(0);
static uint8_t charge;
static atomic_t valid;

bool hatsu_gauge_valid(void) { return atomic_get(&valid) != 0; }

// The charger shares the gauge bus. Do not enter host mode, adjust limits,
// or read the fault latch. A missing part must not interfere with the gauge.
bool hatsu_charging(void) {
    uint8_t part, status;
    return i2c_is_ready_dt(&bus) &&
           i2c_reg_read_byte(bus.bus, 0x6b, 0x0b, &part) == 0 &&
           (part & 0x7c) == 0x14 &&
           i2c_reg_read_byte(bus.bus, 0x6b, 0x08, &status) == 0 &&
           hatsu_charge_active(part, status);
}

static int fetch(const struct device *dev, enum sensor_channel channel) {
    if (channel != SENSOR_CHAN_ALL && channel != SENSOR_CHAN_GAUGE_STATE_OF_CHARGE) {
        return -ENOTSUP;
    }
    uint8_t value;
    int rc = i2c_reg_read_byte_dt(&bus, 0x04, &value);
    if (rc) {
        atomic_clear(&valid);
        return rc;
    }
    if (hatsu_charge_band(value) < 0) {
        atomic_clear(&valid);
        return -ERANGE;
    }
    charge = value;
    atomic_set(&valid, 1);
    return 0;
}

static int get(const struct device *dev, enum sensor_channel channel, struct sensor_value *out) {
    if (channel != SENSOR_CHAN_GAUGE_STATE_OF_CHARGE) {
        return -ENOTSUP;
    }
    *out = (struct sensor_value){.val1 = charge};
    return 0;
}

static int init(const struct device *dev) {
    return i2c_is_ready_dt(&bus) ? 0 : -ENODEV;
}

static DEVICE_API(sensor, api) = {.sample_fetch = fetch, .channel_get = get};
SENSOR_DEVICE_DT_INST_DEFINE(0, init, NULL, NULL, NULL, POST_KERNEL,
                             CONFIG_SENSOR_INIT_PRIORITY, &api);

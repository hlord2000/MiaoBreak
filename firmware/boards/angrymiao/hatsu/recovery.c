// SPDX-License-Identifier: MIT
// Use local positions so the right half can recover without its partner.
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <hal/nrf_power.h>
#include <zephyr/retention/bootmode.h>
#include <zephyr/sys/reboot.h>
#include <zmk/events/position_state_changed.h>

// Bluetooth startup can already consume more than 500 ms before scanning.
// Arm immediately before physical layouts enable the matrix at priority 90.
BUILD_ASSERT(CONFIG_APPLICATION_INIT_PRIORITY == 90);
static int64_t deadline;
static int arm_recovery(void) {
    deadline = k_uptime_get() + 500;
    return 0;
}
SYS_INIT(arm_recovery, APPLICATION, 89);

static atomic_t holding;
static void enter_loader(struct k_work *work) {
    if (atomic_get(&holding) && nrf_power_usbregstatus_vbusdet_get(NRF_POWER) &&
        bootmode_set(BOOT_MODE_TYPE_BOOTLOADER) == 0) {
        sys_reboot(SYS_REBOOT_WARM);
    }
}
static K_WORK_DELAYABLE_DEFINE(confirm_hold, enter_loader);

static int recovery(const zmk_event_t *event) {
    const struct zmk_position_state_changed *pos = as_zmk_position_state_changed(event);
    const unsigned int corner = IS_ENABLED(CONFIG_BOARD_HATSU_LEFT) ? 0 : 11;

    if (pos && pos->source == ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL && pos->position == corner) {
        if (!pos->state) {
            atomic_clear(&holding);
            k_work_cancel_delayable(&confirm_hold);
        } else if (pos->timestamp < deadline && nrf_power_usbregstatus_vbusdet_get(NRF_POWER)) {
            atomic_set(&holding, 1);
            k_work_reschedule(&confirm_hold, K_MSEC(1500));
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(hatsu_recovery, recovery);
ZMK_SUBSCRIPTION(hatsu_recovery, zmk_position_state_changed);

// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <stdbool.h>
#define HATSU_SLEEP_MS (15u * 60u * 1000u)
#define HATSU_KEEP_AWAKE 17u
#define HATSU_PWM_BUDGET 432u

static inline uint32_t sleep_remaining(uint32_t now, uint32_t last) {
    uint32_t age = now - last;
    return age < HATSU_SLEEP_MS ? HATSU_SLEEP_MS - age : 0;
}

static inline bool sleep_allowed(uint32_t remaining_ms, bool idle, bool usb, bool lights_on,
                                 bool held, bool wake_ready) {
    return !remaining_ms && idle && !usb && !lights_on && !held && wake_ready;
}

static inline uint8_t budget_level(uint8_t level, unsigned sum, bool unlimited) {
    return unlimited || sum <= HATSU_PWM_BUDGET ? level : level * HATSU_PWM_BUDGET / sum;
}

void hatsu_power_peer_activity(void);

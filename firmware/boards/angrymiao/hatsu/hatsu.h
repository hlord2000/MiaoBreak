// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

struct hatsu_fn_state {
    bool latched;
    uint64_t held;
};

static inline bool hatsu_fn_update(struct hatsu_fn_state *s, unsigned int position,
                                   bool latch, bool down) {
    if (latch) {
        if (down) {
            s->latched = !s->latched;
        }
    } else if (down) {
        s->held |= UINT64_C(1) << position;
    } else {
        s->held &= ~(UINT64_C(1) << position);
    }
    return s->latched != (s->held != 0);
}

static inline int hatsu_charge_band(uint8_t value) {
    if (value > 100) {
        return -1;
    }
    return value >= 75 ? 3 : value / 25;
}

bool hatsu_gauge_valid(void);
bool hatsu_charging(void);
void hatsu_lights_command(uint32_t command, uint32_t phase_ms);

// SGM41511 Tables 13 and 16. Only pre-charge and fast charge with good input.
static inline bool hatsu_charge_active(uint8_t part, uint8_t status) {
    const unsigned phase = (status >> 3) & 3;
    return (part & 0x7c) == 0x14 && (status & 4) && (phase == 1 || phase == 2);
}

static inline uint8_t hatsu_bar(unsigned index, unsigned color, uint32_t ms, bool charging) {
    if (index >= 4 || color == 0 || color > 2) {
        return 0;
    }
    if (charging) {
        unsigned frame = (ms / 160 + 4 - index) % 4;
        return (color == 1 ? 12 : 16) * (4 - frame);
    }
    unsigned frame = (ms / 160) % 24;
    return color == 1 ? 4 + 2 * (frame <= 12 ? frame : 24 - frame) : 0;
}

enum hatsu_mode { HATSU_FN = 3, HATSU_WAVE, HATSU_DARK, HATSU_TEST };

// Dot+L video calibration. Index by diagnostic step, not matrix position.
// Each group of eight contains six fingers then two thumbs. The last pair
// sits below the main rows. Four frames per key pitch, left to right.
#define HATSU_WAVE_MS 40u
#define HATSU_WAVE_FRAMES 68u
static const uint8_t hatsu_peak[2][26] = {
        { 0,  4,  8, 12, 16, 20, 20, 32,
          0,  4,  8, 12, 16, 20, 27, 29,
          0,  4,  8, 12, 16, 20, 24, 24,  9, 13},
        {64, 60, 56, 52, 48, 44, 48, 36,
         64, 60, 56, 52, 48, 44, 40, 38,
         64, 60, 56, 52, 48, 44, 43, 43, 56, 52},
};

static inline uint8_t hatsu_wave(bool right, unsigned channel, uint32_t ms) {
    static const uint8_t crest[] = {72, 67, 54, 36, 18, 5};
    if (channel >= 26) {
        return 0;
    }
    unsigned frame = (ms / HATSU_WAVE_MS) % HATSU_WAVE_FRAMES;
    unsigned center = hatsu_peak[right][channel];
    unsigned distance = frame > center ? frame - center : center - frame;
    if (distance > HATSU_WAVE_FRAMES / 2) {
        distance = HATSU_WAVE_FRAMES - distance;
    }
    return distance < sizeof(crest) ? crest[distance] : 0;
}

static inline uint8_t hatsu_level(unsigned mode, bool fn, unsigned channel, uint32_t ms,
                                  bool right) {
    if (mode == HATSU_DARK || channel >= 26) {
        return 0;
    }
    if (mode == HATSU_TEST) {
        return ms / 600 == channel ? 64 : 0;
    }
    if (mode == HATSU_WAVE) {
        return hatsu_wave(right, channel, ms);
    }
    return fn ? 80 : 0;
}

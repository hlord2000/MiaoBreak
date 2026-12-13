// SPDX-License-Identifier: MIT
#pragma once
#include "bar.h"

enum hatsu_effect_command {
    FX_RIPPLE = 10, FX_RAIN, FX_BREATHE, FX_REACTIVE, FX_DIM, FX_BRIGHTEN, FX_RESET
};

// The low 16 bits of the saved word hold one color index per host.
// Bits 16..25 hold mode, attenuation, speed and palette. Store no input history.
#define FX_RESTART (1u << 27)
#define FX_ACTIVE (1u << 28)
#define FX_DEFAULT ((uint32_t)HATSU_FN << 16)
#define FX_MODE(p) (((p) >> 16) & 15u)
#define FX_DIMNESS(p) (((p) >> 20) & 3u)
#define FX_SPEED(p) (((p) >> 22) & 3u)
#define FX_PALETTE(p) (((p) >> 24) & 3u)
#define FX_TINT(p, slot) (((p) >> ((slot) * 4)) & 15u)
#define FX_STATE_MODE(s) (((s) >> 21) & 15u)
#define FX_STATE_DIM(s) (((s) >> 25) & 3u)

static inline bool fx_mode(unsigned m) {
    return (m >= HATSU_FN && m <= HATSU_DARK) || (m >= FX_RIPPLE && m <= FX_REACTIVE);
}

static inline bool fx_valid(uint32_t p) {
    if ((p >> 26) || !fx_mode(FX_MODE(p)) || FX_SPEED(p) > 2 || FX_PALETTE(p) > 2) {
        return false;
    }
    for (unsigned i = 0; i < 4; ++i) {
        if (FX_TINT(p, i) > 8) {
            return false;
        }
    }
    return true;
}

static inline uint32_t fx_change(uint32_t p, unsigned cmd, unsigned slot) {
    if (fx_mode(cmd)) {
        return (p & ~(15u << 16)) | (cmd << 16);
    }
    switch (cmd) {
    case BAR_PALETTE_NEXT:
        return (p & 0x00ff0000u) | (((FX_PALETTE(p) + 1) % 3) << 24);
    case BAR_SPEED_NEXT:
        return (p & ~(3u << 22)) | (((FX_SPEED(p) + 1) % 3) << 22);
    case BAR_TINT_NEXT:
        if (slot < 4) {
            unsigned shift = slot * 4;
            return (p & ~(15u << shift)) | (((FX_TINT(p, slot) + 1) % 9) << shift);
        }
        return p;
    case FX_DIM:
        return FX_DIMNESS(p) < 3 ? p + (1u << 20) : p;
    case FX_BRIGHTEN:
        return FX_DIMNESS(p) ? p - (1u << 20) : p;
    case FX_RESET:
        return FX_DEFAULT;
    default:
        return p;
    }
}

static inline uint32_t fx_status(uint32_t p, unsigned slot) {
    return BAR_ENABLED | slot | (FX_PALETTE(p) << 4) | (FX_SPEED(p) << 6) |
           (FX_TINT(p, slot) << 17) | (FX_MODE(p) << 21) | (FX_DIMNESS(p) << 25);
}

static inline uint8_t fx_scale(unsigned value, uint32_t status) {
    return (value * (4 - FX_STATE_DIM(status)) + 2) / 4;
}

// Index is the raw diagnostic channel. Values are global ZMK positions.
// Right-side thumb routing differs from the left. No dependency on key bindings.
static const uint8_t fx_position[2][26] = {
    {0,1,2,3,4,5,40,49, 12,13,14,15,16,17,48,45, 24,25,26,27,28,29,44,41,36,37},
    {11,10,9,8,7,6,43,50, 23,22,21,20,19,18,51,46, 35,34,33,32,31,30,47,42,39,38}
};

static inline int fx_channel(bool right, unsigned position) {
    for (int i = 0; i < 26; ++i) {
        if (fx_position[right][i] == position) {
            return i;
        }
    }
    return -1;
}

// Quarter-pitch coordinates from the Dot+L scan. Mirror the horizontal axis
// on the right to measure distance from the outside edge of either half.
static inline unsigned fx_x(bool right, unsigned i) {
    return right ? 64 - hatsu_peak[1][i] : hatsu_peak[0][i];
}
static inline unsigned fx_y(unsigned i) {
    static const uint8_t y[] = {0,0,0,0,0,0,13,18, 4,4,4,4,4,4,21,15,
                                8,8,8,8,8,8,18,13,12,12};
    return y[i];
}

static inline unsigned fx_tick(uint32_t status) {
    static const uint8_t ticks[] = {40, 20, 60};
    return ticks[BAR_SPEED(status)];
}

static inline unsigned fx_diff(unsigned a, unsigned b) {
    return a > b ? a - b : b - a;
}

// One expanding ring per recent press. Combine by maximum, never additive
// current. Octagonal distance avoids floating point on the LED work queue.
static inline unsigned fx_ring(bool right, unsigned from, unsigned to, unsigned age) {
    if (age >= 24) {
        return 0;
    }
    unsigned dx = fx_diff(fx_x(right, from), fx_x(right, to));
    unsigned dy = fx_diff(fx_y(from), fx_y(to));
    unsigned radius = dx > dy ? dx + dy / 2 : dy + dx / 2;
    unsigned delta = fx_diff(age * 2, radius);
    return delta < 5 ? (5 - delta) * (24 - age) * 3 / 5 : 0;
}

static inline uint8_t fx_ambient(unsigned m, bool right, unsigned i, uint32_t frame) {
    if (m == FX_BREATHE) {
        unsigned t = fx_diff(frame % 96, 48);
        unsigned u = 48 - t;
        return 4 + (u * u * (144 - 2 * u) * 44) / (48 * 48 * 48);
    }
    if (m == FX_RAIN) {
        unsigned column = (fx_x(right, i) + 2) / 4;
        unsigned offset = (column * 17 + column * column * 3 + (right ? 11 : 0)) % 37;
        unsigned tail = (frame + offset + 37 - fx_y(i)) % 37;
        return tail < 9 ? (9 - tail) * 8 : 0;
    }
    return hatsu_wave(right, i, (frame % HATSU_WAVE_FRAMES) * HATSU_WAVE_MS);
}

static inline uint8_t fx_reactive(unsigned age) {
    unsigned remaining = age < 16 ? 16 - age : 0;
    return remaining + remaining * remaining * 56 / 256;
}

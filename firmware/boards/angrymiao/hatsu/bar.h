// SPDX-License-Identifier: MIT
#pragma once
#include "hatsu.h"

// A complete snapshot fits in the global indicator behavior's 32-bit parameter.
// Zero means the shared peripheral is paired to Stock.
#define BAR_ENABLED (1u << 16)
#define BAR_CAPS (1u << 12)
#define BAR_STUDIO (1u << 13)
#define BAR_LOST (1u << 14)
#define BAR_FN (1u << 15)
#define BAR_LAYER(s) (((s) >> 8) & 3u)
#define BAR_PALETTE(s) ((((s) >> 4) & 3u) % 3u)
#define BAR_SPEED(s) ((((s) >> 6) & 3u) % 3u)
#define BAR_HOST(s) ((s) & 3u)
#define BAR_PALETTE_NEXT 7
#define BAR_SPEED_NEXT 8
#define BAR_TINT_NEXT 9
#define BAR_TINT(s) ((((s) >> 17) & 15u) % 9u)

// Customize RGB triples here (0..120). Columns are USB, BT1, BT2, BT3.
static const uint8_t palettes[3][4][3] = {
    {{0, 96, 26}, {0, 54, 120}, {0, 112, 88}, {118, 30, 64}}, // Jade
    {{100, 42, 8}, {119, 12, 50}, {108, 72, 6}, {74, 25, 120}}, // Sunset
    {{56, 83, 108}, {0, 112, 120}, {70, 55, 118}, {42, 108, 44}}, // Glacier
};
static const uint8_t tints[8][3] = {
    {120, 18, 16}, {120, 58, 6}, {110, 100, 6}, {12, 110, 26},
    {0, 104, 106}, {8, 36, 120}, {110, 20, 112}, {96, 96, 96}
};
static const uint8_t layers[4][3] = {
    {22, 96, 54}, {8, 72, 120}, {120, 68, 8}, {112, 16, 88}
};

// Apply one gain to the whole RGB triplet so mixed colors keep their hue.
// On USB, lift the quiet pulse while keeping bright signals below full PWM.
static inline void bar_output(uint8_t rgb[3], bool usb) {
    if (!usb) {
        return;
    }
    unsigned peak = rgb[0] > rgb[1] ? rgb[0] : rgb[1];
    peak = peak > rgb[2] ? peak : rgb[2];
    if (!peak) {
        return;
    }
    unsigned target = peak <= 28 ? peak * 7 : 196 + (peak - 28) * 44 / 92;
    if (target > 240) {
        target = 240;
    }
    for (int c = 0; c < 3; c++) {
        rgb[c] = (rgb[c] * target + peak / 2) / peak;
    }
}

// Keep warning cadence independent of decorative animation speed.
static inline unsigned bar_tick(uint32_t s) {
    static const unsigned ticks[] = {160, 80, 240};
    return ticks[BAR_SPEED(s)];
}

static inline uint8_t bar_pixel(uint32_t s, unsigned i, unsigned c, uint32_t now,
                                bool charging, int soc, unsigned fade) {
    if (i >= 4 || c >= 3) {
        return 0;
    }
    if (!(s & BAR_ENABLED)) {
        return hatsu_bar(i, c, now, charging);
    }
    unsigned frame = now / bar_tick(s);
    unsigned phase = frame % 24;
    unsigned pulse = 4 + 2 * (phase <= 12 ? phase : 24 - phase);
    // One short red pulse every 12 seconds when this half is running low.
    if (!charging && soc >= 0 && soc <= 15 && now % 12000 < 960) {
        unsigned t = now % 12000;
        return c == 0 ? (480 - (t > 480 ? t - 480 : 480 - t)) / 4 : 0;
    }
    if (s & BAR_LOST) {
        return c == 0 ? pulse * 2 : c == 1 ? pulse / 2 : 0;
    }
    if ((s & BAR_CAPS) && i == 0) {
        return 46;
    }
    if (s & BAR_STUDIO) {
        return c == 0 ? pulse + 8 : c == 2 ? pulse * 2 + 12 : 0;
    }
    unsigned tint = BAR_TINT(s);
    unsigned rgb = tint ? tints[tint - 1][c] : palettes[BAR_PALETTE(s)][BAR_HOST(s)][c];
    unsigned value = charging ? hatsu_bar(i, c, frame * 160u, true) : rgb * pulse / 96;
    if (fade && fade <= 640) {
        value = (value * (640 - fade) + layers[BAR_LAYER(s)][c] * fade) / 640;
    }
    return value;
}

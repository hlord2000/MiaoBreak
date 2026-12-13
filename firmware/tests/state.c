// SPDX-License-Identifier: MIT
#include <assert.h>
#include "effects.h"
#include "power_policy.h"

static void check_power(void) {
    const uint32_t start = UINT32_MAX - 1234;
    assert(HATSU_SLEEP_MS == 900000);
    assert(sleep_remaining(start, start) == HATSU_SLEEP_MS);
    assert(sleep_remaining(start + 899999, start) == 1);
    assert(!sleep_remaining(start + 900000, start));
    assert(!sleep_remaining(start + 900001, start));
    assert(sleep_remaining(start + 900000, start + 899999) == 899999);
    for (unsigned mask = 0; mask < 64; mask++) {
        bool ok = sleep_allowed(mask & 1, mask & 2, mask & 4, mask & 8, mask & 16, mask & 32);
        assert(ok == (mask == (2 | 32)));
    }
    assert(!budget_level(0, 0, false));
    for (unsigned n = 1; n <= 26; n++) {
        for (unsigned v = 0; v <= 255; v++) {
            unsigned total = n * v;
            unsigned capped = budget_level(v, total, false);
            assert(budget_level(v, total, true) == v);
            assert(capped <= v && capped * n <= HATSU_PWM_BUDGET);
            assert(total > HATSU_PWM_BUDGET || capped == v);
        }
    }
}

static void check_bar(void) {
    unsigned previous = 0;
    for (unsigned v = 0; v <= 255; ++v) {
        uint8_t rgb[] = {v / 2, v, 0};
        bar_output(rgb, false);
        assert(rgb[0] == v / 2 && rgb[1] == v && rgb[2] == 0);
        bar_output(rgb, true);
        assert(rgb[1] >= previous && rgb[1] <= 240 && rgb[2] == 0);
        if (v <= 28) {
            assert(rgb[1] == v * 7);
        }
        if (v == 120) {
            assert(rgb[0] == 120 && rgb[1] == 240);
        }
        previous = rgb[1];
    }
    const unsigned on = BAR_ENABLED;
    assert(bar_tick(on) == 160 && bar_tick(on | 64) == 80 && bar_tick(on | 128) == 240);
    for (unsigned t = 1; t <= 8; ++t) {
        for (unsigned c = 0; c < 3; ++c) {
            unsigned s = on | (t << 17) | BAR_FN | 3;
            assert(bar_pixel(s, 1, c, 1920, false, 50, 0) == tints[t - 1][c] * 28 / 96);
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned c = 0; c < 3; ++c) {
            for (unsigned t = 0; t < 4000; t += 80) {
                for (unsigned charging = 0; charging < 2; ++charging) {
                    assert(bar_pixel(0, i, c, t, charging, 5, 640) == hatsu_bar(i, c, t, charging));
                }
            }
            assert(bar_pixel(on | BAR_CAPS, i, c, 480, false, 15, 0) == (c ? 0 : 120));
            assert(bar_pixel(on, i, c, 480, true, 5, 0) == hatsu_bar(i, c, 480, true));
            assert(bar_pixel(on, i, c, 480, false, -1, 0) == bar_pixel(on, i, c, 480, false, 16, 0));
            assert(bar_pixel(on, i, c, 1440, false, 0, 0) == bar_pixel(on, i, c, 1440, false, 80, 0));
            for (unsigned layer = 0; layer < 4; ++layer) {
                assert(bar_pixel(on | (layer << 8), i, c, 0, false, 90, 640) == layers[layer][c]);
            }
        }
    }
    assert(bar_pixel(on | BAR_LOST, 1, 0, 0, false, 60, 0) >
           bar_pixel(on | BAR_LOST, 1, 1, 0, false, 60, 0));
    assert(bar_pixel(on | BAR_STUDIO, 2, 2, 0, false, 60, 0) >
           bar_pixel(on | BAR_STUDIO, 2, 0, 0, false, 60, 0));
    for (unsigned c = 0; c < 3; ++c) {
        assert(bar_pixel(on | BAR_CAPS | BAR_STUDIO, 0, c, 0, false, 50, 0) == 46);
    }
    for (unsigned p = 0; p < 3; ++p) {
        unsigned colors[4] = {0};
        for (unsigned h = 0; h < 4; ++h) {
            unsigned s = on | (p << 4) | h;
            for (unsigned c = 0; c < 3; ++c) {
                colors[h] = colors[h] * 256 + bar_pixel(s, 1, c, 1920, false, 80, 0);
            }
            for (unsigned j = 0; j < h; ++j) {
                assert(colors[h] != colors[j]);
            }
        }
    }
}

static void check_engine(void) {
    uint64_t seen = 0;
    for (unsigned side = 0; side < 2; ++side) {
        for (int key = 0; key < 26; ++key) {
            unsigned pos = fx_position[side][key];
            assert(pos < 52 && !(seen & (UINT64_C(1) << pos)));
            seen |= UINT64_C(1) << pos;
            assert(fx_channel(side, pos) == key && fx_channel(!side, pos) == -1);
            assert(fx_ring(side, key, key, 0) == 72);
            assert(fx_ring(side, key, key, 24) == 0);
            unsigned drops = 0;
            for (unsigned frame = 0; frame < 192; ++frame) {
                unsigned rain = fx_ambient(FX_RAIN, side, key, frame);
                if (frame < 37 && rain == 72) {
                    ++drops;
                }
                assert(rain <= 72 && rain == fx_ambient(FX_RAIN, side, key, frame + 37));
                unsigned breath = fx_ambient(FX_BREATHE, side, key, frame);
                assert(breath >= 4 && breath <= 48);
                assert(breath == fx_ambient(FX_BREATHE, !side, 0, frame + 96));
                assert(fx_ambient(HATSU_WAVE, side, key, frame) ==
                       hatsu_wave(side, key, frame * HATSU_WAVE_MS));
            }
            assert(drops == 1);
        }
        for (int row = 0; row < 3; ++row) {
            assert(fx_ambient(FX_RAIN, side, row * 8, 37 - (side ? 11 : 0) + row * 4) == 72);
        }
        assert(fx_ring(side, 0, 1, 2) > fx_ring(side, 0, 1, 0));
        assert(fx_ring(side, 0, 2, 4) > fx_ring(side, 0, 2, 2));
        assert(fx_channel(side, 52) == -1);
    }
    assert(seen == (UINT64_C(1) << 52) - 1);
    assert(fx_channel(false, 13) == 9 && fx_channel(true, 19) == 12); // A and J
    assert(fx_channel(false, 48) == 14 && fx_channel(true, 51) == 14); // Dot
    assert(fx_reactive(0) == 72 && fx_reactive(16) == 0);
    for (unsigned i = 1; i <= 16; ++i) {
        assert(fx_reactive(i) < fx_reactive(i - 1));
    }
    assert(fx_valid(FX_DEFAULT) && !fx_valid(0) && !fx_valid(UINT32_MAX));
    assert(!fx_valid(FX_DEFAULT | 9) && !fx_valid(FX_DEFAULT | (3u << 22)));
    uint32_t p = fx_change(FX_DEFAULT, FX_RIPPLE, 0);
    assert(fx_change(p, HATSU_TEST, 0) == p);
    for (unsigned slot = 0; slot < 4; ++slot) {
        for (unsigned i = 0; i <= slot; ++i) {
            p = fx_change(p, BAR_TINT_NEXT, slot);
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        uint32_t s = fx_status(p, i);
        assert(fx_valid(p) && BAR_TINT(s) == i + 1 && BAR_HOST(s) == i);
        assert(FX_STATE_MODE(s) == FX_RIPPLE && (s & BAR_ENABLED));
        assert(fx_scale(80, s) == 80 - 20 * i);
        p = fx_change(p, FX_DIM, i);
    }
    assert(FX_DIMNESS(p) == 3);
    p = fx_change(p, BAR_PALETTE_NEXT, 0);
    assert((p & 0xffff) == 0 && FX_PALETTE(p) == 1 && FX_MODE(p) == FX_RIPPLE);
    const unsigned ticks[] = {40, 20, 60, 40};
    for (int i = 0; i < 4; ++i) {
        assert(fx_tick(fx_status(p, 0)) == ticks[i]);
        p = fx_change(fx_change(p, BAR_SPEED_NEXT, 0), FX_BRIGHTEN, 0);
    }
    assert(FX_DIMNESS(p) == 0 && fx_change(p, FX_RESET, 1) == FX_DEFAULT);
}

int main(void) {
    check_power();
    check_bar();
    check_engine();
    struct hatsu_fn_state s = {0};
    for (unsigned int first = 24; first <= 35; first += 11) {
        unsigned int second = 59 - first;
        for (int lock = 0; lock <= 1; lock++) {
            s = (struct hatsu_fn_state){.latched = lock};
            assert(hatsu_fn_update(&s, first, false, true) == !lock);
            assert(hatsu_fn_update(&s, second, false, true) == !lock);
            assert(hatsu_fn_update(&s, first, false, false) == !lock);
            assert(hatsu_fn_update(&s, second, false, false) == lock);
            assert(hatsu_fn_update(&s, 37, true, true) == !lock);
            assert(hatsu_fn_update(&s, 37, true, false) == !lock);
            assert(hatsu_fn_update(&s, first, false, true) == lock);
            assert(hatsu_fn_update(&s, 37, true, true) == !lock);
            assert(hatsu_fn_update(&s, 37, true, false) == !lock);
            assert(hatsu_fn_update(&s, first, false, false) == lock);
        }
    }
    for (int i = 0; i < 256; i++) {
        int expected = i > 100 ? -1 : (i >= 25) + (i >= 50) + (i >= 75);
        assert(hatsu_charge_band(i) == expected);
    }
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned key = 0; key < 26; ++key) {
            assert(hatsu_level(HATSU_FN, false, key, 0, side) == 0);
            assert(hatsu_level(HATSU_FN, true, key, 0, side) == 80);
            assert(hatsu_level(HATSU_DARK, true, key, 0, side) == 0);
            for (unsigned frame = 0; frame <= 26; ++frame) {
                assert(hatsu_level(HATSU_TEST, false, key, frame * 600, side) ==
                       (key == frame ? 64 : 0));
            }
            unsigned peaks = 0;
            for (unsigned frame = 0; frame < HATSU_WAVE_FRAMES; ++frame) {
                unsigned ms = frame * HATSU_WAVE_MS;
                unsigned level = hatsu_level(HATSU_WAVE, false, key, ms, side);
                assert(level <= 72);
                peaks += level == 72;
                assert(level == hatsu_wave(side, key, ms + HATSU_WAVE_FRAMES * HATSU_WAVE_MS));
                if (key < 24 && key % 8 < 6) {
                    assert(level == hatsu_wave(side, key % 8, ms));
                    assert((level == 72) == (frame == (side ? 64 - 4 * (key % 8) : 4 * (key % 8))));
                }
            }
            assert(peaks == 1);
        }
        assert(hatsu_level(HATSU_WAVE, false, 26, 0, side) == 0);
        const unsigned thumb[] = {6, 7, 14, 15, 22, 23};
        const unsigned when[2][6] = {{20, 32, 27, 29, 24, 24}, {48, 36, 40, 38, 43, 43}};
        for (unsigned i = 0; i < 6; ++i) {
            assert(hatsu_wave(side, thumb[i], when[side][i] * HATSU_WAVE_MS) == 72);
        }
    }
    for (int status = 0; status < 256; status++) {
        int bits = status & 0x1c;
        assert(hatsu_charge_active(0x15, status) == (bits == 0x0c || bits == 0x14));
        assert(!hatsu_charge_active(0xff, status));
    }
    for (int i = 0; i < 4; i++) {
        assert(hatsu_bar(i, 2, i * 160, true) == 64);
        assert(hatsu_bar(i, 2, i * 160, false) == 0);
        assert(hatsu_bar(i, 1, 0, false) == hatsu_bar(i, 1, 3840, false));
    }
    return 0;
}

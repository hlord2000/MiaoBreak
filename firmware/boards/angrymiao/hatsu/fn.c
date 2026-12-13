// SPDX-License-Identifier: MIT
#define DT_DRV_COMPAT angrymiao_hatsu_fn
#include <zephyr/sys/util.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>
#include "hatsu.h"

// Both momentary keys share one inversion. Releasing either while the other
// remains down must not drop Fn. Latching during a hold changes the return layer.
static struct hatsu_fn_state state;

static int update(struct zmk_behavior_binding *binding,
                  struct zmk_behavior_binding_event event, bool pressed) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const bool *latch = dev->config;
    if (event.position >= 52) {
        return -EINVAL;
    }
    if (hatsu_fn_update(&state, event.position, *latch, pressed)) {
        return zmk_keymap_layer_activate(1, false);
    }
    return zmk_keymap_layer_deactivate(1, false);
}

static int press(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) {
    return update(b, e, true);
}

static int release(struct zmk_behavior_binding *b, struct zmk_behavior_binding_event e) {
    return update(b, e, false);
}

static const struct behavior_driver_api api = {
    .binding_pressed = press, .binding_released = release,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

#define FN_DEVICE(n)                                                                           \
    static const bool latch_##n = DT_INST_PROP(n, latch);                                      \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &latch_##n, POST_KERNEL,                      \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);

DT_INST_FOREACH_STATUS_OKAY(FN_DEVICE)

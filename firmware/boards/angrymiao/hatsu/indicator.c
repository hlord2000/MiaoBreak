// SPDX-License-Identifier: MIT
// Global behavior. The receiver relays commands without touching LED hardware.
#define DT_DRV_COMPAT angrymiao_hatsu_indicator
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/events/layer_state_changed.h>
#include "effects.h"

#if IS_ENABLED(CONFIG_ZMK_HID_INDICATORS) && IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zephyr/init.h>
#include <zmk/activity.h>
#include <zmk/endpoints.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/hid_indicators_changed.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/hid_indicators.h>
#include <zmk/keymap.h>
#include <zmk/split/central.h>
#include <zmk/split/transport/central.h>
#include <zmk/studio/core.h>
#include <zmk/workqueue.h>

#include <zephyr/settings/settings.h>

// The active central owns preferences. Batch repeated taps into a single write.
static atomic_t preferences = ATOMIC_INIT(FX_DEFAULT);
static atomic_t epoch, restart_effect;

static int load_light(const char *key, size_t len, settings_read_cb read_cb, void *arg) {
    if (strcmp(key, "v1") != 0) {
        return -ENOENT;
    }
    uint32_t word;
    if (len == sizeof(word) && read_cb(arg, &word, sizeof(word)) == sizeof(word) &&
        fx_valid(word)) {
        atomic_set(&preferences, word);
    }
    return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(hatsu_light, "hatsu_light", NULL, load_light, NULL, NULL);

static void save_light(struct k_work *work) {
    uint32_t word = atomic_get(&preferences);
    settings_save_one("hatsu_light/v1", &word, sizeof(word));
}
static K_WORK_DELAYABLE_DEFINE(save_preferences, save_light);

static unsigned host_slot(struct zmk_endpoint_instance out) {
    return out.transport == ZMK_TRANSPORT_BLE ? (out.ble.profile_index + 1) & 3u : 0;
}
static void publish(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(sync_bar, publish);

static void queue_status(void) {
    k_work_reschedule_for_queue(zmk_workqueue_lowprio_work_q(), &sync_bar, K_MSEC(12));
}

// The BLE transport exposes its connected slots, including both XIAO satellites.
// Send only state changes and occasional full snapshots to heal dropped updates.
static void publish(struct k_work *work) {
    static uint32_t previous, last_send;
    static int prior_count = -1;
    static bool retry;
    uint8_t sources[ZMK_SPLIT_CENTRAL_PERIPHERAL_COUNT];
    int count = 0;
    STRUCT_SECTION_FOREACH(zmk_split_transport_central, t) {
        if (t->api->get_available_source_ids) {
            count = t->api->get_available_source_ids(sources);
            break; // These boards enable only the BLE split transport.
        }
    }
    struct zmk_endpoint_instance out = zmk_endpoint_get_selected();
    uint32_t state = fx_status(atomic_get(&preferences), host_slot(out)) |
                     ((zmk_keymap_highest_layer_active() & 3u) << 8);
    if (out.transport == ZMK_TRANSPORT_NONE || count != ARRAY_SIZE(sources)) {
        state |= BAR_LOST;
    }
    if (zmk_hid_indicators_get_current_profile() & BIT(1)) {
        state |= BAR_CAPS;
    }
    if (zmk_studio_core_get_lock_state() == ZMK_STUDIO_CORE_LOCK_STATE_UNLOCKED) {
        state |= BAR_STUDIO;
    }
    if (zmk_keymap_layer_active(1)) {
        state |= BAR_FN;
    }
    uint32_t now = k_uptime_get_32();
    bool active = zmk_activity_get_state() == ZMK_ACTIVITY_ACTIVE;
    if (active) {
        state |= FX_ACTIVE;
    }
    bool restart = atomic_clear(&restart_effect);
    if (restart || state != previous || count != prior_count || retry ||
        (active && now - last_send >= 10000)) {
        struct zmk_behavior_binding binding = {
            .behavior_dev = DEVICE_DT_NAME(DT_DRV_INST(0)), .param1 = state | (restart ? FX_RESTART : 0),
            .param2 = now - (uint32_t)atomic_get(&epoch),
        };
        struct zmk_behavior_binding_event event = {.timestamp = k_uptime_get(), .source = UINT8_MAX};
        for (int i = 0; i < count; i++) {
            zmk_split_central_invoke_behavior(sources[i], &binding, event, true);
        }
#if !IS_ENABLED(CONFIG_SHIELD_HATSU_RECEIVER)
        hatsu_lights_command(binding.param1, binding.param2);
#endif
        retry = count > prior_count && count > 0;
        prior_count = count;
        previous = state;
        last_send = now;
    }
    k_work_schedule_for_queue(zmk_workqueue_lowprio_work_q(), &sync_bar, K_SECONDS(1));
}

static int start_status(void) {
    k_work_schedule_for_queue(zmk_workqueue_lowprio_work_q(), &sync_bar, K_SECONDS(1));
    return 0;
}
SYS_INIT(start_status, APPLICATION, 99);

static int bar_event(const zmk_event_t *event) {
    queue_status();
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(hatsu_status, bar_event);
ZMK_SUBSCRIPTION(hatsu_status, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(hatsu_status, zmk_endpoint_changed);
ZMK_SUBSCRIPTION(hatsu_status, zmk_hid_indicators_changed);
ZMK_SUBSCRIPTION(hatsu_status, zmk_studio_core_lock_state_changed);
ZMK_SUBSCRIPTION(hatsu_status, zmk_activity_state_changed);
#endif

static int press(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
#if IS_ENABLED(CONFIG_ZMK_HID_INDICATORS) && IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    unsigned cmd = binding->param1;
    if (fx_mode(cmd) || (cmd >= BAR_PALETTE_NEXT && cmd <= FX_RESET)) {
        struct zmk_endpoint_instance out = zmk_endpoint_get_selected();
        unsigned slot = out.transport == ZMK_TRANSPORT_NONE ? 4 : host_slot(out);
        uint32_t old, next;
        do {
            old = atomic_get(&preferences);
            next = fx_change(old, cmd, slot);
        } while (!atomic_cas(&preferences, old, next));
        if (fx_mode(cmd) || cmd == BAR_SPEED_NEXT || cmd == FX_RESET) {
            atomic_set(&epoch, k_uptime_get_32());
            atomic_set(&restart_effect, 1);
        }
        if (next != old) {
            k_work_reschedule(&save_preferences, K_SECONDS(2));
        }
        queue_status();
        return ZMK_BEHAVIOR_OPAQUE;
    }
#endif
#if !IS_ENABLED(CONFIG_SHIELD_HATSU_RECEIVER)
    hatsu_lights_command(binding->param1, binding->param2);
#endif
    return ZMK_BEHAVIOR_OPAQUE;
}

static int release(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
static const struct behavior_parameter_value_metadata commands[] = {
    {.display_name = "Battery", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 0},
    {.display_name = "Fn lighting", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 3},
    {.display_name = "Wave", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 4},
    {.display_name = "Lights off", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 5},
    {.display_name = "Channel test", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 6},
#if IS_ENABLED(CONFIG_ZMK_HID_INDICATORS)
    {.display_name = "Next palette", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 7},
    {.display_name = "Next lighting speed", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 8},
    {.display_name = "Next host color", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 9},
    {.display_name = "Ripple", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 10},
    {.display_name = "Rain", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 11},
    {.display_name = "Breathing", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 12},
    {.display_name = "Reactive", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 13},
    {.display_name = "Dimmer", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 14},
    {.display_name = "Brighter", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 15},
    {.display_name = "Reset lighting", .type = BEHAVIOR_PARAMETER_VALUE_TYPE_VALUE, .value = 16},
#endif
};
static const struct behavior_parameter_metadata_set command_set = {
    .param1_values = commands, .param1_values_len = ARRAY_SIZE(commands),
};
static const struct behavior_parameter_metadata metadata = {.sets = &command_set, .sets_len = 1};
#endif

static const struct behavior_driver_api api = {
    .binding_pressed = press, .binding_released = release, .locality = BEHAVIOR_LOCALITY_GLOBAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .parameter_metadata = &metadata,
#endif
};
BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
                        &api);

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL) && !IS_ENABLED(CONFIG_ZMK_HID_INDICATORS)
// Stock has no lighting snapshots. Relay activity at most once per ten seconds.
#include <zmk/events/position_state_changed.h>
#include "power_policy.h"
static void send_activity(struct k_work *work) {
    const struct zmk_behavior_binding binding = {
        .behavior_dev = DEVICE_DT_NAME(DT_DRV_INST(0)), .param1 = HATSU_KEEP_AWAKE,
    };
    zmk_behavior_invoke_binding(&binding, (struct zmk_behavior_binding_event){
        .timestamp = k_uptime_get(), .source = UINT8_MAX}, true);
}
static K_WORK_DEFINE(activity_message, send_activity);
static int relay_activity(const zmk_event_t *event) {
    static int64_t next;
    int64_t now = k_uptime_get();
    if (now >= next) {
        next = now + 10000;
        k_work_submit(&activity_message);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(hatsu_relay, relay_activity);
ZMK_SUBSCRIPTION(hatsu_relay, zmk_position_state_changed);

static int refresh(const zmk_event_t *event) {
    const struct zmk_layer_state_changed *layer = as_zmk_layer_state_changed(event);
    if (layer && layer->layer == 1) {
        const struct zmk_behavior_binding binding = {
            .behavior_dev = DEVICE_DT_NAME(DT_DRV_INST(0)), .param1 = layer->state ? 1 : 2,
        };
        zmk_behavior_invoke_binding(&binding, (struct zmk_behavior_binding_event){
            .timestamp = layer->timestamp, .source = UINT8_MAX}, true);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(hatsu_layer_light, refresh);
ZMK_SUBSCRIPTION(hatsu_layer_light, zmk_layer_state_changed);
#endif

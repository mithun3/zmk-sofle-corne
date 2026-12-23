#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/split/central.h>
#include <zmk/workqueue.h>

#include "typing_speed_activity.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

static atomic_t last_press_ms;

static void relay_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(relay_work, relay_work_handler);

static int send_display_state(enum typing_speed_state state) {
    struct zmk_behavior_binding binding = {
        .behavior_dev = DEVICE_DT_NAME(DT_NODELABEL(tspeed)),
        .param1 = state,
    };
    struct zmk_behavior_binding_event event = {
        .position = 0,
        .timestamp = k_uptime_get(),
        .source = 0,
    };

    return zmk_split_central_invoke_behavior(0, &binding, event, true);
}

static void schedule_relay(k_timeout_t delay) {
    // Preserve an earlier check: another press can only extend the quiet deadline.
    int err = k_work_schedule_for_queue(zmk_workqueue_lowprio_work_q(), &relay_work, delay);
    if (err < 0) {
        LOG_ERR("Failed to schedule typing-speed relay (err %d)", err);
    }
}

static void relay_work_handler(struct k_work *work) {
    ARG_UNUSED(work);
    static struct typing_speed_activity activity;
    uint32_t pressed_ms = atomic_get(&last_press_ms);
    bool send = typing_speed_activity_update(&activity, pressed_ms, k_uptime_get_32(),
                                             CONFIG_ZMK_SOFLE_TYPING_SPEED_REFRESH_MS);

    if (activity.next_check_ms) {
        schedule_relay(K_MSEC(activity.next_check_ms));
    }
    if (send) {
        int err = send_display_state(activity.state);
        if (err) {
            LOG_WRN("Failed to relay typing-speed display state (err %d)", err);
        }
    }
}

static int keycode_state_changed_listener(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *event = as_zmk_keycode_state_changed(eh);
    if (event == NULL) {
        return -ENOTSUP;
    }
    if (event->state) {
        atomic_set(&last_press_ms, k_uptime_get_32());
        schedule_relay(K_NO_WAIT);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(typing_speed_keycode, keycode_state_changed_listener);
ZMK_SUBSCRIPTION(typing_speed_keycode, zmk_keycode_state_changed);

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include <zmk/behavior.h>
#include <zmk/events/wpm_state_changed.h>
#include <zmk/event_manager.h>
#include <zmk/split/central.h>
#include <zmk/workqueue.h>

#include "typing_speed_classifier.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

static atomic_t display_state = ATOMIC_INIT(TYPING_SPEED_STOPPED);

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

static void relay_work_handler(struct k_work *work) {
    ARG_UNUSED(work);
    enum typing_speed_state state = atomic_get(&display_state);
    int err = send_display_state(state);
    if (err) {
        LOG_WRN("Failed to relay typing-speed display state (err %d)", err);
    }

    if (atomic_get(&display_state) == TYPING_SPEED_MEDIUM) {
        err = k_work_schedule_for_queue(zmk_workqueue_lowprio_work_q(), &relay_work,
                                        K_MSEC(CONFIG_ZMK_SOFLE_TYPING_SPEED_REFRESH_MS));
        if (err < 0) {
            LOG_ERR("Failed to schedule typing-speed refresh (err %d)", err);
        }
    }
}

static int wpm_state_changed_listener(const zmk_event_t *eh) {
    const struct zmk_wpm_state_changed *event = as_zmk_wpm_state_changed(eh);
    if (event == NULL) {
        return -ENOTSUP;
    }
    if (event->state < 0) {
        LOG_ERR("Rejected invalid WPM value %d", event->state);
        return -ERANGE;
    }

    enum typing_speed_state next_state =
        event->state > 0 ? TYPING_SPEED_MEDIUM : TYPING_SPEED_STOPPED;
    if (next_state == atomic_set(&display_state, next_state)) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    int err = k_work_reschedule_for_queue(zmk_workqueue_lowprio_work_q(), &relay_work, K_NO_WAIT);
    if (err < 0) {
        LOG_ERR("Failed to schedule typing-speed state change (err %d)", err);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(typing_speed_wpm, wpm_state_changed_listener);
ZMK_SUBSCRIPTION(typing_speed_wpm, zmk_wpm_state_changed);

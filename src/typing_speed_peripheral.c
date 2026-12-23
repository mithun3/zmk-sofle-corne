#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <drivers/behavior.h>
#include <lvgl.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/split_peripheral_status_changed.h>

#include "typing_speed_animation.h"
#include "typing_speed_classifier.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

// Private frame table in nice-view-gem v0.3.0, widgets/animation.c.
extern const lv_img_dsc_t *anim_imgs[16];

#define FRAME_PERIOD_MS (CONFIG_NICE_VIEW_GEM_ANIMATION_MS / ARRAY_SIZE(anim_imgs))
#define STALE_MS CONFIG_ZMK_SOFLE_TYPING_SPEED_STALE_MS

BUILD_ASSERT(CONFIG_NICE_VIEW_GEM_ANIMATION_MS >= (int)ARRAY_SIZE(anim_imgs),
             "nice_view_gem animation frame period must be positive");

static struct k_spinlock state_lock;
static struct typing_speed_animation animation;
static lv_obj_t *crystal_image;
static lv_timer_t *frame_timer;
static bool running;

static int frame_index(const void *src) {
    for (size_t i = 0; i < ARRAY_SIZE(anim_imgs); i++) {
        if (src == anim_imgs[i]) {
            return (int)i;
        }
    }
    return -1;
}

static lv_obj_t *find_crystal_image(lv_obj_t *obj) {
    if (obj == NULL) {
        return NULL;
    }
    if (lv_obj_check_type(obj, &lv_img_class) && frame_index(lv_img_get_src(obj)) >= 0) {
        return obj;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_cnt(obj); i++) {
        lv_obj_t *found = find_crystal_image(lv_obj_get_child(obj, i));
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

static void pause_animation(void) {
    if (running) {
        lv_timer_pause(frame_timer);
        running = false;
    }
}

static void crystal_image_delete_cb(lv_event_t *event) {
    ARG_UNUSED(event);
    pause_animation();
    crystal_image = NULL;
}

static void advance_frame(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    k_spinlock_key_t key = k_spin_lock(&state_lock);
    bool due = crystal_frame_due(&animation, k_uptime_get_32(), FRAME_PERIOD_MS,
                                 CONFIG_NICE_VIEW_GEM_ANIMATION_MS, STALE_MS);
    bool frozen = animation.motion == CRYSTAL_FROZEN;
    k_spin_unlock(&state_lock, key);

    if (frozen) {
        pause_animation();
    } else if (due) {
        int current = frame_index(lv_img_get_src(crystal_image));
        if (current < 0) {
            LOG_ERR("Unexpected nice_view_gem crystal frame");
            pause_animation();
            return;
        }
        lv_img_set_src(crystal_image, anim_imgs[(current + 1) % ARRAY_SIZE(anim_imgs)]);
    }
}

static bool motion_requested(void) {
    k_spinlock_key_t key = k_spin_lock(&state_lock);
    bool requested = animation.motion == CRYSTAL_MOVING &&
                     k_uptime_get_32() - animation.refreshed_ms < STALE_MS;
    k_spin_unlock(&state_lock, key);
    return requested;
}

static void start_display(struct k_work *work) {
    ARG_UNUSED(work);
    if (running || !motion_requested()) {
        return;
    }
    if (crystal_image == NULL) {
        crystal_image = find_crystal_image(lv_scr_act());
        if (crystal_image == NULL) {
            LOG_ERR("Could not locate the nice_view_gem crystal image");
            return;
        }
        lv_obj_add_event_cb(crystal_image, crystal_image_delete_cb, LV_EVENT_DELETE, NULL);
    }
    if (frame_timer == NULL) {
        frame_timer = lv_timer_create(advance_frame, FRAME_PERIOD_MS, NULL);
        if (frame_timer == NULL) {
            LOG_ERR("Failed to create typing-speed frame timer");
            return;
        }
    }
    lv_timer_reset(frame_timer);
    lv_timer_resume(frame_timer);
    running = true;
}

static K_WORK_DEFINE(display_work, start_display);

static void dispatch_display(struct k_work *work) {
    int err;
    if (zmk_display_is_initialized()) {
        err = k_work_submit_to_queue(zmk_display_work_q(), &display_work);
    } else if (motion_requested()) {
        err = k_work_schedule(k_work_delayable_from_work(work), K_MSEC(250));
    } else {
        return;
    }
    if (err < 0) {
        LOG_ERR("Failed to queue typing-speed display update (err %d)", err);
    }
}

static K_WORK_DELAYABLE_DEFINE(dispatch_work, dispatch_display);

static void freeze_animation(void) {
    k_spinlock_key_t key = k_spin_lock(&state_lock);
    animation.motion = CRYSTAL_FROZEN;
    k_spin_unlock(&state_lock, key);
}

static int on_binding_pressed(struct zmk_behavior_binding *binding,
                              struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    if (binding->param1 > TYPING_SPEED_MEDIUM) {
        freeze_animation();
        LOG_ERR("Rejected invalid typing-speed display state %u", binding->param1);
        return -EINVAL;
    }

    k_spinlock_key_t key = k_spin_lock(&state_lock);
    if (binding->param1 == TYPING_SPEED_STOPPED) {
        crystal_stop(&animation, k_uptime_get_32());
        k_spin_unlock(&state_lock, key);
        return 0;
    }
    crystal_refresh(&animation, k_uptime_get_32());
    k_spin_unlock(&state_lock, key);

    int err = k_work_schedule(&dispatch_work, K_NO_WAIT);
    if (err < 0) {
        LOG_ERR("Failed to dispatch typing-speed display update (err %d)", err);
        return err;
    }
    return 0;
}

static int on_binding_released(struct zmk_behavior_binding *binding,
                               struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return 0;
}

static const struct behavior_driver_api typing_speed_behavior_api = {
    .binding_pressed = on_binding_pressed,
    .binding_released = on_binding_released,
};

BEHAVIOR_DT_DEFINE(DT_NODELABEL(tspeed), NULL, NULL, NULL, NULL, POST_KERNEL,
                   CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &typing_speed_behavior_api);

static int split_status_listener(const zmk_event_t *eh) {
    const struct zmk_split_peripheral_status_changed *event =
        as_zmk_split_peripheral_status_changed(eh);
    if (event == NULL) {
        return -ENOTSUP;
    }
    if (!event->connected) {
        freeze_animation();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(typing_speed_split_status, split_status_listener);
ZMK_SUBSCRIPTION(typing_speed_split_status, zmk_split_peripheral_status_changed);

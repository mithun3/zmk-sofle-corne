#pragma once

#include "typing_speed_classifier.h"

#define TYPING_SPEED_QUIET_MS 300U

struct typing_speed_activity {
    enum typing_speed_state state;
    uint32_t refreshed_ms;
    uint32_t next_check_ms;
};

// Return true only when the split needs a state change or an active refresh.
static inline bool typing_speed_activity_update(struct typing_speed_activity *activity,
                                                uint32_t last_press_ms, uint32_t now,
                                                uint32_t refresh_ms) {
    uint32_t quiet_ms = now - last_press_ms;
    if (quiet_ms >= TYPING_SPEED_QUIET_MS) {
        bool was_moving = activity->state == TYPING_SPEED_MEDIUM;
        activity->state = TYPING_SPEED_STOPPED;
        activity->next_check_ms = 0;
        return was_moving;
    }

    bool send = activity->state == TYPING_SPEED_STOPPED ||
                now - activity->refreshed_ms >= refresh_ms;
    if (send) {
        activity->state = TYPING_SPEED_MEDIUM;
        activity->refreshed_ms = now;
    }

    uint32_t until_stop = TYPING_SPEED_QUIET_MS - quiet_ms;
    uint32_t until_refresh = refresh_ms - (now - activity->refreshed_ms);
    activity->next_check_ms = until_stop < until_refresh ? until_stop : until_refresh;
    return send;
}

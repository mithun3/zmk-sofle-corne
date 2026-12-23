#pragma once

#include <stdbool.h>
#include <stdint.h>

enum typing_speed_motion {
    CRYSTAL_FROZEN,
    CRYSTAL_MOVING,
    CRYSTAL_COASTING,
};

struct typing_speed_animation {
    enum typing_speed_motion motion;
    uint32_t refreshed_ms;
    uint32_t stopped_ms;
    uint32_t last_frame_ms;
};

static inline void crystal_refresh(struct typing_speed_animation *animation, uint32_t now) {
    animation->motion = CRYSTAL_MOVING;
    animation->refreshed_ms = now;
}

static inline void crystal_stop(struct typing_speed_animation *animation, uint32_t now) {
    if (animation->motion == CRYSTAL_MOVING) {
        animation->motion = CRYSTAL_COASTING;
        animation->stopped_ms = now;
        animation->last_frame_ms = now;
    }
}

static inline bool crystal_frame_due(struct typing_speed_animation *animation, uint32_t now,
                                     uint32_t period_ms, uint32_t cycle_ms, uint32_t stale_ms) {
    if (now - animation->refreshed_ms >= stale_ms ||
        (animation->motion == CRYSTAL_COASTING && now - animation->stopped_ms >= cycle_ms)) {
        animation->motion = CRYSTAL_FROZEN;
    }
    if (animation->motion != CRYSTAL_COASTING) {
        return animation->motion == CRYSTAL_MOVING;
    }

    // Set the next gap from the previous frame, not the continuously advancing clock.
    uint32_t gap = period_ms + (animation->last_frame_ms - animation->stopped_ms);
    if (now - animation->last_frame_ms < gap) {
        return false;
    }
    animation->last_frame_ms = now;
    return true;
}

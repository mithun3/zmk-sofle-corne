#pragma once

#include <stdbool.h>
#include <stdint.h>

enum typing_speed_state {
    TYPING_SPEED_STOPPED = 0,
    TYPING_SPEED_MEDIUM = 1,
    TYPING_SPEED_FAST = 2,
};

struct typing_speed_classifier_config {
    uint8_t fast_enter_wpm;
    uint8_t fast_exit_wpm;
    uint32_t fast_enter_ms;
    uint32_t fast_exit_ms;
};

struct typing_speed_classifier {
    struct typing_speed_classifier_config config;
    enum typing_speed_state state;
    enum typing_speed_state pending_state;
    uint8_t wpm;
    uint32_t pending_since_ms;
    bool pending;
};

int typing_speed_classifier_init(struct typing_speed_classifier *classifier,
                                 const struct typing_speed_classifier_config *config);
int typing_speed_classifier_update(struct typing_speed_classifier *classifier, uint8_t wpm,
                                   uint32_t now_ms);
int typing_speed_classifier_tick(struct typing_speed_classifier *classifier, uint32_t now_ms);

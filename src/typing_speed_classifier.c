#include "typing_speed_classifier.h"

#include <errno.h>
#include <limits.h>
#include <stddef.h>

static bool config_is_valid(const struct typing_speed_classifier_config *config) {
    return config != NULL && config->fast_exit_wpm > 0 &&
           config->fast_enter_wpm > config->fast_exit_wpm &&
           config->fast_enter_ms > 0 && config->fast_enter_ms <= INT32_MAX &&
           config->fast_exit_ms > 0 && config->fast_exit_ms <= INT32_MAX;
}

static void clear_pending(struct typing_speed_classifier *classifier) {
    classifier->pending = false;
}

static void start_pending(struct typing_speed_classifier *classifier,
                          enum typing_speed_state state, uint32_t now_ms) {
    if (classifier->pending && classifier->pending_state == state) {
        return;
    }

    classifier->pending = true;
    classifier->pending_state = state;
    classifier->pending_since_ms = now_ms;
}

int typing_speed_classifier_init(struct typing_speed_classifier *classifier,
                                 const struct typing_speed_classifier_config *config) {
    if (classifier == NULL || !config_is_valid(config)) {
        return -EINVAL;
    }

    *classifier = (struct typing_speed_classifier){
        .config = *config,
        .state = TYPING_SPEED_STOPPED,
    };

    return 0;
}

int typing_speed_classifier_update(struct typing_speed_classifier *classifier, uint8_t wpm,
                                   uint32_t now_ms) {
    // A sample can arrive before the callback for an already elapsed dwell.
    int err = typing_speed_classifier_tick(classifier, now_ms);
    if (err) {
        return err;
    }

    classifier->wpm = wpm;

    if (wpm == 0) {
        classifier->state = TYPING_SPEED_STOPPED;
        clear_pending(classifier);
        return 0;
    }

    if (classifier->state == TYPING_SPEED_STOPPED) {
        classifier->state = TYPING_SPEED_MEDIUM;
    }

    if (classifier->state == TYPING_SPEED_MEDIUM &&
        wpm >= classifier->config.fast_enter_wpm) {
        start_pending(classifier, TYPING_SPEED_FAST, now_ms);
    } else if (classifier->state == TYPING_SPEED_FAST &&
               wpm <= classifier->config.fast_exit_wpm) {
        start_pending(classifier, TYPING_SPEED_MEDIUM, now_ms);
    } else {
        clear_pending(classifier);
    }

    return 0;
}

int typing_speed_classifier_tick(struct typing_speed_classifier *classifier, uint32_t now_ms) {
    if (classifier == NULL) {
        return -EINVAL;
    }

    if (!classifier->pending) {
        return 0;
    }

    uint32_t dwell_ms = classifier->pending_state == TYPING_SPEED_FAST
                            ? classifier->config.fast_enter_ms
                            : classifier->config.fast_exit_ms;
    if ((uint32_t)(now_ms - classifier->pending_since_ms) < dwell_ms) {
        return 0;
    }

    classifier->state = classifier->pending_state;
    clear_pending(classifier);
    return 0;
}

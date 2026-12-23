#include "../../src/typing_speed_activity.h"
#include "../../src/typing_speed_animation.h"
#include "../../src/typing_speed_classifier.h"

#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>

static const struct typing_speed_classifier_config test_config = {
    .fast_enter_wpm = 80,
    .fast_exit_wpm = 60,
    .fast_enter_ms = 3000,
    .fast_exit_ms = 1000,
};

static void test_initial_and_medium_state(void) {
    struct typing_speed_classifier classifier;

    assert(typing_speed_classifier_init(&classifier, &test_config) == 0);
    assert(classifier.state == TYPING_SPEED_STOPPED);
    assert(typing_speed_classifier_update(&classifier, 0, 0) == 0);
    assert(classifier.state == TYPING_SPEED_STOPPED);
    assert(typing_speed_classifier_update(&classifier, 20, 1) == 0);
    assert(classifier.state == TYPING_SPEED_MEDIUM);
}

static void test_fast_entry_requires_continuous_dwell(void) {
    struct typing_speed_classifier classifier;

    assert(typing_speed_classifier_init(&classifier, &test_config) == 0);
    assert(typing_speed_classifier_update(&classifier, 80, 10) == 0);
    assert(classifier.state == TYPING_SPEED_MEDIUM);

    assert(typing_speed_classifier_update(&classifier, 79, 1000) == 0);
    assert(!classifier.pending);
    assert(typing_speed_classifier_update(&classifier, 80, 1010) == 0);
    assert(typing_speed_classifier_tick(&classifier, 4009) == 0);
    assert(classifier.state == TYPING_SPEED_MEDIUM);
    assert(typing_speed_classifier_tick(&classifier, 4010) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);

    assert(typing_speed_classifier_update(&classifier, 80, 4011) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);
    assert(typing_speed_classifier_tick(&classifier, 10000) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);
}

static void test_exit_hysteresis_and_dwell(void) {
    struct typing_speed_classifier classifier;

    assert(typing_speed_classifier_init(&classifier, &test_config) == 0);
    assert(typing_speed_classifier_update(&classifier, 80, 0) == 0);
    assert(typing_speed_classifier_tick(&classifier, 3000) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);

    assert(typing_speed_classifier_update(&classifier, 70, 3001) == 0);
    assert(!classifier.pending);
    assert(classifier.state == TYPING_SPEED_FAST);

    assert(typing_speed_classifier_update(&classifier, 60, 3002) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);
    assert(typing_speed_classifier_update(&classifier, 61, 3500) == 0);
    assert(!classifier.pending);
    assert(classifier.state == TYPING_SPEED_FAST);

    assert(typing_speed_classifier_update(&classifier, 60, 4000) == 0);
    assert(typing_speed_classifier_tick(&classifier, 4999) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);
    assert(typing_speed_classifier_tick(&classifier, 5000) == 0);
    assert(classifier.state == TYPING_SPEED_MEDIUM);
}

static void test_sample_before_delayed_tick(void) {
    struct typing_speed_classifier classifier;

    assert(typing_speed_classifier_init(&classifier, &test_config) == 0);
    assert(typing_speed_classifier_update(&classifier, 80, 0) == 0);
    assert(typing_speed_classifier_update(&classifier, 60, 3001) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);
    assert(typing_speed_classifier_tick(&classifier, 3002) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);

    assert(typing_speed_classifier_update(&classifier, 70, 4001) == 0);
    assert(classifier.state == TYPING_SPEED_MEDIUM);
    assert(!classifier.pending);
}

static void check_sample_and_tick_order(struct typing_speed_classifier initial, uint32_t now) {
    for (int wpm = 0; wpm <= UINT8_MAX; wpm++) {
        struct typing_speed_classifier tick_first = initial;
        struct typing_speed_classifier sample_first = initial;
        assert(typing_speed_classifier_tick(&tick_first, now) == 0);
        assert(typing_speed_classifier_update(&tick_first, wpm, now) == 0);
        assert(typing_speed_classifier_update(&sample_first, wpm, now) == 0);
        assert(typing_speed_classifier_tick(&sample_first, now) == 0);
        assert(sample_first.state == tick_first.state);
        assert(sample_first.pending == tick_first.pending);
        if (tick_first.pending) {
            assert(sample_first.pending_state == tick_first.pending_state);
            assert(sample_first.pending_since_ms == tick_first.pending_since_ms);
        }
    }
}

static void test_sample_and_tick_order_at_deadline(void) {
    struct typing_speed_classifier classifier;
    uint32_t start = UINT32_MAX - 200;
    assert(typing_speed_classifier_init(&classifier, &test_config) == 0);
    assert(typing_speed_classifier_update(&classifier, 80, start) == 0);
    check_sample_and_tick_order(classifier, start + 3000);
    check_sample_and_tick_order(classifier, start + 3001);

    assert(typing_speed_classifier_tick(&classifier, start + 3000) == 0);
    assert(typing_speed_classifier_update(&classifier, 60, start + 3000) == 0);
    check_sample_and_tick_order(classifier, start + 4000);
    check_sample_and_tick_order(classifier, start + 4001);
}

static void test_zero_stops_immediately_and_clears_pending(void) {
    struct typing_speed_classifier classifier;

    assert(typing_speed_classifier_init(&classifier, &test_config) == 0);
    assert(typing_speed_classifier_update(&classifier, 80, 0) == 0);
    assert(typing_speed_classifier_update(&classifier, 0, 500) == 0);
    assert(classifier.state == TYPING_SPEED_STOPPED);
    assert(!classifier.pending);
    assert(typing_speed_classifier_tick(&classifier, 4000) == 0);
    assert(classifier.state == TYPING_SPEED_STOPPED);

    assert(typing_speed_classifier_update(&classifier, 80, 4100) == 0);
    assert(classifier.state == TYPING_SPEED_MEDIUM);
    assert(typing_speed_classifier_tick(&classifier, 7100) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);
    assert(typing_speed_classifier_update(&classifier, 60, 7200) == 0);
    assert(typing_speed_classifier_update(&classifier, 0, 7300) == 0);
    assert(typing_speed_classifier_tick(&classifier, 8200) == 0);
    assert(classifier.state == TYPING_SPEED_STOPPED);
}

static void test_timer_wraparound(void) {
    struct typing_speed_classifier classifier;
    uint32_t start = UINT32_MAX - 100;

    assert(typing_speed_classifier_init(&classifier, &test_config) == 0);
    assert(typing_speed_classifier_update(&classifier, 80, start) == 0);
    assert(typing_speed_classifier_tick(&classifier, start + 2999) == 0);
    assert(classifier.state == TYPING_SPEED_MEDIUM);
    assert(typing_speed_classifier_tick(&classifier, start + 3000) == 0);
    assert(classifier.state == TYPING_SPEED_FAST);
}

static void test_invalid_configuration(void) {
    struct typing_speed_classifier classifier;
    struct typing_speed_classifier_config invalid = test_config;

    assert(typing_speed_classifier_init(NULL, &test_config) == -EINVAL);
    assert(typing_speed_classifier_init(&classifier, NULL) == -EINVAL);

    invalid.fast_enter_wpm = invalid.fast_exit_wpm;
    assert(typing_speed_classifier_init(&classifier, &invalid) == -EINVAL);

    invalid = test_config;
    invalid.fast_exit_wpm = 0;
    assert(typing_speed_classifier_init(&classifier, &invalid) == -EINVAL);

    invalid = test_config;
    invalid.fast_enter_ms = 0;
    assert(typing_speed_classifier_init(&classifier, &invalid) == -EINVAL);

    invalid = test_config;
    invalid.fast_exit_ms = (uint32_t)INT32_MAX + 1U;
    assert(typing_speed_classifier_init(&classifier, &invalid) == -EINVAL);

    assert(typing_speed_classifier_update(NULL, 10, 0) == -EINVAL);
    assert(typing_speed_classifier_tick(NULL, 0) == -EINVAL);
}

static void test_slow_taps_start_and_stop_independently(void) {
    struct typing_speed_activity activity = {0};
    uint32_t first = UINT32_MAX - 100;

    assert(typing_speed_activity_update(&activity, first, first, 2000));
    assert(activity.state == TYPING_SPEED_MEDIUM);
    assert(activity.next_check_ms == 300);
    assert(!typing_speed_activity_update(&activity, first, first + 299, 2000));
    assert(activity.next_check_ms == 1);
    assert(typing_speed_activity_update(&activity, first, first + 300, 2000));
    assert(activity.state == TYPING_SPEED_STOPPED);
    assert(activity.next_check_ms == 0);

    uint32_t second = first + 700;
    assert(typing_speed_activity_update(&activity, second, second + 15, 2000));
    assert(activity.state == TYPING_SPEED_MEDIUM);
    assert(activity.next_check_ms == 285);
    assert(typing_speed_activity_update(&activity, second, second + 300, 2000));
    assert(!typing_speed_activity_update(&activity, second, second + 2000, 2000));
    assert(activity.state == TYPING_SPEED_STOPPED);
}

static void test_continuous_typing_refreshes_without_restarting(void) {
    struct typing_speed_activity activity = {0};
    assert(typing_speed_activity_update(&activity, 0, 0, 2000));
    for (uint32_t now = 200; now < 2000; now += 200) {
        assert(!typing_speed_activity_update(&activity, now, now, 2000));
        assert(activity.state == TYPING_SPEED_MEDIUM);
    }
    assert(activity.next_check_ms == 200);
    assert(typing_speed_activity_update(&activity, 1800, 2000, 2000));
    assert(activity.state == TYPING_SPEED_MEDIUM);
    assert(activity.next_check_ms == 100);

    assert(!typing_speed_activity_update(&activity, 2099, 2100, 2000));
    assert(activity.next_check_ms == 299);
    assert(typing_speed_activity_update(&activity, 2099, 2399, 2000));
    assert(activity.state == TYPING_SPEED_STOPPED);
    assert(activity.next_check_ms == 0);
}

static void test_stop_slows_then_freezes(void) {
    struct typing_speed_animation animation = {0};
    uint32_t start = UINT32_MAX - 200;
    crystal_refresh(&animation, start);
    crystal_stop(&animation, start);

    for (uint32_t ms = 60; ms <= 960; ms += 60) {
        if (ms == 120) {
            crystal_stop(&animation, start + ms);
        }
        bool due = crystal_frame_due(&animation, start + ms, 60, 960, 10000);
        assert(due == (ms == 60 || ms == 180 || ms == 420 || ms == 900));
    }
    assert(animation.motion == CRYSTAL_FROZEN);
    assert(!crystal_frame_due(&animation, start + 1020, 60, 960, 10000));
}

static void test_stop_between_frames(void) {
    for (uint32_t phase = 1; phase <= 60; phase++) {
        struct typing_speed_animation animation = {0};
        crystal_refresh(&animation, 0);
        crystal_stop(&animation, 0);

        int advances = 0;
        uint32_t ms = phase;
        for (; ms < 960; ms += 60) {
            advances += crystal_frame_due(&animation, ms, 60, 960, 10000);
            assert(animation.motion == CRYSTAL_COASTING);
        }
        assert(advances == (phase == 60 ? 4 : 3));
        assert(!crystal_frame_due(&animation, ms, 60, 960, 10000));
        assert(animation.motion == CRYSTAL_FROZEN);
    }
}

static void test_refresh_resumes_and_bounds_motion(void) {
    struct typing_speed_animation animation = {0};
    crystal_refresh(&animation, 0);
    crystal_stop(&animation, 200);
    crystal_refresh(&animation, 230);
    assert(crystal_frame_due(&animation, 240, 60, 960, 10000));
    crystal_refresh(&animation, 2230);
    assert(crystal_frame_due(&animation, 10230, 60, 960, 10000));
    assert(crystal_frame_due(&animation, 12229, 60, 960, 10000));
    assert(!crystal_frame_due(&animation, 12230, 60, 960, 10000));
    assert(animation.motion == CRYSTAL_FROZEN);
    crystal_refresh(&animation, 12300);
    assert(crystal_frame_due(&animation, 12360, 60, 960, 10000));
}

static void test_stale_cutoff_interrupts_coasting(void) {
    struct typing_speed_animation animation = {0};
    uint32_t start = UINT32_MAX - 5000;

    crystal_refresh(&animation, start);
    crystal_stop(&animation, start + 9820);
    assert(crystal_frame_due(&animation, start + 9880, 60, 960, 10000));
    assert(!crystal_frame_due(&animation, start + 10000, 60, 960, 10000));
    assert(animation.motion == CRYSTAL_FROZEN);
}

int main(void) {
    test_initial_and_medium_state();
    test_fast_entry_requires_continuous_dwell();
    test_exit_hysteresis_and_dwell();
    test_sample_before_delayed_tick();
    test_sample_and_tick_order_at_deadline();
    test_zero_stops_immediately_and_clears_pending();
    test_timer_wraparound();
    test_invalid_configuration();
    test_slow_taps_start_and_stop_independently();
    test_continuous_typing_refreshes_without_restarting();
    test_stop_slows_then_freezes();
    test_stop_between_frames();
    test_refresh_resumes_and_bounds_motion();
    test_stale_cutoff_interrupts_coasting();
    puts("typing_speed_classifier: all tests passed");
    return 0;
}

# Sofle typing-speed display prototype

**Enabled for the Sofle pair in this branch's CI builds; off by default in Kconfig.** The prototype animates the right crystal when the left half reports typing activity. Firmware uses only `STOPPED` (0) and `MEDIUM` (1). `FAST` (2) is reserved for the host classifier until owner samples establish thresholds and dwell times.

## Signal and display

- The [central](../src/typing_speed_central.c) listens for [keycode presses](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/behaviors/behavior_key_press.c#L40) from either half. The first press queues `MEDIUM` immediately, without waiting for release or the next [one-second WPM update](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/wpm.c#L49). The left WPM gauge is independent. Releases do not restart motion. A held key without further press events counts as one press.
- A single low-priority worker [checks the last press time](../src/typing_speed_activity.h). Another press extends the quiet deadline without restarting the animation. During continuous typing, the central refreshes `MEDIUM` every 2 seconds. After **300 ms without a press** it requests `STOPPED` once and stops scheduling work. No idle heartbeat, keycodes or raw WPM are sent.
- The [peripheral](../src/typing_speed_peripheral.c) starts from the shield's random still image. From rest, the first frame is ready for the next LVGL tick. Subsequent frames advance through the [pinned 16-frame table](https://github.com/M165437/nice-view-gem/blob/7794ebf7f75d7e16cb05240bcffe6c5a45ef5b44/boards/shields/nice_view_gem/widgets/animation.c#L22) at a nominal `960 / 16 = 60 ms` per frame. Refreshes do not restart the timer. All image and timer operations run on the display queue. The private `anim_imgs` table and image lookup must be rechecked on shield upgrades.
- A normal stop [increases the gap between frames](../src/typing_speed_animation.h) for one cycle, then pauses on the last frame. The timer is not realigned on stop. With aligned 60 ms callbacks the advances are at 60, 180, 420 and 900 ms; the timer pauses at 960 ms. With the next callback 30 ms after stop, the advances are at 90, 270 and 630 ms; the timer pauses at 990 ms. These are scheduling examples, not measured hardware deadlines.
- A new `MEDIUM` cancels the ramp. Disconnect, an unsupported state or 10 seconds since the last `MEDIUM` bypasses the ramp: the next timer callback pauses without advancing. The shield [disables idle blanking](https://github.com/M165437/nice-view-gem/blob/7794ebf7f75d7e16cb05240bcffe6c5a45ef5b44/boards/shields/nice_view_gem/nice_view_gem.conf#L2). Pausing the crystal does not stop the global display tick or the status widgets.

## Transport limits

This prototype uses the [internal `tspeed` behavior](../dts/bindings/behaviors/zmk,behavior-sofle-typing-speed.yaml) on peripheral slot 0, **not** the separate acknowledged GATT service proposed in the research plan. Each state goes in `param1` of a [20-byte packed payload](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/include/zmk/split/bluetooth/service.h#L21) sent by [encrypted write without response](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/split/bluetooth/service.c#L187). This is the application payload, not a radio traffic measurement.

- The [shared command queue](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/split/bluetooth/central.c#L1109) holds five commands in the tested build. A full queue can block the sender for 100 ms **per attempt**, discard the oldest command and retry. The low-priority worker keeps this wait out of the key listener but does not isolate other commands from eviction. Taps spaced more than 300 ms apart can each generate a start and a stop.
- Queue acceptance does not prove delivery. The [sender skips disconnected slots and missing handles](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/split/bluetooth/central.c#L1034). There is no discovery-ready replay. The next active refresh can restore motion; a short burst can be missed entirely. A lost stop relies on expiry.
- The pinned [peripheral dispatcher](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/split/peripheral.c#L44) falls through to `-ENOTSUP` after invoking the behavior. With logging enabled this can produce a [failure message](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/split/bluetooth/service.c#L428) even if the command ran. Both tested images had logging off. Verify the frame independently.

## Building and verification

Download the archive from **Actions → Build ZMK firmware → Summary → Artifacts** for the test commit. Use `eyelash_sofle_left.uf2` and `eyelash_sofle_right.uf2` from the same archive, not the settings reset image. [The matrix](../build.yaml) sets `-DCONFIG_ZMK_SOFLE_TYPING_SPEED=y` only for these two builds. Remove the flag from both before merging if the prototype should remain off.

For local builds, use a west workspace populated from [the manifest](../config/west.yml) and fresh build directories. [Kconfig](../Kconfig) requires split BLE, the custom gem status screen and stock animation off. The [module](../zephyr/module.yml) registers the board and binding roots. The Sofle `tspeed` node is present even with the option off, but no driver is linked.

Use identical `CONFIG_ZMK_SOFLE_TYPING_SPEED_REFRESH_MS` and `CONFIG_ZMK_SOFLE_TYPING_SPEED_STALE_MS` settings on both halves. [CMake](../CMakeLists.txt) checks each build independently: `stale > 2 × refresh` leaves room for one missed refresh. It cannot check the other image or guarantee delivery. The defaults leave `10000 − 2 × 2000 = 6000 ms` for additional delay after one miss.

From the west workspace root, set `repo` to the absolute path of this checkout. Use the physical workspace path (`cd -P .`), especially under `/tmp` on macOS. If Zephyr isn't registered with CMake, set `export ZEPHYR_BASE="$PWD/zephyr"` and append `-DZephyr_DIR="$ZEPHYR_BASE/share/zephyr-package/cmake"` to each command. Mixing `/tmp` and `/private/tmp` caused package discovery to fail in the isolated build.

```sh
west build -s zmk/app -d build/sofle-left-on -b eyelash_sofle_left -S studio-rpc-usb-uart -- \
  -DZMK_CONFIG="$repo/config" -DZMK_EXTRA_MODULES="$repo" -DSHIELD=nice_view_gem \
  -DCONFIG_ZMK_STUDIO=y -DCONFIG_ZMK_STUDIO_LOCKING=n -DCONFIG_ZMK_SOFLE_TYPING_SPEED=y
west build -s zmk/app -d build/sofle-right-on -b eyelash_sofle_right -- \
  -DZMK_CONFIG="$repo/config" -DZMK_EXTRA_MODULES="$repo" -DSHIELD=nice_view_gem \
  -DCONFIG_ZMK_SOFLE_TYPING_SPEED=y
```

### Verification results

Local verification against `292bece` used an isolated west workspace, ZMK `edf5c08`, Zephyr `dacab48`, nice-view-gem `7794ebf`, LVGL 8.3.7 (`8a6a2d1`) and Zephyr SDK 0.16.8. The repeat used west 1.4.0, CMake 4.2.3 (`CMAKE_POLICY_VERSION_MINIMUM=3.5`) and temporary `setuptools` 80.9.0 and `grpcio-tools` 1.71.0 for the Studio generator.

The original feature-off comparison found all six UF2 files byte-identical to `292bece` (`cmp`). The enabled sizes below are from the new key-down builds. The left ELF contains the keycode listener and ZMK's WPM handler; the right contains the frame timer. Both use a 10 ms display tick. Neither links the standalone classifier.

| Target | Default flash / RAM (bytes) | Enabled flash / RAM (bytes) |
| --- | ---: | ---: |
| Sofle left | 343200 / 101330 | 343620 / 101394 |
| Sofle right | 268128 / 62956 | 269232 / 63044 |
| Sofle reset | 75828 / 18608 | Not applicable |
| Corne left | 324844 / 90670 | Not applicable |
| Corne right | 260312 / 59828 | Not applicable |
| Corne reset | 46188 / 11552 | Not applicable |

Builds were not warning-free. Baseline diagnostics included reboot configuration and `pkg_resources` deprecations, unused SSD1306 code, EC11 on Sofle right, reset configuration choices, USB on Corne right and keymap array warnings on Corne reset. No new prototype compiler warnings were observed.

**Missed refresh:** with a 2,000 ms refresh and 4,000 ms expiry, dropping the first refresh and delaying the second by 30 ms froze the simulated animation at 4,020 ms. The default 10,000 ms expiry did not. To repeat the build check, add `-DCONFIG_ZMK_SOFLE_TYPING_SPEED_STALE_MS=<value>` to an opt-in build above. Configuration rejected 2,000 on the left and 4,000 on the right; 4,001 passed on the right. That 1 ms margin is a boundary test, not a recommendation. Both enabled UF2 files at default timings matched their pre-check versions byte for byte.

One-off host checks used simulated scheduling, not BLE or a physical panel:

- With presses at 100, 800 and 1,500 ms (80 ms holds), `05092f9` first requested motion at 1,000 ms and stopped at 6,000 ms. The key-down relay requested motion at each press and slowdown at 400, 1,100 and 1,800 ms. With 50 presses 100 ms apart, it sent one start, two refreshes and one stop. A long hold did not restart motion on release.
- With LVGL 8.3.7 and a simulated 10 ms display tick, making the timer ready instead of resetting it moved the first two frame callbacks from 60/120 ms to 10/70 ms. These are callback times, not measured key-to-screen latency.
- Previous pass: ran the peripheral with native one-bit LVGL, the pinned shield's static-image initializer and artwork, a simulated 10 ms tick and stubbed ZMK work/events. Checked a full cycle, mid-frame refresh, stop progression, restart, disconnect, invalid state, expiry and image deletion/recreation.

**Hardware TBD (owner):** try isolated taps on each half, slow typing with gaps around 700 ms, then continuous typing. A new press during slowdown should resume motion without jumping to the first frame. Measure key-down → first visible frame and last press → received stop → final frame separately. The 300 ms target starts the slowdown, not the final freeze. Compare USB and BLE with stock firmware for missed or extra keys, latency, battery/link widgets, lost stop, reconnect, sleep/wake, RGB power cycles and battery use. Include left-only typing past the [one-hour sleep timeout](../config/eyelash_sofle.conf): the [activity listener](https://github.com/zmkfirmware/zmk/blob/edf5c0814fd3ea202e43aad2d68fd32e882a518c/app/src/activity.c#L109) does not subscribe to display commands. Keep matched stock firmware for rollback.

## Standalone classifier

The [classifier](../src/typing_speed_classifier.c) is host-tested, not linked into firmware. Only its state definitions are shared. Initialize with owner-calibrated settings:

- Require `0 < fast_exit_wpm < fast_enter_wpm`.
- Both dwell durations must be nonzero and no greater than `INT32_MAX` milliseconds.
- The caller supplies monotonically advancing `uint32_t` millisecond timestamps. Unsigned subtraction supports timer wraparound for the validated dwell range.

After initialization, call `typing_speed_classifier_update()` when WPM changes and call `typing_speed_classifier_tick()` when a pending dwell deadline expires. `MEDIUM` begins on any positive WPM. Reaching the fast-entry threshold starts a continuous dwell; a value below it cancels that dwell. In `FAST`, a value at or below the exit threshold starts a continuous exit dwell; a higher value cancels it. WPM zero moves immediately to `STOPPED` and cancels pending transitions.

The classifier does not create timers. Schedule dwell ticks even when WPM stays unchanged. Pass the actual callback time, not an earlier scheduled deadline. An update completes any elapsed dwell **before** evaluating the new sample so a delayed callback cannot erase a completed transition. A sample arriving before the deadline can still cancel it. Zero always leaves the classifier stopped. Check burst-then-silence cases before selecting thresholds.

## Host tests

Run the [activity, classifier and animation tests](../tests/typing_speed_classifier/test_classifier.c) from the repository root. They cover slow taps, the 300 ms quiet boundary, reactivation, continuous refresh and two timing sweeps:

- First callback 1–60 ms after stop, then every 60 ms: three advances in 59 cases, four in the aligned case. The first callback at or after 960 ms freezes without advancing (960–1019 ms).
- All 256 WPM values at each dwell deadline and 1 ms later, starting near clock wrap: 1,024 comparisons of tick-first and sample-first processing, including pending targets and start times.

```sh
out=$(mktemp -d) &&
cc -std=c11 -Wall -Wextra -Werror -pedantic \
  -fsanitize=address,undefined \
  src/typing_speed_classifier.c \
  tests/typing_speed_classifier/test_classifier.c \
  -o "$out/test" &&
"$out/test" && rm "$out/test" && rmdir "$out"
```

The test thresholds and dwell times are synthetic fixtures, not recommended keyboard settings. Calibrate production values from owner-approved typing samples before integrating `FAST` into firmware.

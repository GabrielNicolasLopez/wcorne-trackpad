# wcorne-trackpad

Keymap symbols target the host's Spanish (Latin America) layout, commonly used
in Argentina. Select that keyboard layout in the OS; firmware does not change
the OS layout. `keys_es_ar.h` provides explicit ZMK aliases for the symbols.
Combos: E+R = `<`, R+T = `>`, Y+U = `+`, H+J = `-`, N+M = `*`. Symbol layers use the same mapping,
including parentheses, quotes, slash, backslash, pipe, underscore, and @.
The base-layer keys after L retain their Latin American meanings: ñ and dead
acute accent (press it before a vowel). Keypad keys are unchanged.

Only the left half has a nice!view (Sharp LS0xx over SPI); the right half has
the Cirque trackpad. The left build uses
`cornecirque_left nice_view_adapter nice_view`, matching the working adapter
wiring (CS on Pro Micro D1). The SSD1306 node is disabled on the left.
After 10 minutes of inactivity, both halves enter idle and the left display
blanks. Both halves enter deep sleep at 20 minutes (only without USB power).
Press a key to wake; Bluetooth may take a moment to reconnect.

The left display shows host/layer status and battery percentages: `I` (left),
`D` (right). `D:--` means no reading received yet. The right percentage is
the last received value and may remain visible after disconnection.

The bottom rows show `I H:MM` and `D H:MM`: each half's own persistent time in
ZMK's ACTIVE state across sessions. It includes the 10-minute grace period
before idle and pauses while idle. Flash checkpoints every five minutes and
synchronous saves on idle/sleep preserve the total across deep sleep and reboot.
A sudden power cut can lose up to five minutes since the last successful save.
Connecting USB resets that half's counter and saves the reset. It remains zero
while USB is powered and starts counting active time when USB is disconnected.
Booting while plugged in also resets it. Each half responds only to its own USB;
charging one does not reset the other. USB power is the trigger, not a battery-full
signal: even a short USB connection or firmware flashing starts a new cycle.
Sleep, battery-powered reboot, and USB HID/suspend/resume transitions do not reset
the counter. Erasing settings also erases that half's counter. It measures
accumulated active time since USB disconnection, not elapsed battery life. The 160x68
layout shows host/layer status, batteries, and accumulated active time.

Flash both halves for dual counters. The left reads the right total every 30
seconds using a read-only GATT characteristic on the existing encrypted split
connection. `D --:--` means no reading yet (including old right firmware).
`*` marks a right reading older than 65 seconds. That last value is not extrapolated
while disconnected; the right keeps counting/saving independently and reports its
current total after reconnecting. It is re-fetched after the left reboots.

Days since last charge are not tracked: this hardware/configuration has no
persistent wall clock or remote charge-state history. Uptime alone cannot
include deep sleep or time with the power switch off.

Build both halves with `E:\CORNE ARGENTINA\zmk\build.cmd`, then flash each
matching UF2 from that workspace's `firmware` directory. The display/sleep
changes require a new build; existing UF2 files do not contain them.
The local builder uses `build/left-nice-view` to avoid the old OLED CMake cache.
`config/cornecirque_left.conf` restores idle blanking after the nice_view shield
defaults and disables its stock widget so our custom screen is linked only once.

For split connection diagnosis, the local builder accepts `build.cmd -Diagnostics`.
This enables ZMK's `zmk-usb-logging` snippet in separate build directories and
Bluetooth ATT/GATT debug logs to distinguish queued requests from received responses,
exports `cornecirque_left_diagnostics.uf2` and `cornecirque_right_diagnostics.uf2`.
Connect a diagnostic half via USB and read its serial port at 115200 baud while
powering on the other half. Capture connection, security, GATT discovery, and
active-time read errors before changing pairing settings again. Normal builds
remain available without `-Diagnostics`.

### Local Zephyr ATT fix

The installed Zephyr `subsys/bluetooth/host/att.c` stored the signed result of
`att_change_security()` in `uint8_t set_sec_err`. A normal ATT Attribute Not Found
response (0x0a, at the end of discovery) therefore became an endless security
retry, leaving subsequent counter queries queued. The local source now uses
`int set_sec_err`; `patches/zephyr-att-security-result.patch` records the fix.
Reapply that patch if a dependency update restores the unsigned declaration.
This dependency change is outside this keyboard repository and must also be
applied to any separate build workspace using that affected Zephyr source.

### Circular scroll on MO2

Hold `&mo 2` (left thumb in this keymap) and draw circles anywhere on the
trackpad: clockwise scrolls down, counterclockwise scrolls up. Release it to
restore normal pointer motion. MO1 now also uses normal pointer motion; the old
MO1/MO2 linear scroll and swipe-back chain was replaced, so it cannot trigger
browser Back or duplicate wheel events during a circle. Layer 2 remains active
when the existing conditional layer 3 is enabled.

Implementation is local to this module, on the left/central input listener:

- `src/circular_scroll.c/.h`: portable algorithm, no allocation; three-vector
  moving history, `atan2f`, wrapped signed angular differences, fractional ticks.
- `src/input_processor_circular_scroll.c`: input processor, atomic layer
  generation invalidation, paired X/Y processing and button preservation.
- `dts/bindings/input_processors/zmk,input-processor-circular-scroll.yaml`:
  settings contract. Values are set on `circular_scroll` in `cornecirque.dtsi`.
- `CMakeLists.txt`: compile and link the processor/math library on the left only.
- `cornecirque.keymap`: remove the old MO1/MO2 override; key bindings unchanged.

| Property | Default | Effect |
| --- | --- | --- |
| `degrees-per-step` | 15 | One wheel tick per 15 degrees (24/full turn); reduce for more scroll. |
| `timeout-ms` | 180 | Gap without nonzero motion resets history and fractional ticks. |
| `report-interval-ms` | 16 | Minimum interval between nonzero scroll reports. |

No acceleration or radius/center estimate is used. Small deltas accumulate;
angular remainder survives ordinary motion and direction changes. Each report
carries at most eight ticks, retaining excess until subsequent motion. Idle
frames do not emit empty reports; button changes still flush immediately.
The three-vector filter and two-count integration threshold reduce quantization
noise, at the cost of a few samples of startup/reversal delay. Jumps over 120
degrees between filtered tangents re-seed tracking rather than emitting a false
half-turn. There is no diameter restriction, but circles smaller than sensor
resolution or turns undersampled by the driver cannot be reconstructed reliably.
The 180 ms reset also means extremely slow gestures with longer gaps start anew.
With relative reports alone, a straight reversal and a very sparsely sampled
half-circle are ambiguous; physical tuning is still required.

Driver inspection: the installed ShiniNet Pinnacle driver stays in relative
mode, emits X with `sync=false` then Y with `sync=true`, and preserves sync across
the split link. We process once at sync, including zero values on either axis.
The adapter cancels a pending normal X if MO2 changes between X and Y. It also
handles a synced single axis; any future driver using different packet ordering
needs its transition behavior checked. The native `DIS_SCRL` bit is already set;
any residual native wheel events are suppressed only in MO2. I2C, report interval,
Bluetooth configuration and driver are unchanged.

The checked-in node has `y-invert` and no `rotate-90` property. Existing orientation
is preserved. A rigid 90-degree rotation preserves angular sign and is covered
by tests; a reflection does not. Verify clockwise/down on the physical mounting
and with the host's natural-scroll setting before judging polarity.

Run automated tests with `python tests/run_tests.py` (GCC on PATH). They compile
the actual algorithm and adapter, using temporary minimal Zephyr API stubs for
the latter. Tests cover both directions, in-gesture reversal, small/large circles,
ellipses, wavy circles, inward/outward spirals, speed proportionality, 90-degree
rotation, pauses, straight movement, native-wheel suppression, button flushes,
layer transitions between X/Y, rapid toggles, and normal pointer passthrough.
They do not simulate BLE scheduling or establish physical feel.

Hardware acceptance checklist (both normal firmware builds must compile):
1. Outside MO2, verify cursor, taps/click release, and MO1 behavior.
2. Hold MO2: draw clockwise/counterclockwise circles in multiple surface areas;
   pointer must stay still and wheel direction must match the intended direction.
3. Reverse without lifting; test ellipses, irregular loops and changing diameters.
4. Compare slow/fast turns: same number of turns should cover similar distance,
   with faster turns completing that distance sooner, subject to application scaling.
5. Pause below and above 180 ms; after a longer pause, no deferred scroll burst.
6. Toggle MO2 mid-motion repeatedly, including while clicking and while MO1 is held.
   Cursor must resume on the next complete normal sample; no stuck clicks.
7. Verify wireless behavior, sleep/wake and display with both halves on battery.

Build validation does not replace this checklist; firmware has not been flashed
or physically tested by this change.

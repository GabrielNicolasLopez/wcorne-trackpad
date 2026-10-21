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
restore normal pointer motion when MO1 is also inactive. MO1 uses circular
volume control: clockwise raises volume, counterclockwise lowers it. The old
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
| `degrees-per-step` | 30 | One wheel tick per 30 degrees (12/full turn), half the previous sensitivity. |
| `volume-degrees-per-step` | 45 | One volume key tap per 45 degrees (8/full turn) on MO1. |
| `volume-report-interval-ms` | 80 | Minimum interval between volume key taps; one tap per report. |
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
any residual native wheel events are suppressed in MO1 and MO2. I2C, report interval,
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
1. Outside MO1/MO2, verify cursor and taps/click release. In MO1 verify clockwise
   volume up, counterclockwise volume down, no cursor/scroll, and normal clicks.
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

### Native Secondary Tap (right click)

This branch adds explicit `secondary-tap-enable` to the physical `&glidepoint`
node in `cornecirque_right.overlay`. Cursor orientation, sensitivity, I2C,
Bluetooth settings, queues, keymap and circular scroll are unchanged.

The actual dependency is ShiniNet's existing `cirque-input-module`, pinned to
`16126b7b22363962a9114000a88b6bf6015ade4e`, with local Zephyr 3.5.0 / ZMK v0.3.
Unlike the proposed upstream-driver premise, this version already enables
secondary taps when neither `no-taps` nor `no-secondary-tap` is present. Simply
clearing the disable bit is therefore not proof of a new working corner gesture.

The maintained patch adds the boolean binding and configuration flag. Explicit
enablement overrides both disable properties so FeedConfig2 (0x05) bits 1 and 2
remain clear. Without the new property, existing behavior is retained.
PacketByte0 bit 1 already maps to `INPUT_BTN_1`, which ZMK's input listener maps
to mouse button index 1 (HID right button); bit 0 maps to `INPUT_BTN_0` (left).
The existing split transport carries type/code/value/sync to the central.

With explicit enablement, the patch synchronizes each changed button immediately,
before the existing movement rate limiter can return. This preserves distinct
press/release reports even without motion. When both native primary and secondary
bits appear in a packet, secondary takes precedence; no software gesture or
position recognizer is added. The existing listener and MO2 processor pass these
synced key events through, so clicks work on every layer including circular scroll.

Enable (the branch default):
```dts
&glidepoint {
    secondary-tap-enable;
};
```
Disable explicitly:
```dts
&glidepoint {
    /delete-property/ secondary-tap-enable;
    no-secondary-tap;
};
```
Removing only the enable property restores legacy behavior, which already
allows native secondary taps on this fork. No `data-mode` or
`primary-tap-enable` property is invented: this driver is already relative.

#### Reproducible builds

`patches/cirque-secondary-tap.patch` changes only the existing driver's binding,
configuration and button handling. No replacement driver or new module is added.
`scripts/prepare_secondary_tap.py` applies it to the pinned west dependency before
compilation, checks the revision, checks hunks, and safely accepts repeat runs.
It never resets local changes. Downloaded files are modified only by this
versioned patch mechanism, not manual edits. Run it again after `west update`.

Windows, with the installed local workspace:
```powershell
.\scripts\build-secondary-tap.ps1 -Side all
```
Other prepared west workspaces:
```sh
python3 /path/to/wcorne-trackpad/scripts/prepare_secondary_tap.py /path/to/workspace
# Then run the usual west build, with this repository as ZMK_EXTRA_MODULES.
```
The local reusable GitHub Actions workflow is copied from ZMK v0.3's user build
workflow with one preparation step after `west update`. The entry workflow calls
that local copy. The matrix, artifact export and upstream build behavior remain.
CI has not been run remotely for these uncommitted changes.

#### Validation and remaining hardware checks

Run `python tests/secondary_tap_test.py <workspace>` with GCC on PATH. It compiles
the actual patched packet/edge block with mock Zephyr input reporting and checks
all combinations of tap properties, primary/secondary press/release, repeated
taps, simultaneous bits and legacy behavior. `python tests/run_tests.py` covers
the circular-scroll regression suite. These are software tests, not BLE tests.

On the physical keyboard, test conventional tap, every corner, press/release,
rapid repeated taps, motion then tap, and clicks while MO1/MO2/conditional layer 3
are active. Check Windows context-menu behavior and that no button stays held,
both over USB and BLE. Compare cursor feel with the previous firmware.

The repository has `y-invert` and does not set `rotate-90`. These settings are
preserved. Swapping/inverting reported axes cannot be assumed to relocate a
native gesture region. Neither the physical top-right corner nor a relocation
mechanism has been verified. Record the full TM040040 suffix, clockwise versus
counterclockwise mounting, and which corner actually produces right click before
changing orientation. The CirquePinnacle library's hardware notes also distinguish
00/30 custom-configuration variants and their secondary-tap availability:
https://cirquepinnacle.readthedocs.io/en/latest/#model-labeling-scheme
No guarantee of top-right activation is made without testing this physical unit.

Mounting reported by the user: viewed from above, the flat-cable connector is
on the left. Use that as the reference when recording the four-corner test;
the full module suffix and physical secondary-tap sector remain unverified.

For a disabled-build regression, pass
`-DEXTRA_DTC_OVERLAY_FILE=/absolute/path/to/tests/secondary_disabled.overlay`
to the right-half build. Restore `-DEXTRA_DTC_OVERLAY_FILE=` afterward. The
fixture removes explicit enablement and sets the legacy disable property.

Local validation: both nice!nano v2 halves compile; the right half also compiles
with `tests/secondary_disabled.overlay`. Native-button unit tests, patch
idempotence and the circular-scroll regression suite pass. Existing dependency
warnings (including driver printf formatting) were not expanded into unrelated
changes. No physical tap/Windows BLE acceptance test or remote CI run yet.

### Layer 2 Home/End navigation

On layer 2, the keys immediately left/right of Up send Home and End directly,
replacing keypad 0 and keypad divide at those positions. Shift is not required.
Holding Shift with Home/End selects text to the start/end of the line in
applications that support these shortcuts.
Other layers retain their bindings; other held modifiers remain effective.


### Circular volume and reduced scroll sensitivity

MO2 now uses 30 degrees/tick instead of 15: half the scroll for the same rotation.
MO1 emits consumer Volume Up/Down taps at 45 degrees/step, at most one complete
press/release every 80 ms. The host controls the size of a volume step. Cursor
motion and native wheel are swallowed in both modes; taps still pass through.
MO2 wins when both layers are active (including the conditional layer 3).
Changing either layer invalidates angular history and pending movement, so a
partial scroll gesture cannot become a volume command. Without either layer,
the pointer works normally. Remaining whole/fractional rotation is retained
between samples and discarded on timeout or mode change. No acceleration added.

Automated tests verify half sensitivity, both volume directions, one matched
release per press, the 80 ms limit, cursor/wheel suppression, clicks and mode
priority. Physical volume behavior still requires testing on the connected host.

### MO0 Shift + trackpad drag

The physical left Shift in the base layer now uses `shift_drag` instead of `kp`.
Without pointer motion it still sends ordinary left Shift immediately, preserving
uppercase typing and shortcuts. Hold it before moving the trackpad to start a
left-button drag. After three net sensor counts of movement, the behavior sends
Shift release before mouse-down, avoiding Shift+click selection. Motion remains
relative and unchanged. Lift/reposition the finger as often as needed: the drag
ends on physical Shift release, even when the trackpad is stationary.

This behavior is exclusive to highest active layer 0. Entering another layer
releases its mouse-button reference and restores Shift if the key remains held.
MO1 volume, MO2 scroll and Shift+Home/End retain their behavior. During drag,
Shift is consumed for typing too. The other layers retain their ordinary Shift
bindings. This config wires the existing physical left Shift; an external USB
keyboard's Shift cannot arm the gesture.

A new gesture means at least 180 ms without nonzero relative motion. If the
finger was moving when Shift was pressed, the behavior waits for that gap before
arming. A stationary touch cannot be distinguished from no touch in relative
mode. `MOTION_THRESHOLD` (3 counts) and `MOTION_GAP_MS` (180 ms) are in
`src/shift_drag.c`. Native taps use ZMK's separate mouse-button reference counts,
so lifting the finger or a native tap release does not cancel this drag.

`tests/shift_drag_test.c` exercises the production behavior with mocked HID
reporting: normal Shift, movement threshold, gesture ordering, repositioning,
release without further input, tap references, layer exclusion and cancellation.
Run it with `python tests/run_tests.py`. Hardware acceptance: open Windows snipping,
release any unneeded shortcut modifiers, hold base Shift, select a large rectangle
using several finger strokes, then release Shift. Also verify normal Shift typing,
MO1/MO2 gestures and Shift+Home/End. Host/BLE timing still needs physical testing.

### MO0 Shift + tap: middle click

In the base layer, hold the physical left Shift and make a native primary tap
without starting a drag: this sends a middle-button click (for example, closing
a browser tab under the pointer). A primary tap without Shift remains a left
click. Native secondary/right taps keep their existing behavior.

Shift is released in the keyboard report before middle-down and restored after
middle-up if the key is still held. The button mapping is latched until the
native release, even if Shift is released/repressed or the layer changes during
the tap. Motion during that button pulse cannot also start a left drag. Once
movement has already triggered the three-count drag threshold, native taps do
not become middle clicks. Small finger jitter may require threshold calibration.
MO1 volume and MO2 scrolling retain their existing tap behavior.

The portable tests cover these transitions and verify that consumed native left
button events stop at the input processor. Build/flash the left-half firmware;
the right-half driver needs no further change from the secondary-tap version.
On hardware, verify a normal tap, Shift+tap on a disposable browser tab, early
Shift release, repeated taps, Shift+movement drag, and taps on MO1/MO2.

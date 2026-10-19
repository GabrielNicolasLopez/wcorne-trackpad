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

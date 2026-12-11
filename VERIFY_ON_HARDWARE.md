# Verify on hardware

Everything in this project has been checked on a PC: the pointing code
against simulated joystick readings, the USB requests as raw packets, and
the firmware with a full arm-none-eabi-gcc build. None of it has run on a
board yet. This list is what only the real hardware can show. Work through
it top to bottom the first time; each step assumes the ones before it
passed.

The firmware has no serial log: everything here is seen from the PC side
(`lsusb`, `dmesg`, `evtest` on Linux; Device Manager on Windows) or on the
LED.

Fill in the **Result** column as you go; the README's "Measured on the
board" table is filled from it.

## 1. Flash

| # | Do this | Expect | Result |
|---|---|---|---|
| 1.1 | `make -C firmware deps` then `make -C firmware` | `build/mouse.bin`, about 12 KB, no warnings | |
| 1.2 | Wire a USB-serial adapter (TX→PA10, RX→PA9, GND), BOOT0=1, reset, `make -C firmware flash` | stm32flash writes and verifies | |
| 1.3 | BOOT0=0, unplug the adapter, plug the Blue Pill's own USB into the PC | LED lights within a second | |

## 2. Enumeration (do each computer you have)

| # | Do this | Expect | Result |
|---|---|---|---|
| 2.1 | Linux: `lsusb` | `1209:0001 ... Blue Pill Joystick Mouse` | |
| 2.2 | Linux: `sudo dmesg \| tail` | `input: Embedded Lab Blue Pill Joystick Mouse` as a mouse; no `device descriptor read` errors | |
| 2.3 | Linux: `lsusb -v -d 1209:0001` | interface class 3, subclass 1, protocol 2; endpoint 0x81, 8 bytes, interval 1 | |
| 2.4 | Windows: Device Manager → Mice | "HID-compliant mouse", no yellow mark | |
| 2.5 | Press reset on the Blue Pill | the PC sees it leave and come back (the firmware holds D+ low 20 ms at start) | |
| 2.6 | If 2.1–2.4 fail on one PC but not another | likely the R10 problem: many Blue Pills have a 10 kΩ pull-up on D+ instead of 1.5 kΩ. Fix: solder a 1.8 kΩ resistor from PA12 to 3.3 V | |

## 3. Directions (the mounting of *your* joystick)

Run `sudo evtest`, pick the mouse, and push the stick each way, holding
the module with its pins pointing away from you.

| # | Push | Expect in evtest | Result |
|---|---|---|---|
| 3.1 | right | `REL_X` positive | |
| 3.2 | left | `REL_X` negative | |
| 3.3 | up (away from you) | `REL_Y` **negative** (screen up) | |
| 3.4 | down | `REL_Y` positive | |

If X and Y are swapped (pushing right moves the cursor up or down), set
`swap_xy` to `true` first. Then if a direction is backwards, set
`invert_x` or `invert_y`. All three are in `STICK_MOUNTING` in
`firmware/board.h`, read in that order. Rebuild, flash and repeat 3.1–3.4.

## 4. Rest point and drift

| # | Do this | Expect | Result |
|---|---|---|---|
| 4.1 | Plug in without touching the stick, then leave it for 10 min | the cursor never moves; evtest shows no events | |
| 4.2 | Plug in while pushing the stick slightly, let go after 3 s | cursor drifts (the wrong rest point was measured) | |
| 4.3 | Then let go and hold speed 2 s | 2 long LED blinks; drift stops | |
| 4.4 | Hold speed 2 s while moving the stick | no long blinks (re-centre cancelled) | |
| 4.5 | Unplug the VRx wire, re-plug the USB | LED blinks fast; left/right does nothing; up/down still works | |
| 4.6 | Reconnect VRx, hold speed 2 s | fast blinking stops; left/right works | |

## 5. Pointing feel

| # | Do this | Expect | Result |
|---|---|---|---|
| 5.1 | Push the stick slightly past the dead zone | a slow, steady crawl, no jumps | |
| 5.2 | Push fully right for 1 s (evtest: add up `REL_X`) | about 700–850 counts at normal speed | |
| 5.3 | Keep holding at the edge | after about 0.4 s it speeds up, to about twice as fast | |
| 5.4 | Move in a square, about 1 s per side, at the same push | the cursor ends near where it started | |
| 5.5 | Count events per second at full push (evtest timestamps) | about 700–800 per second at normal speed (the simulator sends 787), fewer with small pushes | |

## 6. Buttons

| # | Do this | Expect | Result |
|---|---|---|---|
| 6.1 | Press and release left, right, and the stick | `BTN_LEFT`, `BTN_RIGHT`, `BTN_MIDDLE` 1 then 0, once each (no double events) | |
| 6.2 | Click 20 times on a small icon while the cursor is still | the cursor never moves on a click | |
| 6.3 | Drag a window: hold left and push the stick | the window follows, drops on release | |
| 6.4 | Hold scroll, push up / down | `REL_WHEEL` positive / negative; page scrolls up / down; cursor still | |
| 6.5 | Hold scroll, push right / left | `REL_HWHEEL` positive / negative; page scrolls sideways | |
| 6.6 | Tap speed 3 times | LED blinks 3, 1, 2 times (fast, slow, normal); 5.2's count changes to match | |
| 6.7 | Press the speed button alone | evtest shows no button event for it | |

## 7. The PC's side

| # | Do this | Expect | Result |
|---|---|---|---|
| 7.1 | Reboot into the BIOS / UEFI setup | the mouse works there (boot protocol: buttons and pointer, no scroll) | |
| 7.2 | Back in the OS after 7.1 | scrolling works again (the BIOS's boot mode was reset) | |
| 7.3 | Put the PC to sleep, wake it | LED off while asleep, on after; pointing works without re-plugging (if the LED stays off, the wake-up is being missed: see "Suspend/resume" in docs/design.md) | |
| 7.4 | Hold left, sleep and wake the PC, release | no stuck button afterwards | |
| 7.5 | Try a USB hub and a front-panel port | works the same | |
| 7.6 | macOS / Android with a USB-OTG adapter, if you have one | pointer, clicks and scroll work | |

## 8. Tuning record

All the numbers are in `core/include/tuning.h`. Change one at a time, run
`make -C tests` (a scenario test may need its range updated, with a reason),
rebuild and flash.

| Complaint | Change |
|---|---|
| cursor creeps with the stick released | `STICK_DEADZONE` up (0.10 → 0.15) |
| small pushes do nothing for too long | `STICK_DEADZONE` down |
| too fast / too slow overall | `SPEED_SLOW_CPS`, `SPEED_NORMAL_CPS`, `SPEED_FAST_CPS` |
| fine positioning is twitchy | `CURVE_LINEAR` down (more of the cubic) |
| crossing the screen takes too long | `RIM_BOOST_MAX` up, or `RIM_DELAY_MS` down |
| a click still nudges the cursor | `CLICK_QUIET_MS` up (60 → 100) |
| double clicks from one press | `DEBOUNCE_MS` up (5 → 10) |
| scrolling too fast / slow | `SCROLL_MAX_NPS` |
| calibration never settles (always drifts after plug-in) | `STICK_CAL_MAX_SPREAD` up |

| Changed | From → to | Why | Result |
|---|---|---|---|
| | | | |

## 9. For the README

Copy these into the README's "Measured on the board" table: the drift
from 4.1, the counts from 5.2, the reports per second from 5.5, whether
5.4 closed, and every PC and OS that passed section 2.

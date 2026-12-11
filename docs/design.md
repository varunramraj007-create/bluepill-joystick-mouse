# Design: Blue Pill joystick mouse

A $3 STM32 "Blue Pill" and a $1 thumb joystick become a USB mouse. Plug
it into any computer and it works at once, with no driver and no pairing:
the stick moves the cursor, buttons click, and holding a button turns the
stick into a scroll wheel.

## Why

Project 9 (the air mouse) is a *Bluetooth* mouse on an ESP32. This one is
the other half of the same idea: a *wired USB* mouse, where the board is
the USB device and the computer is the host. It shows the parts of USB
that Bluetooth hides: descriptors, the HID report descriptor, the boot
protocol a BIOS uses, idle rates, suspend. It reuses the Blue Pill and
libopencm3 from project 3, so the toolchain is already known.

## Goals

- Plugs in and works as a standard mouse on Windows, Linux and macOS,
  and in a PC's BIOS/UEFI setup (HID boot protocol).
- Precise at small stick deflections, fast at full deflection, no cursor
  creep when the stick is released.
- Copes with real, cheap joystick modules: off-centre rest point,
  unequal travel each way, ADC noise.
- Every decision the firmware makes is plain C, tested on the laptop with
  sanitizers, before any hardware exists.

## Non-goals

- Bluetooth or wireless (project 9 covers that).
- Remote wake-up of a sleeping PC, keyboard functions, configuration
  software, saving settings to flash.
- A custom USB vendor/product ID: this uses the pid.codes test ID.

## Anti-goals (a failure even if it "works")

- The cursor drifts while nobody touches the stick.
- A click nudges the cursor (the thumb rests on the stick).
- The mouse stops working after the PC sleeps, or in the BIOS.

## Approaches considered

1. **libopencm3 + its USB device stack** (chosen). Project 3 already uses
   it on this board; it is small, register-level and readable, and the
   HID class glue is about 150 lines.
2. **STM32 HAL/CubeMX USB middleware.** Generated code, much larger, and
   ties the build to ST's IDE tooling. Nothing here needs it.
3. **TinyUSB.** A good stack with a ready HID class, but it would be a
   new dependency doing what 150 lines of glue do, and its F1 port needs
   the same libopencm3/CMSIS plumbing anyway.

## Hardware

| Part | Notes |
|------|-------|
| Blue Pill (STM32F103C8, 72 MHz, 64 KB flash, 20 KB RAM) | its micro-USB socket is the mouse cable |
| KY-023 style thumb joystick | two 10 kΩ pots + a push switch; **power it from 3.3 V**, not 5 V (the ADC reads 0–3.3 V) |
| 4 push buttons | to GND, internal pull-ups |

| Signal | Pin | Notes |
|--------|-----|-------|
| Stick X (VRx) | PA0 | ADC1 channel 0 |
| Stick Y (VRy) | PA1 | ADC1 channel 1 |
| Stick press (SW) | PB11 | middle click |
| Left button | PB12 | |
| Right button | PB13 | |
| Scroll button | PB14 | hold: the stick scrolls instead of pointing |
| Speed button | PB15 | tap: next speed; hold 2 s: re-centre |
| LED | PC13 | on-board, lit when low |
| USB D−/D+ | PA11/PA12 | the board's socket |

Many Blue Pills have a wrong 10 kΩ pull-up on D+ (R10) instead of 1.5 kΩ.
Most PCs still accept it; if one does not, the checklist says how to fix
it. The firmware pulls D+ low for 20 ms at start-up so every reset looks
like a fresh plug-in (as in project 3).

## The pointing pipeline (`core/`, plain C)

Every 1 ms:

1. **Read** both stick channels. Each is the mean of 4 ADC conversions,
   which cuts the noise in half.
2. **Calibrate** (`stick.c`). At power-up, with the stick untouched, 64
   samples give the rest point of each axis. If the readings spread by
   more than 2 % (the stick is being touched, or a wire floats), the
   64 samples start again; after 20 tries the last set is used anyway. A
   rest point outside 25–75 % of the range means a loose wire: that axis
   is switched off (it would otherwise drive the cursor to the edge) and
   the LED blinks fast until a re-centre finds it plausible. Travel is measured
   separately on each side of the rest point, because cheap modules rest
   off-centre: it starts at a cautious 80 % of the distance to the rail
   and grows whenever the stick goes further, so full deflection always
   reaches 1.0.
3. **Dead zone** (`stick.c`). The stick is a point (x, y) in −1..1. Inside
   a circle of radius 0.10 nothing moves; outside, the distance is
   rescaled so the output starts from zero rather than jumping. This is
   what stops drift: a released stick never rests exactly at its centre.
4. **Response curve** (`motion.c`). Speed = top speed × (0.25 m + 0.75 m³),
   where m is the deflection 0..1. Half deflection gives 22 % of top
   speed, so small pushes are precise.
5. **Rim boost** (`motion.c`). Holding the stick at the rim (m > 0.95) for
   0.4 s ramps speed up to 2× over the next 0.6 s, to cross a big screen
   quickly; it drops back as soon as the stick leaves the rim.
6. **Speed levels**: top speed 300, 700 or 1500 counts/s (slow, normal,
   fast; normal at start). A tap on the speed button moves to the next,
   and the LED blinks 1, 2 or 3 times.
7. **Sub-count accumulator**: reports carry whole counts, so fractions are
   kept and added to the next report; at most ±127 per report. A small
   push gives a steady slow crawl instead of nothing.
8. **Scroll mode**: while the scroll button is held, the pointer stops and
   the stick scrolls: up/down turns the wheel, left/right pans
   sideways, up to 20 notches per second with the same curve.

## Buttons (`buttons.c`)

Each input is sampled every 1 ms and debounced by an integrator: it must
read the same for 5 ms in a row to change. Button changes are sent at
once, even if nothing moves.

**Click quiet time.** Pressing a button makes the thumb push the stick a
little. For 60 ms after a left, right or middle button *first touches*
(the raw input, before debouncing, so the 5 ms debounce cannot leak a
nudge) or is released, the pointer is held still (scroll is not), so a
click lands where the cursor was.

**Speed button.** It acts on release: a tap (under 1 s) moves to the next
speed. Holding it 2 s with the stick untouched re-measures the rest
point (64 samples) and the LED gives two long blinks. "Untouched" means
the readings stayed within 2 % all through the hold, not that the stick
is inside the dead zone: the point of re-centring is to fix a rest point
that has shifted, which can sit outside the dead zone. Moving the stick
during the hold cancels it.

## USB (`hid.c` plain C, `firmware/usb_mouse.c` glue)

- Full-speed device, one interface: class HID, subclass 1 (boot),
  protocol 2 (mouse). One interrupt IN endpoint, 8 bytes, polled every
  1 ms. VID/PID 1209:0001 (pid.codes test ID); serial number from the
  chip's unique ID.
- **Report** (report protocol, 5 bytes, no report ID):
  `buttons (3 bits + 5 padding), X, Y, wheel, pan`, all signed 8-bit.
  Pan is a Consumer "AC Pan" item, which Windows, Linux and macOS all
  read as horizontal scroll.
- **Boot protocol**: the BIOS asks for it with SET_PROTOCOL(0). A boot
  mouse report is `buttons, X, Y`: exactly the first 3 bytes of ours, so
  in boot mode only those are sent and scrolling is skipped.
- **Class requests**: GET_REPORT, GET/SET_IDLE, GET/SET_PROTOCOL, and
  the report descriptor itself. These are decided in `hid.c` from the raw
  8-byte setup packet, so every case is tested on the laptop.
- **Idle rate**: 0 by default (send only on change). If the host sets an
  idle rate, a report with the buttons still held and no motion is
  repeated at that period (repeating the motion would move the cursor
  twice). GET_REPORT answers with the same.
- **When to send**: when there is motion, scroll or a button change, and
  only after the previous report has been collected (the endpoint is
  free). Counts keep collecting in the accumulator meanwhile, so nothing
  is lost; at most ±127 waits.
- **Suspend/resume**: when the PC sleeps, the bus suspends; reports stop
  and the LED goes off. Waking is noticed by the wake-up flag or by the
  first start-of-frame packet (libopencm3 does not put the USB block into
  suspend mode, so the wake-up flag alone may never come). On resume, and
  after every new configuration, the buttons are re-sent so a button held
  across sleep or a re-plug is not "stuck".
- **Re-plug**: a bus reset forgets the protocol (back to report) and the
  idle rate, as the HID spec requires.

## LED

| LED | Meaning |
|-----|---------|
| off | not connected, or the PC is asleep |
| on | working |
| 1/2/3 short blinks | speed changed to slow/normal/fast |
| 2 long blinks | re-centred |
| fast blink (5 Hz) | a stick axis looked unplugged at start-up and is switched off; hold the speed button 2 s to re-centre |

## Timing and memory

SysTick counts milliseconds; the main loop serves USB continuously and
runs the pipeline once for every millisecond that has passed (catching
up if it fell behind). The pipeline is about 40
soft-float operations (the M3 has no FPU), roughly 5 000 cycles or 70 µs:
7 % of the CPU (an estimate, to be measured on the board). The build uses
about 12 KB of the 64 KB flash and 0.7 KB of the 20 KB RAM, plus the
stack; `make size` prints the current numbers.

## Testing on the laptop

- **Unit tests** for every module in `core/`, with AddressSanitizer and
  UBSan, and line/branch coverage.
- **HID descriptor check**: a small parser in the tests walks the report
  descriptor item by item, checks that collections are balanced and that
  it describes exactly 40 bits, the first 24 matching the boot mouse
  layout.
- **USB request tests**: raw setup packets as the PC would send them
  (Linux, Windows and BIOS sequences), and the answers.
- **Thumb scripts**: a generator turns scripted stick motions into ADC
  readings, with an off-centre module, unequal travel, noise and a
  thumb that wobbles on clicks. Scenarios: released, gentle pushes,
  full pushes, a circle, rim boost, scroll, clicks, speed change,
  re-centre, unplugged stick.
- **Replay** (`host/replay`): the same pipeline on the PC, writing the
  cursor path as CSV and an SVG picture.
- **Mutation checks**: break each key safeguard (dead zone, click quiet
  time, boot-protocol trimming, per-side travel, ...) and confirm a test
  fails.
- **Firmware build** with arm-none-eabi-gcc and warnings as errors, in CI.

What cannot be checked without the board is in `VERIFY_ON_HARDWARE.md`.

## Layout

```
core/include, core/src   pipeline, buttons, HID (no hardware calls)
firmware/                Blue Pill: main loop, ADC, GPIO, USB glue, LED
host/                    thumb scripts, simulator, replay tool
tests/                   unit and scenario tests
docs/                    this design, replay pictures
```

# Blue Pill Joystick Mouse

[![CI](https://github.com/varunramraj007-create/bluepill-joystick-mouse/actions/workflows/ci.yml/badge.svg)](https://github.com/varunramraj007-create/bluepill-joystick-mouse/actions/workflows/ci.yml)
![MCU](https://img.shields.io/badge/MCU-STM32F103C8-blue)
![License](https://img.shields.io/badge/license-MIT-green)

A Blue Pill board and a thumb joystick become a plain USB mouse. Push the
stick and the cursor moves: a little push crawls, a full push crosses the
screen. Four buttons are left, right, scroll and speed, and pressing the
stick is the middle click. It is an ordinary USB mouse, so it needs no
driver. It even works in a PC's BIOS setup screen.

> **Status: checked on a PC, not yet on a board.** The pointing code is
> tested against simulated joystick readings (an off-centre, lopsided
> module, ADC noise, a lagging thumb and a stick that wobbles when you
> click), the USB requests are tested as raw packets, and the firmware
> builds cleanly with arm-none-eabi-gcc. What only a board can show is
> listed in [VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md), and the
> [measured results](#measured-on-the-board) stay empty until then.

## What the cursor does

These pictures come from the replay tool. A scripted thumb movement is
turned into the ADC readings a cheap joystick module would give, then run
through the same code the firmware runs:

| Stick at 70 %: right, down, left, up, 1 s each | Stirring a circle at 70 % | Drag: hold left, push right |
|---|---|---|
| ![square](docs/replay/square.svg) | ![circle](docs/replay/circle.svg) | ![drag](docs/replay/drag.svg) |

The square closes within 2 counts even though the simulated module rests
off-centre and reaches 90 % on one side and 97 % on the other. That is
because travel is measured separately on each side of the rest point.

## How it works

Every 1 ms one reading goes through [`core/`](core), plain C that runs the
same on the PC and on the STM32:

```
ADC, 4 samples averaged
  -> calibrate      rest point measured at power-up (stick untouched);
                    travel learned separately on each side, as it is used
  -> dead zone      round, 10 %, output rescaled to start from zero
  -> curve          speed = top x (0.25 m + 0.75 m^3): precise small pushes
  -> rim boost      held at the edge for 0.4 s: up to 2x faster
  -> speed level    300 / 700 / 1500 counts per second (speed button)
  -> accumulator    carries fractions of a count; at most +-127 per report
  -> HID report     buttons, X, Y, wheel, horizontal pan over USB, 1 ms polling
```

Buttons are debounced (5 ms), and for 60 ms after a click the pointer is
held still, so the stick's wobble does not move the click.

The full reasoning, including the approaches considered and rejected, is in
[docs/design.md](docs/design.md).

## Parts and wiring

| Part | Notes |
|---|---|
| Blue Pill (STM32F103C8) | its micro-USB socket is the mouse cable |
| KY-023 thumb joystick module | **power it from 3.3 V, not 5 V** |
| 4 push buttons | each from the pin to GND (internal pull-ups) |
| USB-serial adapter or ST-Link | for flashing, once |

| Signal | Blue Pill pin |
|---|---|
| Joystick +5V pin | **3.3** |
| Joystick GND | G |
| Joystick VRx | **PA0** |
| Joystick VRy | **PA1** |
| Joystick SW (press = middle click) | **PB11** |
| Left button | **PB12** |
| Right button | **PB13** |
| Scroll button (hold) | **PB14** |
| Speed button | **PB15** |

The on-board LED (PC13) shows the state. If the cursor goes the wrong way,
change `STICK_MOUNTING` in [`firmware/board.h`](firmware/board.h);
[VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md) step 3 shows how.

## Build and flash

On Ubuntu or WSL:

```powershell
wsl sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi make git python3 stm32flash
```

```powershell
wsl make -C firmware deps
```

```powershell
wsl make -C firmware
```

`make deps` downloads [libopencm3](https://github.com/libopencm3/libopencm3)
at a fixed commit and builds it (once). `make` writes `firmware/build/mouse.bin`.

**Flash with a USB-serial adapter:** adapter TX to PA10, RX to PA9, GND
to G, set the BOOT0 jumper to 1, press reset, then:

```powershell
wsl make -C firmware flash PORT=/dev/ttyUSB0
```

Set BOOT0 back to 0 and press reset. (From WSL the adapter must be passed
through with `usbipd`; or use the
[STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html)
on Windows with `mouse.bin` at 0x08000000.)

**Or with an ST-Link:** `make -C firmware flash-stlink`.

## Using it

1. **Plug it in without touching the stick.** For the first moment it
   measures where the stick rests. If you are touching it, it tries again
   for about a second, then uses what it has. If the cursor then drifts,
   see step 6.
2. **Point** with the stick. Hold it at the edge to speed up.
3. Press the **buttons** to click. Press the stick for a middle click.
4. **Scroll:** hold the scroll button and push the stick up/down to scroll,
   left/right to scroll sideways.
5. **Speed:** tap the speed button for the next speed:
   normal → fast → slow → normal. The LED blinks 1 (slow), 2 (normal) or 3 (fast) times.
6. **Drifting?** Let go of the stick and hold the speed button for 2 s.
   It measures the rest point again and the LED gives two long blinks.

| LED | Meaning |
|---|---|
| off | not connected, or the PC is asleep |
| on | working |
| 1, 2 or 3 short blinks | speed is now slow, normal or fast |
| 2 long blinks | re-centred |
| fast blink | a stick wire looks loose, so that direction is switched off; fix the wire, then hold speed 2 s |

## Testing (no hardware needed)

On Ubuntu or WSL:

```powershell
wsl make -C tests
```

```powershell
wsl make -C host run
```

`make -C tests` builds 7 test programs with AddressSanitizer and UBSan:

- unit tests for each part: stick calibration, curve and accumulator,
  debouncing, LED patterns, the mouse logic
- **USB tests:** a small parser walks the HID report descriptor item by
  item (balanced collections, exactly 40 bits, the first 24 matching the
  boot mouse layout), and raw setup packets are sent as Linux, Windows
  and a BIOS would send them
- **scenario tests**, which check what a user would notice, each with 4
  noise seeds:

| Scenario | Checked |
|---|---|
| hands off for 10 s | no reports at all |
| gentle 30 % push for 2 s | a steady crawl of 85–100 counts, no vertical drift |
| full push 1 s, then held at the rim | 760–900 counts; the second second at least 1.5× faster |
| square, 1 s per side | closes within 5 counts; width and height within 3 % |
| circle | width and height within 5 % |
| scroll held | wheel and pan 9–12 notches each, pointer does not move |
| 5 clicks, each wobbling the stick | zero motion; exactly 10 button reports (no bounce) |
| drag | button held, moves right, exactly 2 button reports |
| speed tap, then full push | fast speed (over 600 counts in 0.5 s); the speed button is not a click |
| thumb on the stick at power-up | it drifts; after a 2 s re-centre, no reports for 5 s |
| VRx wire loose | that axis is switched off (no motion), the other still works |

The tests were also checked against 14 deliberate breakages, each of
which made at least one test fail: no dead zone, no click quiet time,
the quiet time starting after the debounce, 5-byte reports in boot mode,
the same travel on both sides, no stillness check at calibration, a
loose axis kept on, re-centring with the stick moving, no rim boost, no
re-send after sleep, boot mode surviving a bus reset, no backlog cap,
no debounce, and idle repeats that re-send the last motion. A test that
cannot fail proves nothing.

`make -C tests coverage` (needs gcovr) reports 100 % of lines and 95 % of
branches in `core/`. The USB glue in `firmware/usb_mouse.c` is not
covered by tests; [VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md)
sections 2 and 7 check it on the board.

`make -C host run` prints what each scenario does to the cursor, and
`host/replay NAME` writes its cursor path as CSV and SVG.

## Tuning

Every number that shapes the feel is in
[`core/include/tuning.h`](core/include/tuning.h), with its reason. They
are first guesses, checked on simulated readings only.
[VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md) section 8 says which number
to change for which complaint.

## Measured on the board

To be filled in from [VERIFY_ON_HARDWARE.md](VERIFY_ON_HARDWARE.md):

| Measured | Value |
|---|---|
| Cursor drift with the stick released, 10 min | _TBD_ |
| Counts per second at full push (normal speed) | _TBD_ |
| Reports per second at full push | _TBD_ |
| Square test: does it close? | _TBD_ |
| Works with | _TBD_ |

Build size (arm-none-eabi-gcc 14.2, `-Os`): 12.2 KB of the 64 KB flash,
0.7 KB of the 20 KB RAM plus the stack.

## Project layout

```
core/                  plain C: stick calibration, pointing, buttons, HID reports
                       and USB requests, LED patterns (no hardware calls)
firmware/              Blue Pill: main loop, ADC, buttons, USB glue (libopencm3)
host/                  thumb simulator, scenarios, replay tool
tests/                 unit and scenario tests
docs/design.md         the design and the reasons behind it
VERIFY_ON_HARDWARE.md  the checklist for the first board session
```

## Limits

- **A joystick is not a desk mouse.** It sets the cursor's speed, not its
  position, so fine work is slower than with a real mouse.
- **USB ID 1209:0001** is the pid.codes test ID, fine for personal use.
  Anything sold or shared widely needs its own ID.
- **3.3 V only.** A module powered from 5 V would read past the ADC's range.

## License

MIT, see [LICENSE](LICENSE).

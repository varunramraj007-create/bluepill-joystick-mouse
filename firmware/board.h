/*
 * board.h - which Blue Pill pin is connected to what.
 *
 * If you move a wire, change it here and in README.md.
 *
 *   PA0   joystick VRx (ADC1 channel 0)   - module powered from 3.3 V!
 *   PA1   joystick VRy (ADC1 channel 1)
 *   PB11  joystick SW (press: middle click)  \
 *   PB12  left button                         |  to GND when pressed,
 *   PB13  right button                        |  internal pull-ups
 *   PB14  scroll button (hold)                |
 *   PB15  speed button                       /
 *   PC13  on-board LED (lit when the pin is LOW)
 *   PA11  USB D-  \  wired to the micro-USB socket on the board.
 *   PA12  USB D+  /  Do not connect anything else to these two.
 */
#ifndef BOARD_H
#define BOARD_H

#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>

#define STICK_PORT       GPIOA
#define STICK_X_PIN      GPIO0
#define STICK_Y_PIN      GPIO1
#define STICK_X_CHANNEL  0
#define STICK_Y_CHANNEL  1

#define BUTTON_PORT      GPIOB
#define BUTTON_MIDDLE    GPIO11
#define BUTTON_LEFT      GPIO12
#define BUTTON_RIGHT     GPIO13
#define BUTTON_SCROLL    GPIO14
#define BUTTON_SPEED     GPIO15
#define BUTTON_PINS      (BUTTON_MIDDLE | BUTTON_LEFT | BUTTON_RIGHT | BUTTON_SCROLL | BUTTON_SPEED)

#define LED_PORT         GPIOC
#define LED_PIN          GPIO13

#define USB_DP_PORT      GPIOA
#define USB_DP_PIN       GPIO12

/* How the joystick module is mounted. KY-023 modules usually read higher
 * towards the pins' side; flip these if the cursor goes the wrong way
 * (VERIFY_ON_HARDWARE.md, step 3). Fields: swap_xy, invert_x, invert_y. */
#define STICK_MOUNTING   { false, false, false }

#endif

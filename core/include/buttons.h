/* buttons.h - debounced buttons.
 *
 * Inputs are given as a bit mask of pressed buttons (the firmware turns
 * the active-low pins into this). Each must read the same for DEBOUNCE_MS
 * samples in a row to change state.
 *
 * Plain C, no hardware calls: unit-tested on the PC.
 */
#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

/* The first three match the HID button bits. */
#define BTN_LEFT    0x01u
#define BTN_RIGHT   0x02u
#define BTN_MIDDLE  0x04u
#define BTN_SCROLL  0x08u
#define BTN_SPEED   0x10u
#define BTN_COUNT   5
#define BTN_CLICKS  (BTN_LEFT | BTN_RIGHT | BTN_MIDDLE)

typedef struct {
    uint8_t state;                  /* debounced: pressed bits      */
    uint8_t count[BTN_COUNT];       /* samples disagreeing in a row */
} buttons_t;

void buttons_init(buttons_t *b);

/* One sample (1 ms). Returns the bits that changed state. */
uint8_t buttons_update(buttons_t *b, uint8_t pressed);

#endif

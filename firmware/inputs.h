/* inputs.h - the joystick's two pots (ADC) and the five buttons (GPIO). */
#ifndef INPUTS_H
#define INPUTS_H

#include <stdint.h>

void inputs_init(void);

/* Mean of ADC_OVERSAMPLE conversions of each axis, 0..4095. */
void inputs_read_stick(uint16_t *x, uint16_t *y);

/* BTN_* bits (buttons.h), 1 = pressed. Not debounced. */
uint8_t inputs_read_buttons(void);

void led_set(int on);

#endif

/*
 * clock.h - run the chip at 72 MHz and count milliseconds.
 */
#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

/* 8 MHz crystal -> PLL -> 72 MHz CPU, 48 MHz USB, 12 MHz ADC.
 * Also starts SysTick: an interrupt every 1 ms. */
void clock_setup(void);

/* Milliseconds since clock_setup(). Wraps after about 49 days. */
uint32_t millis(void);

/* Busy-wait. Never use this in a USB program's main loop:
 * while you wait, USB is not served. */
void delay_ms(uint32_t ms);

/* True once `period_ms` has passed since *last; then moves *last forward.
 * The non-blocking way to "do something every N ms". */
int every_ms(uint32_t *last, uint32_t period_ms);

#endif

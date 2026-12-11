/* led.h - what the on-board LED shows (see docs/design.md).
 *
 * Plain C, no hardware calls: unit-tested on the PC.
 */
#ifndef LED_H
#define LED_H

#include <stdbool.h>
#include <stdint.h>

#define LED_SHORT_ON_MS   120u
#define LED_SHORT_OFF_MS  180u
#define LED_LONG_ON_MS    500u
#define LED_LONG_OFF_MS   300u
#define LED_LEAD_MS       400u      /* dark before a blink sequence  */
#define LED_FAST_HALF_MS  100u      /* 5 Hz: an axis is missing      */

typedef struct {
    bool connected;                 /* configured and not suspended  */
    bool axis_missing;
} led_inputs_t;

typedef struct {
    uint8_t  blinks;                /* left in the current sequence  */
    bool     long_blinks;
    uint32_t t_ms;                  /* time within the sequence      */
    uint32_t clock_ms;
} led_t;

void led_init(led_t *l);

/* Queue count blinks (replaces a sequence in progress). */
void led_blink(led_t *l, uint8_t count, bool long_blinks);

/* Every tick: returns true when the LED should be lit. */
bool led_update(led_t *l, const led_inputs_t *in, uint32_t dt_ms);

#endif

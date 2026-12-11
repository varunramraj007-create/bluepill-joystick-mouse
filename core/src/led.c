/* led.c - LED patterns (see led.h). */
#include "led.h"

#include <string.h>

void led_init(led_t *l)
{
    memset(l, 0, sizeof(*l));
}

void led_blink(led_t *l, uint8_t count, bool long_blinks)
{
    l->blinks = count;
    l->long_blinks = long_blinks;
    l->t_ms = 0;
}

/* Dark lead-in (so blinks show on a steadily lit LED), then the blinks. */
static bool sequence_level(led_t *l, uint32_t dt_ms)
{
    uint32_t on = l->long_blinks ? LED_LONG_ON_MS : LED_SHORT_ON_MS;
    uint32_t period = on + (l->long_blinks ? LED_LONG_OFF_MS : LED_SHORT_OFF_MS);
    uint32_t t = l->t_ms;

    l->t_ms += dt_ms;
    if (l->t_ms >= LED_LEAD_MS + l->blinks * period) {
        l->blinks = 0;                  /* this was the last tick of it */
    }
    return t >= LED_LEAD_MS && (t - LED_LEAD_MS) % period < on;
}

bool led_update(led_t *l, const led_inputs_t *in, uint32_t dt_ms)
{
    uint32_t c = l->clock_ms;
    bool lit = true;

    l->clock_ms += dt_ms;
    if (in->axis_missing) {
        lit = (c / LED_FAST_HALF_MS) % 2u == 0u;
    }
    if (l->blinks > 0) {
        lit = sequence_level(l, dt_ms);
    }
    return in->connected && lit;
}

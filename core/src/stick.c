/* stick.c - rest point, per-side travel and dead zone (see stick.h). */
#include "stick.h"

#include <math.h>
#include <string.h>

#include "tuning.h"

static void cal_reset(stick_t *s)
{
    s->sum_x = 0;
    s->sum_y = 0;
    s->n = 0;
    s->min_x = UINT16_MAX;
    s->min_y = UINT16_MAX;
    s->max_x = 0;
    s->max_y = 0;
}

void stick_init(stick_t *s, const stick_cfg_t *cfg)
{
    memset(s, 0, sizeof(*s));
    s->cfg = *cfg;
    stick_begin_cal(s);
}

void stick_begin_cal(stick_t *s)
{
    s->ready = false;
    s->tries = 0;
    cal_reset(s);
}

/* A rest point outside the middle half means a loose wire (or a module
 * wired to 5 V): the axis is switched off rather than driving the cursor. */
static axis_cal_t axis_from_rest(float rest)
{
    axis_cal_t a;

    a.enabled = rest >= (float)STICK_REST_MIN && rest <= (float)STICK_REST_MAX;
    a.rest = a.enabled ? rest : (float)ADC_MID;
    a.neg_span = STICK_TRAVEL_START * a.rest;
    a.pos_span = STICK_TRAVEL_START * ((float)ADC_MAX - a.rest);
    return a;
}

static void track(uint16_t v, uint16_t *lo, uint16_t *hi)
{
    *lo = v < *lo ? v : *lo;
    *hi = v > *hi ? v : *hi;
}

static void cal_add(stick_t *s, uint16_t x, uint16_t y)
{
    s->sum_x += x;
    s->sum_y += y;
    track(x, &s->min_x, &s->max_x);
    track(y, &s->min_y, &s->max_y);
    if (++s->n < STICK_CAL_SAMPLES) {
        return;
    }
    bool steady = (uint16_t)(s->max_x - s->min_x) <= STICK_CAL_MAX_SPREAD &&
                  (uint16_t)(s->max_y - s->min_y) <= STICK_CAL_MAX_SPREAD;
    if (!steady && ++s->tries < STICK_CAL_MAX_TRIES) {
        cal_reset(s);                   /* touched: start the block again */
        return;
    }
    s->x = axis_from_rest((float)s->sum_x / (float)s->n);
    s->y = axis_from_rest((float)s->sum_y / (float)s->n);
    s->ready = true;
}

/* -1..1 on each side of the rest point; the span grows if the stick goes
 * further than ever before, so full deflection always reaches 1. */
static float axis_norm(axis_cal_t *a, uint16_t raw)
{
    if (!a->enabled) {
        return 0.0f;
    }
    float d = (float)raw - a->rest;

    if (d >= 0.0f) {
        a->pos_span = d > a->pos_span ? d : a->pos_span;
        return d / a->pos_span;
    }
    a->neg_span = -d > a->neg_span ? -d : a->neg_span;
    return d / a->neg_span;
}

vec2_t stick_deadzone(vec2_t v)
{
    float r = sqrtf(v.x * v.x + v.y * v.y);

    if (r <= STICK_DEADZONE) {
        return (vec2_t){ 0.0f, 0.0f };
    }
    float out = ((r < 1.0f ? r : 1.0f) - STICK_DEADZONE) / (1.0f - STICK_DEADZONE);
    float k = out / r;

    return (vec2_t){ v.x * k, v.y * k };
}

static void mount(const stick_cfg_t *c, uint16_t *x, uint16_t *y)
{
    uint16_t a = *x > ADC_MAX ? (uint16_t)ADC_MAX : *x;
    uint16_t b = *y > ADC_MAX ? (uint16_t)ADC_MAX : *y;

    *x = c->swap_xy ? b : a;
    *y = c->swap_xy ? a : b;
    *x = c->invert_x ? (uint16_t)(ADC_MAX - *x) : *x;
    *y = c->invert_y ? (uint16_t)(ADC_MAX - *y) : *y;
}

bool stick_update(stick_t *s, uint16_t raw_x, uint16_t raw_y, vec2_t *out)
{
    *out = (vec2_t){ 0.0f, 0.0f };
    mount(&s->cfg, &raw_x, &raw_y);
    if (!s->ready) {
        cal_add(s, raw_x, raw_y);
        return false;
    }
    *out = stick_deadzone((vec2_t){ axis_norm(&s->x, raw_x), axis_norm(&s->y, raw_y) });
    return true;
}

bool stick_ready(const stick_t *s)
{
    return s->ready;
}

bool stick_axis_missing(const stick_t *s)
{
    return s->ready && (!s->x.enabled || !s->y.enabled);
}

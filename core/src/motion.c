/* motion.c - response curve, rim boost, sub-count accumulator. */
#include "motion.h"

#include "tuning.h"

float motion_curve(float m)
{
    if (m <= 0.0f) {
        return 0.0f;
    }
    if (m >= 1.0f) {
        return 1.0f;
    }
    return CURVE_LINEAR * m + (1.0f - CURVE_LINEAR) * m * m * m;
}

float motion_top_cps(speed_t s)
{
    switch (s) {
    case SPEED_SLOW:
        return SPEED_SLOW_CPS;
    case SPEED_FAST:
        return SPEED_FAST_CPS;
    default:
        return SPEED_NORMAL_CPS;
    }
}

void rim_reset(rim_t *r)
{
    r->at_rim_ms = 0;
}

float rim_boost(rim_t *r, float m, uint32_t dt_ms)
{
    const uint32_t full = RIM_DELAY_MS + RIM_RAMP_MS;

    if (m < RIM_LEVEL) {
        r->at_rim_ms = 0;
        return 1.0f;
    }
    r->at_rim_ms = r->at_rim_ms + dt_ms < full ? r->at_rim_ms + dt_ms : full;
    if (r->at_rim_ms <= RIM_DELAY_MS) {
        return 1.0f;
    }
    float f = (float)(r->at_rim_ms - RIM_DELAY_MS) / (float)RIM_RAMP_MS;

    return 1.0f + (RIM_BOOST_MAX - 1.0f) * f;
}

void accum_clear(accum_t *a)
{
    a->rem = 0.0f;
}

void accum_add(accum_t *a, float counts)
{
    const float cap = (float)ACCUM_MAX_BACKLOG;
    float r = a->rem + counts;

    a->rem = r > cap ? cap : (r < -cap ? -cap : r);
}

int8_t accum_take(accum_t *a)
{
    int whole = (int)a->rem;            /* towards zero: the rest waits */

    whole = whole > REPORT_MAX_COUNT ? REPORT_MAX_COUNT : whole;
    whole = whole < -REPORT_MAX_COUNT ? -REPORT_MAX_COUNT : whole;
    a->rem -= (float)whole;
    return (int8_t)whole;
}

/* thumb.c - pretend joystick module and thumb (see thumb.h). */
#include "thumb.h"

#include <math.h>

#include "buttons.h"
#include "tuning.h"

#define THUMB_TAU_MS     30.0f      /* how quickly the thumb gets there */
#define WOBBLE_PUSH      0.22f      /* a click pushes the stick this far */
#define WOBBLE_TAU_MS    25.0f
#define BOUNCE_MS        3u
#define ADC_OVERSAMPLE   4

module_t module_typical(void)
{
    module_t m = {
        .rest_x = 1930.0f, .rest_y = 2165.0f,
        .reach_pos_x = 0.90f, .reach_neg_x = 0.97f,
        .reach_pos_y = 0.95f, .reach_neg_y = 0.88f,
        .noise_counts = 6.0f,
    };
    return m;
}

void thumb_init(thumb_t *t, const module_t *m, uint32_t seed)
{
    t->m = *m;
    t->x = t->y = 0.0f;
    t->wobble = 0.0f;
    t->buttons = 0;
    t->changing = 0;
    t->bounce_left = 0;
    t->rng = seed ? seed : 1u;
}

static uint32_t next(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

float thumb_gauss(uint32_t *rng)
{
    /* sum of 12 uniforms: close enough to a unit normal for noise */
    float sum = 0.0f;

    for (int i = 0; i < 12; i++) {
        sum += (float)(next(rng) & 0xFFFFu) / 65536.0f;
    }
    return sum - 6.0f;
}

static uint16_t reading(thumb_t *t, float rest, float pos, float reach_pos, float reach_neg)
{
    float span = pos >= 0.0f ? ((float)ADC_MAX - rest) * reach_pos : rest * reach_neg;
    float sum = 0.0f;

    for (int i = 0; i < ADC_OVERSAMPLE; i++) {
        sum += rest + pos * span + t->m.noise_counts * thumb_gauss(&t->rng);
    }
    float v = roundf(sum / ADC_OVERSAMPLE);
    return (uint16_t)(v < 0.0f ? 0.0f : (v > (float)ADC_MAX ? (float)ADC_MAX : v));
}

static float clamp1(float v)
{
    return v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v);
}

void thumb_step(thumb_t *t, float tx, float ty, uint8_t buttons, uint16_t *raw_x,
                uint16_t *raw_y, uint8_t *pressed)
{
    const float k = 1.0f - expf(-1.0f / THUMB_TAU_MS);

    if (buttons != t->buttons) {
        t->changing = buttons ^ t->buttons;
        t->bounce_left = BOUNCE_MS;
        t->buttons = buttons;
        if (t->changing & BTN_CLICKS) {
            t->wobble = WOBBLE_PUSH;        /* pressing pushes the stick down */
        }
    }
    t->x += (tx - t->x) * k;
    t->y += (ty - t->y) * k;
    t->wobble *= expf(-1.0f / WOBBLE_TAU_MS);

    float y = clamp1(t->y + t->wobble);
    *raw_x = reading(t, t->m.rest_x, clamp1(t->x), t->m.reach_pos_x, t->m.reach_neg_x);
    *raw_y = reading(t, t->m.rest_y, y, t->m.reach_pos_y, t->m.reach_neg_y);

    *pressed = buttons;
    if (t->bounce_left > 0) {               /* contacts chatter for a moment */
        t->bounce_left--;
        *pressed ^= (next(&t->rng) & 1u) ? t->changing : 0u;
    }
}

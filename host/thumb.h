/* thumb.h - a pretend joystick module and the thumb on it.
 *
 * The module is the cheap kind: it rests off-centre, reaches the two ends
 * of each axis unequally, and the ADC adds noise. The thumb follows its
 * target with a short lag, pushes the stick a little whenever a button is
 * pressed or released (the wobble that click quiet time exists for), and
 * the button contacts bounce for a couple of milliseconds.
 */
#ifndef THUMB_H
#define THUMB_H

#include <stdint.h>

typedef struct {
    float rest_x, rest_y;               /* ADC counts at rest                */
    float reach_pos_x, reach_neg_x;     /* fraction of the way to each rail  */
    float reach_pos_y, reach_neg_y;
    float noise_counts;                 /* std dev per conversion            */
} module_t;

/* Off-centre and lopsided, like a real KY-023. */
module_t module_typical(void);

typedef struct {
    module_t m;
    float    x, y;                      /* where the thumb holds the stick   */
    float    wobble;                    /* extra push from a click, decays   */
    uint8_t  buttons;                   /* what the thumb means to press     */
    uint8_t  changing;                  /* bits that just changed: bouncing  */
    uint8_t  bounce_left;
    uint32_t rng;
} thumb_t;

void thumb_init(thumb_t *t, const module_t *m, uint32_t seed);

/* Move 1 ms towards (tx, ty) (screen convention, -1..1) with these buttons
 * held; returns the readings the firmware would see. */
void thumb_step(thumb_t *t, float tx, float ty, uint8_t buttons, uint16_t *raw_x,
                uint16_t *raw_y, uint8_t *pressed);

float thumb_gauss(uint32_t *rng);

#endif

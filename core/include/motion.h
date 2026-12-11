/* motion.h - stick deflection to cursor counts.
 *
 * Plain C, no hardware calls: unit-tested on the PC.
 */
#ifndef MOTION_H
#define MOTION_H

#include <stdint.h>

typedef enum {
    SPEED_SLOW,
    SPEED_NORMAL,
    SPEED_FAST,
    SPEED_COUNT
} speed_t;

/* Response curve: 0..1 deflection to 0..1 of top speed. Gentle near the
 * centre for precision, steep near the rim. */
float motion_curve(float m);

float motion_top_cps(speed_t s);

/* Rim boost: returns a speed multiplier, 1..RIM_BOOST_MAX. */
typedef struct {
    uint32_t at_rim_ms;
} rim_t;

void  rim_reset(rim_t *r);
float rim_boost(rim_t *r, float m, uint32_t dt_ms);

/* Sub-count accumulator: reports carry whole counts, the rest waits. */
typedef struct {
    float rem;
} accum_t;

void   accum_clear(accum_t *a);
void   accum_add(accum_t *a, float counts);
int8_t accum_take(accum_t *a);       /* whole counts, at most +-127 */

#endif

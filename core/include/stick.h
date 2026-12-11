/* stick.h - turns two raw ADC readings into a stick position.
 *
 * Output: a point (x, y) in the unit disc, screen convention: +x right,
 * +y down. (0, 0) inside the dead zone.
 *
 * At start (and on re-centre) the first STICK_CAL_SAMPLES readings, taken
 * with the stick untouched, give each axis's rest point. Travel is learned
 * separately on each side of the rest point, because cheap modules rest
 * off-centre and do not reach both rails equally.
 *
 * Plain C, no hardware calls: unit-tested on the PC.
 */
#ifndef STICK_H
#define STICK_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float x, y;
} vec2_t;

/* How the module is mounted (from board.h). */
typedef struct {
    bool swap_xy;       /* the module's X pot drives screen Y */
    bool invert_x;      /* higher reading = further LEFT      */
    bool invert_y;      /* higher reading = further UP        */
} stick_cfg_t;

typedef struct {
    float rest;
    float neg_span;     /* counts from rest to full deflection, each side */
    float pos_span;
    bool  enabled;      /* false: a loose wire, this axis is ignored */
} axis_cal_t;

typedef struct {
    stick_cfg_t cfg;
    axis_cal_t  x, y;
    /* calibration in progress */
    uint32_t    sum_x, sum_y;
    uint16_t    min_x, max_x, min_y, max_y;
    uint16_t    n;
    uint8_t     tries;
    bool        ready;
} stick_t;

void stick_init(stick_t *s, const stick_cfg_t *cfg);

/* Start measuring the rest point again (the stick must be released). */
void stick_begin_cal(stick_t *s);

/* Feed one reading. Returns false while calibrating (out is (0, 0)). */
bool stick_update(stick_t *s, uint16_t raw_x, uint16_t raw_y, vec2_t *out);

bool stick_ready(const stick_t *s);

/* true when an axis was switched off because its rest point is implausible. */
bool stick_axis_missing(const stick_t *s);

/* Radial dead zone with rescaling: exposed for tests. */
vec2_t stick_deadzone(vec2_t v);

#endif

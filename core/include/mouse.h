/* mouse.h - the whole mouse: stick, buttons, speed, scroll and reports.
 *
 * The firmware calls mouse_tick() every 1 ms with the readings, and
 * mouse_report() whenever the USB endpoint is free.
 *
 * Plain C, no hardware calls: unit-tested on the PC.
 */
#ifndef MOUSE_H
#define MOUSE_H

#include <stdbool.h>
#include <stdint.h>

#include "buttons.h"
#include "hid.h"
#include "motion.h"
#include "stick.h"

typedef struct {
    uint16_t raw_x, raw_y;      /* ADC, 0..4095                    */
    uint8_t  pressed;           /* BTN_* bits, 1 = pressed          */
} mouse_input_t;

typedef enum {
    MOUSE_CALIBRATING,
    MOUSE_POINTING,
    MOUSE_SCROLLING,
} mouse_state_t;

/* Things the LED should show once (mouse_take_events). */
#define MOUSE_EV_SPEED       0x01u
#define MOUSE_EV_RECENTERED  0x02u

typedef struct {
    stick_t   stick;
    buttons_t btn;
    speed_t   speed;
    rim_t     rim;
    accum_t   ax, ay, wheel, pan;
    uint16_t  quiet_left;       /* ms of click quiet time left      */
    uint32_t  speed_held_ms;
    uint16_t  hold_min_x, hold_max_x, hold_min_y, hold_max_y;
    bool      hold_still;       /* stick steady all through the hold */
    bool      hold_used;        /* the hold already re-centred      */
    uint8_t   raw_prev;         /* raw buttons last tick: quiet time */
    bool      boot;             /* boot protocol: no scrolling      */
    bool      resend;
    uint8_t   buttons_sent;
    uint8_t   events;
} mouse_t;

void mouse_init(mouse_t *m, const stick_cfg_t *cfg);
void mouse_tick(mouse_t *m, const mouse_input_t *in);

/* true when a report should go out now; fills it and takes its counts. */
bool mouse_report(mouse_t *m, mouse_report_t *out);

/* Boot protocol has no wheel: scrolling is ignored meanwhile. */
void mouse_set_boot(mouse_t *m, bool boot);

/* After resume from suspend: send the buttons again even if unchanged. */
void mouse_resync(mouse_t *m);

mouse_state_t mouse_state(const mouse_t *m);
speed_t       mouse_speed(const mouse_t *m);
uint8_t       mouse_take_events(mouse_t *m);
bool          mouse_axis_missing(const mouse_t *m);

#endif

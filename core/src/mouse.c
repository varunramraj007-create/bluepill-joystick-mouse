/* mouse.c - ties stick, buttons, speed and scroll together (see mouse.h). */
#include "mouse.h"

#include <math.h>
#include <string.h>

#include "tuning.h"

void mouse_init(mouse_t *m, const stick_cfg_t *cfg)
{
    memset(m, 0, sizeof(*m));
    stick_init(&m->stick, cfg);
    buttons_init(&m->btn);
    m->speed = SPEED_NORMAL;
}

static void clear_motion(mouse_t *m)
{
    accum_clear(&m->ax);
    accum_clear(&m->ay);
    accum_clear(&m->wheel);
    accum_clear(&m->pan);
    rim_reset(&m->rim);
}

static void hold_begin(mouse_t *m, const mouse_input_t *in)
{
    m->speed_held_ms = 0;
    m->hold_still = true;
    m->hold_used = false;
    m->hold_min_x = m->hold_max_x = in->raw_x;
    m->hold_min_y = m->hold_max_y = in->raw_y;
}

/* "Untouched" = steady readings, wherever the stick rests: re-centring
 * exists to fix a rest point that has moved outside the dead zone. */
static void hold_track(mouse_t *m, const mouse_input_t *in)
{
    m->hold_min_x = in->raw_x < m->hold_min_x ? in->raw_x : m->hold_min_x;
    m->hold_max_x = in->raw_x > m->hold_max_x ? in->raw_x : m->hold_max_x;
    m->hold_min_y = in->raw_y < m->hold_min_y ? in->raw_y : m->hold_min_y;
    m->hold_max_y = in->raw_y > m->hold_max_y ? in->raw_y : m->hold_max_y;
    if (m->hold_max_x - m->hold_min_x > (int)STICK_CAL_MAX_SPREAD ||
        m->hold_max_y - m->hold_min_y > (int)STICK_CAL_MAX_SPREAD) {
        m->hold_still = false;
    }
}

static void speed_button(mouse_t *m, uint8_t changed, const mouse_input_t *in)
{
    bool down = (m->btn.state & BTN_SPEED) != 0;

    if (changed & BTN_SPEED) {
        if (down) {
            hold_begin(m, in);
        } else if (m->speed_held_ms < SPEED_TAP_MAX_MS) {
            m->speed = (speed_t)((m->speed + 1) % SPEED_COUNT);
            m->events |= MOUSE_EV_SPEED;
        }
        return;
    }
    if (!down) {
        return;
    }
    m->speed_held_ms++;
    hold_track(m, in);
    if (!m->hold_used && m->hold_still && m->speed_held_ms >= RECENTER_HOLD_MS) {
        m->hold_used = true;
        stick_begin_cal(&m->stick);
        clear_motion(m);
        m->events |= MOUSE_EV_RECENTERED;
    }
}

static void point(mouse_t *m, vec2_t v)
{
    float mag = sqrtf(v.x * v.x + v.y * v.y);

    if (mag <= 0.0f) {
        rim_reset(&m->rim);
        return;
    }
    float boost = rim_boost(&m->rim, mag, TICK_MS);
    float step = motion_top_cps(m->speed) * motion_curve(mag) * boost / TICKS_PER_S / mag;

    accum_add(&m->ax, v.x * step);
    accum_add(&m->ay, v.y * step);
}

/* Stick up = wheel up (+), stick right = pan right (+). */
static void scroll(mouse_t *m, vec2_t v)
{
    const float k = SCROLL_MAX_NPS / TICKS_PER_S;

    accum_clear(&m->ax);
    accum_clear(&m->ay);
    rim_reset(&m->rim);
    if (m->boot) {
        return;                         /* a boot mouse has no wheel */
    }
    accum_add(&m->wheel, copysignf(motion_curve(fabsf(v.y)), -v.y) * k);
    accum_add(&m->pan, copysignf(motion_curve(fabsf(v.x)), v.x) * k);
}

void mouse_tick(mouse_t *m, const mouse_input_t *in)
{
    uint8_t changed = buttons_update(&m->btn, in->pressed);
    vec2_t v;

    /* quiet time starts at the first raw contact, before debouncing */
    if ((in->pressed ^ m->raw_prev) & BTN_CLICKS) {
        m->quiet_left = CLICK_QUIET_MS;
    }
    m->raw_prev = in->pressed;
    speed_button(m, changed, in);

    bool quiet = m->quiet_left > 0;
    if (quiet) {
        m->quiet_left--;
    }
    if (!stick_update(&m->stick, in->raw_x, in->raw_y, &v)) {
        clear_motion(m);
        return;
    }
    if (m->btn.state & BTN_SCROLL) {
        scroll(m, v);
    } else if (quiet) {
        rim_reset(&m->rim);
    } else {
        point(m, v);
    }
}

bool mouse_report(mouse_t *m, mouse_report_t *out)
{
    out->buttons = m->btn.state & BTN_CLICKS;
    out->x = accum_take(&m->ax);
    out->y = accum_take(&m->ay);
    out->wheel = accum_take(&m->wheel);
    out->pan = accum_take(&m->pan);

    bool send = out->x || out->y || out->wheel || out->pan || m->resend ||
                out->buttons != m->buttons_sent;
    if (send) {
        m->buttons_sent = out->buttons;
        m->resend = false;
    }
    return send;
}

void mouse_set_boot(mouse_t *m, bool boot)
{
    m->boot = boot;
    accum_clear(&m->wheel);
    accum_clear(&m->pan);
}

void mouse_resync(mouse_t *m)
{
    m->resend = true;
}

mouse_state_t mouse_state(const mouse_t *m)
{
    if (!stick_ready(&m->stick)) {
        return MOUSE_CALIBRATING;
    }
    return (m->btn.state & BTN_SCROLL) ? MOUSE_SCROLLING : MOUSE_POINTING;
}

speed_t mouse_speed(const mouse_t *m)
{
    return m->speed;
}

uint8_t mouse_take_events(mouse_t *m)
{
    uint8_t e = m->events;

    m->events = 0;
    return e;
}

bool mouse_axis_missing(const mouse_t *m)
{
    return stick_axis_missing(&m->stick);
}

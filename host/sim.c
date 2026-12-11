/* sim.c - scenario runner (see sim.h). */
#include "sim.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "thumb.h"
#include "tuning.h"

#define TWO_PI 6.2831853f
#define UNPLUGGED_RAW 150.0f    /* a floating input reads near ground */

typedef struct {
    mouse_t      m;
    thumb_t      th;
    sim_result_t r;
    sim_point_t  p;
    uint8_t      last_buttons;
    bool         counting;
} sim_t;

static const stick_cfg_t PLAIN = { false, false, false };

static bool step_ms(sim_t *s, float tx, float ty, uint8_t buttons)
{
    mouse_input_t in;
    mouse_report_t rep;

    thumb_step(&s->th, tx, ty, buttons, &in.raw_x, &in.raw_y, &in.pressed);
    mouse_tick(&s->m, &in);
    (void)mouse_take_events(&s->m);
    if (!mouse_report(&s->m, &rep)) {
        return false;
    }
    if (!s->counting) {
        return true;
    }
    s->p.x += rep.x;
    s->p.y += rep.y;
    s->p.wheel += rep.wheel;
    s->p.pan += rep.pan;
    s->r.path += (uint32_t)(abs(rep.x) + abs(rep.y));
    s->r.reports++;
    s->r.button_reports += rep.buttons != s->last_buttons;
    s->last_buttons = rep.buttons;
    s->p.buttons = rep.buttons;
    return true;
}

static void track(sim_t *s)
{
    sim_result_t *r = &s->r;

    r->min_x = s->p.x < r->min_x ? s->p.x : r->min_x;
    r->max_x = s->p.x > r->max_x ? s->p.x : r->max_x;
    r->min_y = s->p.y < r->min_y ? s->p.y : r->min_y;
    r->max_y = s->p.y > r->max_y ? s->p.y : r->max_y;
}

/* Power-up, and the optional swirl; nothing here is counted. */
static void warm_up(sim_t *s, const scenario_t *sc)
{
    for (int i = 0; i < SIM_CAL_MS; i++) {
        step_ms(s, sc->boot_push_x, 0, 0);
    }
    for (int i = 0; sc->stir && i < SIM_STIR_MS; i++) {
        float a = TWO_PI * (float)i / 1000.0f;           /* 1 turn per s */
        step_ms(s, cosf(a), sinf(a), 0);
    }
    for (int i = 0; i < SIM_SETTLE_MS; i++) {
        step_ms(s, 0, 0, 0);
    }
}

static void setup(sim_t *s, const scenario_t *sc, uint32_t seed)
{
    module_t mod = module_typical();

    memset(s, 0, sizeof(*s));
    scenarios_prepare();
    if (sc->x_unplugged) {
        mod.rest_x = UNPLUGGED_RAW;
        mod.reach_pos_x = 0.0f;         /* nothing reaches it */
        mod.reach_neg_x = 0.0f;
    }
    mouse_init(&s->m, &PLAIN);
    thumb_init(&s->th, &mod, seed);
    warm_up(s, sc);
    s->counting = true;
}

sim_result_t sim_run(const scenario_t *sc, uint32_t seed, sim_cb_t cb, void *ctx)
{
    sim_t *s = calloc(1, sizeof(*s));
    sim_result_t r = { 0 };
    uint32_t t = 0;

    if (s == NULL) {
        return r;
    }
    setup(s, sc, seed);
    for (int k = 0; k < sc->n; k++) {
        const step_t *st = &sc->steps[k];
        for (uint32_t i = 0; i < st->ms; i++, t++) {
            bool sent = step_ms(s, st->x, st->y, st->buttons);
            track(s);
            s->p.t = (float)t / 1000.0f;
            s->p.state = mouse_state(&s->m);
            if (cb) {
                cb(&s->p, sent, ctx);
            }
        }
    }
    r = s->r;
    r.x = s->p.x;
    r.y = s->p.y;
    r.wheel = s->p.wheel;
    r.pan = s->p.pan;
    r.axis_missing = mouse_axis_missing(&s->m);
    free(s);
    return r;
}

typedef struct {
    uint32_t     from_ms;
    sim_point_t  start;
    bool         started;
    uint32_t     reports;
    int32_t      path;
} tail_t;

static void tail_cb(const sim_point_t *p, bool sent, void *ctx)
{
    tail_t *t = ctx;
    uint32_t ms = (uint32_t)lroundf(p->t * 1000.0f);

    if (ms < t->from_ms) {
        return;
    }
    if (!t->started) {
        t->start = *p;
        t->started = true;
    }
    t->reports += sent;
    t->path = abs(p->x - t->start.x) + abs(p->y - t->start.y);
}

sim_result_t sim_run_tail(const scenario_t *sc, uint32_t seed, uint32_t tail_ms)
{
    uint32_t total = 0;
    tail_t t = { 0 };

    for (int k = 0; k < sc->n; k++) {
        total += sc->steps[k].ms;
    }
    t.from_ms = total > tail_ms ? total - tail_ms : 0;
    sim_result_t r = sim_run(sc, seed, tail_cb, &t);
    r.reports = t.reports;
    r.path = (uint32_t)t.path;
    return r;
}

const char *sim_state_name(mouse_state_t s)
{
    switch (s) {
    case MOUSE_CALIBRATING:
        return "calibrating";
    case MOUSE_SCROLLING:
        return "scrolling";
    default:
        return "pointing";
    }
}

/* scenarios.c - the scripted thumb movements (see scenarios.h). */
#include "scenarios.h"

#include <string.h>

#include "buttons.h"

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

static const step_t released[] = { { 10000, 0, 0, 0 } };

static const step_t gentle[] = { { 2000, 0.3f, 0, 0 }, { 300, 0, 0, 0 } };

static const step_t full_right[] = { { 1000, 1.0f, 0, 0 }, { 300, 0, 0, 0 } };

static const step_t rim[] = { { 2000, 1.0f, 0, 0 }, { 300, 0, 0, 0 } };

static const step_t square[] = {
    { 1000, 0.7f, 0, 0 }, { 300, 0, 0, 0 },
    { 1000, 0, 0.7f, 0 }, { 300, 0, 0, 0 },
    { 1000, -0.7f, 0, 0 }, { 300, 0, 0, 0 },
    { 1000, 0, -0.7f, 0 }, { 300, 0, 0, 0 },
};

/* a circle, as 36 short pushes in a turning direction (filled at start) */
static step_t circle[37];

static const step_t scroll[] = {
    { 100, 0, 0, BTN_SCROLL },
    { 1000, 0, -0.8f, BTN_SCROLL },     /* up: wheel up   */
    { 200, 0, 0, BTN_SCROLL },
    { 1000, 0.8f, 0, BTN_SCROLL },      /* right: pan     */
    { 200, 0, 0, BTN_SCROLL },
    { 300, 0, 0, 0 },
};

static const step_t clicks[] = {
    { 300, 0, 0, 0 },
    { 80, 0, 0, BTN_LEFT }, { 300, 0, 0, 0 },
    { 80, 0, 0, BTN_LEFT }, { 300, 0, 0, 0 },
    { 80, 0, 0, BTN_LEFT }, { 300, 0, 0, 0 },
    { 80, 0, 0, BTN_RIGHT }, { 300, 0, 0, 0 },
    { 80, 0, 0, BTN_MIDDLE }, { 300, 0, 0, 0 },
};

static const step_t drag[] = {
    { 200, 0, 0, BTN_LEFT },
    { 1000, 0.6f, 0, BTN_LEFT },
    { 200, 0, 0, BTN_LEFT },
    { 300, 0, 0, 0 },
};

static const step_t speed[] = {
    { 100, 0, 0, BTN_SPEED }, { 300, 0, 0, 0 },     /* tap: fast */
    { 500, 1.0f, 0, 0 }, { 300, 0, 0, 0 },
};

static const step_t recenter[] = {
    { 2000, 0, 0, 0 },                              /* drifts: bad rest point */
    { 2500, 0, 0, BTN_SPEED },                      /* hold to re-centre      */
    { 5000, 0, 0, 0 },
};

static const step_t unplugged[] = {
    { 1000, 1.0f, 0, 0 }, { 300, 0, 0, 0 },         /* X is dead            */
    { 1000, 0, 1.0f, 0 }, { 300, 0, 0, 0 },         /* Y still works        */
};

const scenario_t SCENARIOS[] = {
    { "released", "hands off for 10 s", released, N(released), false, 0, false },
    { "gentle", "push 30 % right for 2 s: a slow, steady crawl", gentle, N(gentle), true, 0,
      false },
    { "full-right", "push fully right for 1 s", full_right, N(full_right), true, 0, false },
    { "rim-boost", "hold fully right for 2 s: speeds up after 0.4 s", rim, N(rim), true, 0,
      false },
    { "square", "70 % right, down, left, up, 1 s each", square, N(square), true, 0, false },
    { "circle", "stir a circle at 70 %", circle, N(circle), true, 0, false },
    { "scroll", "hold scroll: stick up 1 s, then right 1 s", scroll, N(scroll), true, 0,
      false },
    { "clicks", "3 left, 1 right, 1 middle click; each wobbles the stick", clicks, N(clicks),
      true, 0, false },
    { "drag", "hold left, push 60 % right, let go", drag, N(drag), true, 0, false },
    { "speed", "tap speed (to fast), then push fully right 0.5 s", speed, N(speed), true, 0,
      false },
    { "recenter", "thumb on the stick at power-up; hold speed 2.5 s to fix", recenter,
      N(recenter), false, 0.25f, false },
    { "unplugged", "VRx wire loose: right does nothing, down still works", unplugged,
      N(unplugged), false, 0, true },
};

const int SCENARIO_COUNT = N(SCENARIOS);

void scenarios_prepare(void)
{
    /* cos/sin of 10-degree steps, starting right, turning clockwise on
     * screen (right, down, left, up); then rest */
    static const float c[36] = {
        1.0000f, 0.9848f, 0.9397f, 0.8660f, 0.7660f, 0.6428f, 0.5000f, 0.3420f, 0.1736f,
        0.0000f, -0.1736f, -0.3420f, -0.5000f, -0.6428f, -0.7660f, -0.8660f, -0.9397f,
        -0.9848f, -1.0000f, -0.9848f, -0.9397f, -0.8660f, -0.7660f, -0.6428f, -0.5000f,
        -0.3420f, -0.1736f, 0.0000f, 0.1736f, 0.3420f, 0.5000f, 0.6428f, 0.7660f, 0.8660f,
        0.9397f, 0.9848f,
    };
    for (int i = 0; i < 36; i++) {
        circle[i] = (step_t){ 60, 0.7f * c[i], 0.7f * c[(i + 27) % 36], 0 };
    }
    circle[36] = (step_t){ 300, 0, 0, 0 };
}

const scenario_t *scenario_find(const char *name)
{
    scenarios_prepare();
    for (int i = 0; i < SCENARIO_COUNT; i++) {
        if (strcmp(SCENARIOS[i].name, name) == 0) {
            return &SCENARIOS[i];
        }
    }
    return NULL;
}

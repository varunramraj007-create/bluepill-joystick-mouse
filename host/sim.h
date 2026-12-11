/* sim.h - runs a scenario through the firmware's own mouse code. */
#ifndef SIM_H
#define SIM_H

#include <stdbool.h>
#include <stdint.h>

#include "mouse.h"
#include "scenarios.h"

#define SIM_CAL_MS      300     /* stick untouched (or held) at power-up */
#define SIM_STIR_MS     1250    /* 1.25 swirls: the lagging thumb passes
                                   every direction at full reach        */
#define SIM_SETTLE_MS   300

/* Cursor position in counts, relative to where the script began. */
typedef struct {
    float         t;            /* seconds since the script began */
    int32_t       x, y, wheel, pan;
    uint8_t       buttons;
    mouse_state_t state;
} sim_point_t;

typedef struct {
    int32_t  x, y, wheel, pan;
    int32_t  min_x, max_x, min_y, max_y;
    uint32_t path;              /* sum of |dx| + |dy|             */
    uint32_t reports;
    uint32_t button_reports;    /* reports that changed buttons   */
    bool     axis_missing;
} sim_result_t;

/* cb (may be NULL) gets every millisecond of the script; sent says whether
 * a report went out in it. */
typedef void (*sim_cb_t)(const sim_point_t *p, bool sent, void *ctx);

sim_result_t sim_run(const scenario_t *s, uint32_t seed, sim_cb_t cb, void *ctx);

/* Same, but only counts reports in the script's last tail_ms. */
sim_result_t sim_run_tail(const scenario_t *s, uint32_t seed, uint32_t tail_ms);

const char *sim_state_name(mouse_state_t s);

#endif

/* scenarios.h - scripted thumb movements for the simulator and tests. */
#ifndef SCENARIOS_H
#define SCENARIOS_H

#include <stdbool.h>
#include <stdint.h>

/* Hold the stick at (x, y) (screen convention, -1..1) with these buttons
 * for ms milliseconds. The thumb moves there with a short lag. */
typedef struct {
    uint32_t ms;
    float    x, y;
    uint8_t  buttons;
} step_t;

typedef struct {
    const char   *name;
    const char   *what;
    const step_t *steps;
    int           n;
    bool          stir;         /* swirl the stick round once first, so it
                                   knows the travel (a user does this in
                                   their first seconds anyway)            */
    float         boot_push_x;  /* thumb on the stick while it calibrates */
    bool          x_unplugged;  /* the VRx wire floats low                */
} scenario_t;

extern const scenario_t SCENARIOS[];
extern const int SCENARIO_COUNT;

const scenario_t *scenario_find(const char *name);

/* Builds the scripts computed at start (the circle). Idempotent. */
void scenarios_prepare(void);

#endif

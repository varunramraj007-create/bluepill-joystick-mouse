/* test_scenarios.c - the scripted thumb movements, end to end, with a
 * lopsided off-centre module, ADC noise, a lagging thumb, click wobble
 * and contact bounce. Each runs with several noise seeds. */
#include <stdlib.h>

#include "sim.h"
#include "test_util.h"
#include "tuning.h"

static const uint32_t SEEDS[] = { 1u, 777u, 12345u, 99991u };
#define NSEEDS ((int)(sizeof(SEEDS) / sizeof(SEEDS[0])))

static sim_result_t run(const char *name, uint32_t seed)
{
    const scenario_t *s = scenario_find(name);

    CHECK(s != NULL);
    return sim_run(s, seed, NULL, NULL);
}

static void test_hands_off_is_silent(uint32_t seed)
{
    sim_result_t r = run("released", seed);

    CHECK_INT(r.reports, 0);
    CHECK_INT(r.path, 0);
}

static void test_gentle_push_crawls(uint32_t seed)
{
    sim_result_t r = run("gentle", seed);

    CHECK(r.x >= 85 && r.x <= 100);
    CHECK_INT(r.y, 0);
    CHECK(r.reports >= 80);                 /* steady crawl, count by count */
}

static void test_full_push_and_rim_boost(uint32_t seed)
{
    sim_result_t one = run("full-right", seed);
    sim_result_t two = run("rim-boost", seed);

    CHECK(one.x >= 760 && one.x <= 900);
    CHECK_INT(one.y, 0);
    CHECK((two.x - one.x) * 2 > one.x * 3);    /* 2nd second 1.5x faster */
}

static void test_square_closes(uint32_t seed)
{
    sim_result_t r = run("square", seed);
    int w = r.max_x - r.min_x, h = r.max_y - r.min_y;

    CHECK(abs(r.x) <= 5 && abs(r.y) <= 5);
    CHECK(abs(w - h) * 33 <= w);            /* within 3 %: travel per side */
    CHECK(r.min_x >= -2 && r.min_y >= -2);  /* right first, then down      */
}

static void test_circle_is_round(uint32_t seed)
{
    sim_result_t r = run("circle", seed);
    int w = r.max_x - r.min_x, h = r.max_y - r.min_y;

    CHECK(w > 150);
    CHECK(abs(w - h) * 20 <= w);            /* within 5 % */
    CHECK(abs(r.x) <= 15 && abs(r.y) <= 15);
}

static void test_scroll_does_not_point(uint32_t seed)
{
    sim_result_t r = run("scroll", seed);

    CHECK_INT(r.path, 0);
    CHECK(r.wheel >= 9 && r.wheel <= 12);
    CHECK(r.pan >= 9 && r.pan <= 12);
}

static void test_clicks_do_not_move(uint32_t seed)
{
    sim_result_t r = run("clicks", seed);

    CHECK_INT(r.path, 0);
    CHECK_INT(r.button_reports, 10);        /* 5 presses, 5 releases: no bounce */
}

static void test_drag(uint32_t seed)
{
    sim_result_t r = run("drag", seed);

    CHECK(r.x > 150);
    CHECK_INT(r.y, 0);
    CHECK_INT(r.button_reports, 2);
}

static void test_speed_tap_is_faster(uint32_t seed)
{
    sim_result_t r = run("speed", seed);

    CHECK(r.x > 600);                       /* normal would be about 350 */
    CHECK_INT(r.button_reports, 0);         /* the speed button is not a click */
}

static void test_recenter_stops_drift(uint32_t seed)
{
    const scenario_t *s = scenario_find("recenter");
    sim_result_t all = sim_run(s, seed, NULL, NULL);
    sim_result_t tail = sim_run_tail(s, seed, 5000);

    CHECK(all.min_x < -50);                 /* it did drift before */
    CHECK_INT(tail.reports, 0);             /* and not after       */
    CHECK_INT(tail.path, 0);
}

static void test_unplugged_axis(uint32_t seed)
{
    sim_result_t r = run("unplugged", seed);

    CHECK(r.axis_missing);
    CHECK_INT(r.min_x, 0);
    CHECK_INT(r.max_x, 0);
    CHECK(r.y > 500);
}

static void test_every_scenario_has_a_unique_name(void)
{
    for (int i = 0; i < SCENARIO_COUNT; i++) {
        CHECK(scenario_find(SCENARIOS[i].name) == &SCENARIOS[i]);
        CHECK(SCENARIOS[i].what != NULL && SCENARIOS[i].n > 0);
    }
    CHECK(scenario_find("nope") == NULL);
    CHECK_STR(sim_state_name(MOUSE_CALIBRATING), "calibrating");
    CHECK_STR(sim_state_name(MOUSE_SCROLLING), "scrolling");
    CHECK_STR(sim_state_name(MOUSE_POINTING), "pointing");
}

int main(void)
{
    for (int i = 0; i < NSEEDS; i++) {
        uint32_t seed = SEEDS[i];

        test_hands_off_is_silent(seed);
        test_gentle_push_crawls(seed);
        test_full_push_and_rim_boost(seed);
        test_square_closes(seed);
        test_circle_is_round(seed);
        test_scroll_does_not_point(seed);
        test_clicks_do_not_move(seed);
        test_drag(seed);
        test_speed_tap_is_faster(seed);
        test_recenter_stops_drift(seed);
        test_unplugged_axis(seed);
    }
    test_every_scenario_has_a_unique_name();
    return TEST_REPORT("test_scenarios");
}

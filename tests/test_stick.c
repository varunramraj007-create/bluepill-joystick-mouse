/* test_stick.c - rest point, per-side travel, dead zone, mounting. */
#include "stick.h"
#include "test_util.h"
#include "tuning.h"

static const stick_cfg_t PLAIN = { false, false, false };

static vec2_t feed(stick_t *s, uint16_t x, uint16_t y, int times, bool *ok)
{
    vec2_t v = { 0, 0 };

    for (int i = 0; i < times; i++) {
        *ok = stick_update(s, x, y, &v);
    }
    return v;
}

static void calibrated(stick_t *s, const stick_cfg_t *cfg, uint16_t rx, uint16_t ry)
{
    bool ok;

    stick_init(s, cfg);
    feed(s, rx, ry, STICK_CAL_SAMPLES, &ok);
}

static void test_calibrates_at_rest(void)
{
    stick_t s;
    bool ok = true;
    vec2_t v;

    stick_init(&s, &PLAIN);
    v = feed(&s, 1900, 2150, STICK_CAL_SAMPLES - 1, &ok);
    CHECK(!ok && !stick_ready(&s));
    CHECK(v.x == 0.0f && v.y == 0.0f);
    v = feed(&s, 1900, 2150, 1, &ok);
    CHECK(stick_ready(&s));
    v = feed(&s, 1900, 2150, 1, &ok);
    CHECK(ok);
    CHECK(v.x == 0.0f && v.y == 0.0f);
    CHECK(!stick_axis_missing(&s));
}

static void test_deadzone_rescales(void)
{
    vec2_t v = stick_deadzone((vec2_t){ 0.05f, 0.05f });
    CHECK(v.x == 0.0f && v.y == 0.0f);
    v = stick_deadzone((vec2_t){ 0.10f, 0.0f });
    CHECK_NEAR(v.x, 0.0, 1e-6);
    v = stick_deadzone((vec2_t){ 0.55f, 0.0f });
    CHECK_NEAR(v.x, 0.5, 1e-5);
    v = stick_deadzone((vec2_t){ 0.0f, -1.0f });
    CHECK_NEAR(v.y, -1.0, 1e-6);
    /* corners of the square are pulled onto the circle */
    v = stick_deadzone((vec2_t){ 1.0f, 1.0f });
    CHECK_NEAR(v.x, 0.70711, 1e-4);
    CHECK_NEAR(v.y, 0.70711, 1e-4);
}

static void test_travel_is_learned_per_side(void)
{
    /* rests at 1900; reaches 85 % towards 4095 and 95 % towards 0 */
    stick_t s;
    bool ok;
    vec2_t v;
    const uint16_t rest = 1900;
    const uint16_t hi = (uint16_t)(rest + 0.85f * (ADC_MAX - rest));
    const uint16_t lo = (uint16_t)(rest - 0.95f * rest);

    calibrated(&s, &PLAIN, rest, 2048);
    v = feed(&s, hi, 2048, 1, &ok);
    CHECK_NEAR(v.x, 1.0, 1e-5);             /* beyond the assumed 80 %: grows */
    v = feed(&s, lo, 2048, 1, &ok);
    CHECK_NEAR(v.x, -1.0, 1e-5);
    /* half way on each side now reads the same distance */
    float half_hi = stick_deadzone((vec2_t){ 0.5f, 0 }).x;
    v = feed(&s, (uint16_t)(rest + 0.5f * (hi - rest) + 0.5f), 2048, 1, &ok);
    CHECK_NEAR(v.x, half_hi, 0.002);
    v = feed(&s, (uint16_t)(rest - 0.5f * (rest - lo) + 0.5f), 2048, 1, &ok);
    CHECK_NEAR(v.x, -half_hi, 0.002);
}

static void test_cautious_travel_before_measured(void)
{
    /* 80 % of the way to the rail already counts as full deflection */
    stick_t s;
    bool ok;
    vec2_t v;

    calibrated(&s, &PLAIN, 2048, 2048);
    v = feed(&s, (uint16_t)(2048 + 0.8f * (ADC_MAX - 2048)), 2048, 1, &ok);
    CHECK_NEAR(v.x, 1.0, 0.002);
}

static void test_touched_stick_restarts_calibration(void)
{
    stick_t s;
    bool ok = false;

    stick_init(&s, &PLAIN);
    for (int i = 0; i < (int)STICK_CAL_SAMPLES; i++) {
        feed(&s, (uint16_t)(2000 + (i % 2) * 300), 2048, 1, &ok);
    }
    CHECK(!stick_ready(&s));
    feed(&s, 2000, 2048, STICK_CAL_SAMPLES, &ok);
    CHECK(stick_ready(&s));
}

static void test_gives_up_waiting_for_stillness(void)
{
    stick_t s;
    bool ok = false;
    int n = 0;

    stick_init(&s, &PLAIN);
    while (!stick_ready(&s) && n < 100000) {
        feed(&s, (uint16_t)(1900 + (n % 2) * 200), 2048, 1, &ok);
        n++;
    }
    CHECK_INT(n, STICK_CAL_SAMPLES * STICK_CAL_MAX_TRIES);
}

static void test_loose_wire_switches_axis_off(void)
{
    stick_t s;
    bool ok;
    vec2_t v;

    calibrated(&s, &PLAIN, 300, 2048);      /* X floats low */
    CHECK(stick_ready(&s));
    CHECK(stick_axis_missing(&s));
    v = feed(&s, 4095, 2048, 1, &ok);
    CHECK(v.x == 0.0f);
    v = feed(&s, 300, 4095, 1, &ok);
    CHECK_NEAR(v.y, 1.0, 1e-5);             /* Y still works */
    /* the wire is pushed back in and the stick re-centred */
    stick_begin_cal(&s);
    CHECK(!stick_ready(&s));
    feed(&s, 2040, 2048, STICK_CAL_SAMPLES, &ok);
    CHECK(!stick_axis_missing(&s));
    v = feed(&s, 4095, 2048, 1, &ok);
    CHECK_NEAR(v.x, 1.0, 1e-5);
}

static void test_rest_limits_are_inclusive(void)
{
    stick_t s;

    calibrated(&s, &PLAIN, STICK_REST_MIN, STICK_REST_MAX);
    CHECK(!stick_axis_missing(&s));
    calibrated(&s, &PLAIN, STICK_REST_MIN - 1, 2048);
    CHECK(stick_axis_missing(&s));
    calibrated(&s, &PLAIN, 2048, STICK_REST_MAX + 1);
    CHECK(stick_axis_missing(&s));
}

static void test_screen_directions_and_mounting(void)
{
    stick_t s;
    bool ok;
    vec2_t v;
    const stick_cfg_t inv = { false, true, true };
    const stick_cfg_t swap = { true, false, false };

    calibrated(&s, &PLAIN, 2048, 2048);
    v = feed(&s, 2048, 4095, 1, &ok);
    CHECK(v.y > 0.99f && v.x == 0.0f);      /* higher Y reading = down */

    calibrated(&s, &inv, 2048, 2048);
    v = feed(&s, 4095, 4095, 1, &ok);
    CHECK(v.x < -0.7f && v.y < -0.7f);

    calibrated(&s, &swap, 2048, 2048);
    v = feed(&s, 4095, 2048, 1, &ok);
    CHECK(v.y > 0.99f && v.x == 0.0f);      /* module X drives screen Y */
}

int main(void)
{
    test_calibrates_at_rest();
    test_deadzone_rescales();
    test_travel_is_learned_per_side();
    test_cautious_travel_before_measured();
    test_touched_stick_restarts_calibration();
    test_gives_up_waiting_for_stillness();
    test_loose_wire_switches_axis_off();
    test_rest_limits_are_inclusive();
    test_screen_directions_and_mounting();
    return TEST_REPORT("test_stick");
}

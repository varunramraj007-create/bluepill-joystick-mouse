/* test_motion.c - response curve, rim boost, accumulator. */
#include "motion.h"
#include "test_util.h"
#include "tuning.h"

static void test_curve_shape(void)
{
    CHECK_NEAR(motion_curve(0.0f), 0.0, 1e-7);
    CHECK_NEAR(motion_curve(1.0f), 1.0, 1e-6);
    CHECK_NEAR(motion_curve(0.5f), 0.21875, 1e-6);
    CHECK_NEAR(motion_curve(2.0f), 1.0, 1e-6);
    CHECK_NEAR(motion_curve(-1.0f), 0.0, 1e-7);
    float prev = -1.0f;
    for (int i = 0; i <= 100; i++) {
        float c = motion_curve((float)i / 100.0f);
        CHECK(c > prev);
        prev = c;
    }
}

static void test_speeds(void)
{
    CHECK_NEAR(motion_top_cps(SPEED_SLOW), SPEED_SLOW_CPS, 0);
    CHECK_NEAR(motion_top_cps(SPEED_NORMAL), SPEED_NORMAL_CPS, 0);
    CHECK_NEAR(motion_top_cps(SPEED_FAST), SPEED_FAST_CPS, 0);
    CHECK_NEAR(motion_top_cps(SPEED_COUNT), SPEED_NORMAL_CPS, 0);
}

static float hold(rim_t *r, float m, uint32_t ms)
{
    float b = 1.0f;

    for (uint32_t i = 0; i < ms; i++) {
        b = rim_boost(r, m, 1);
    }
    return b;
}

static void test_rim_boost(void)
{
    rim_t r;

    rim_reset(&r);
    CHECK_NEAR(hold(&r, 0.9f, 5000), 1.0, 0);          /* not at the rim */
    CHECK_NEAR(hold(&r, 1.0f, RIM_DELAY_MS), 1.0, 0);
    CHECK_NEAR(hold(&r, 1.0f, RIM_RAMP_MS / 2), 1.5, 0.01);
    CHECK_NEAR(hold(&r, 1.0f, RIM_RAMP_MS), RIM_BOOST_MAX, 1e-6);
    CHECK_NEAR(hold(&r, 1.0f, 60000), RIM_BOOST_MAX, 1e-6);
    CHECK_NEAR(hold(&r, 0.9f, 1), 1.0, 0);             /* leaves: at once */
    CHECK_NEAR(hold(&r, 1.0f, RIM_DELAY_MS), 1.0, 0);  /* and starts over */
}

static void test_accumulator(void)
{
    accum_t a;

    accum_clear(&a);
    accum_add(&a, 0.4f);
    CHECK_INT(accum_take(&a), 0);
    accum_add(&a, 0.4f);
    accum_add(&a, 0.4f);
    CHECK_INT(accum_take(&a), 1);
    CHECK_INT(accum_take(&a), 0);
    accum_add(&a, -1.7f);
    CHECK_INT(accum_take(&a), -1);           /* -1.5 left over: -1 now */
    accum_add(&a, 200.0f);
    CHECK_INT(accum_take(&a), 127);          /* capped, the rest waits */
    CHECK_INT(accum_take(&a), 72);          /* 199.5 - 127, whole part */
    accum_clear(&a);
    for (int i = 0; i < 100; i++) {
        accum_add(&a, -200.0f);
    }
    int drained = 0, t;
    while ((t = accum_take(&a)) != 0) {
        drained -= t;
    }
    CHECK(drained <= ACCUM_MAX_BACKLOG);
}

int main(void)
{
    test_curve_shape();
    test_speeds();
    test_rim_boost();
    test_accumulator();
    return TEST_REPORT("test_motion");
}

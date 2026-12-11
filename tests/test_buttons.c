/* test_buttons.c - debouncing. */
#include "buttons.h"
#include "test_util.h"
#include "tuning.h"

static uint8_t run(buttons_t *b, uint8_t pressed, int n)
{
    uint8_t changed = 0;

    for (int i = 0; i < n; i++) {
        changed |= buttons_update(b, pressed);
    }
    return changed;
}

static void test_bouncy_press_changes_once(void)
{
    buttons_t b;
    int changes = 0;
    const uint8_t bounce[] = { 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

    buttons_init(&b);
    for (size_t i = 0; i < sizeof(bounce); i++) {
        uint8_t c = buttons_update(&b, bounce[i] ? BTN_LEFT : 0);
        if (c) {
            changes++;
            CHECK_INT(c, BTN_LEFT);
            CHECK_INT(i, 9);                /* the 5th steady sample (5..9) */
        }
    }
    CHECK_INT(changes, 1);
    CHECK_INT(b.state, BTN_LEFT);
    CHECK_INT(run(&b, 0, DEBOUNCE_MS - 1), 0);
    CHECK_INT(run(&b, 0, 1), BTN_LEFT);
    CHECK_INT(b.state, 0);
}

static void test_short_glitch_is_ignored(void)
{
    buttons_t b;

    buttons_init(&b);
    CHECK_INT(run(&b, BTN_RIGHT, DEBOUNCE_MS - 1), 0);
    CHECK_INT(run(&b, 0, 20), 0);
    CHECK_INT(b.state, 0);
}

static void test_buttons_are_independent(void)
{
    buttons_t b;

    buttons_init(&b);
    CHECK_INT(run(&b, BTN_SCROLL | BTN_SPEED, DEBOUNCE_MS), BTN_SCROLL | BTN_SPEED);
    CHECK_INT(run(&b, BTN_SPEED | BTN_MIDDLE, DEBOUNCE_MS), BTN_SCROLL | BTN_MIDDLE);
    CHECK_INT(b.state, BTN_SPEED | BTN_MIDDLE);
    CHECK_INT(run(&b, 0xE0u, 20), BTN_SPEED | BTN_MIDDLE);  /* unknown bits ignored */
    CHECK_INT(b.state, 0);
}

int main(void)
{
    test_bouncy_press_changes_once();
    test_short_glitch_is_ignored();
    test_buttons_are_independent();
    return TEST_REPORT("test_buttons");
}

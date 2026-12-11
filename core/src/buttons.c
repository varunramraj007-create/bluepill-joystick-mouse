/* buttons.c - integrating debouncer (see buttons.h). */
#include "buttons.h"

#include <string.h>

#include "tuning.h"

void buttons_init(buttons_t *b)
{
    memset(b, 0, sizeof(*b));
}

uint8_t buttons_update(buttons_t *b, uint8_t pressed)
{
    uint8_t changed = 0;

    for (int i = 0; i < BTN_COUNT; i++) {
        uint8_t bit = (uint8_t)(1u << i);

        if (((pressed ^ b->state) & bit) == 0) {
            b->count[i] = 0;            /* agrees with the state: no change */
            continue;
        }
        if (++b->count[i] >= DEBOUNCE_MS) {
            b->state ^= bit;
            changed |= bit;
            b->count[i] = 0;
        }
    }
    return changed;
}

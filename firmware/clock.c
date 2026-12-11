/*
 * clock.c - system clock and the 1 ms SysTick timer.
 */
#include "clock.h"

#include <libopencm3/cm3/nvic.h>
#include <libopencm3/cm3/systick.h>
#include <libopencm3/stm32/rcc.h>

/* Changed by the interrupt, read by normal code: must be volatile,
 * or the compiler may keep a stale copy in a register. */
static volatile uint32_t ticks_ms;

void clock_setup(void)
{
	/* HSE 8 MHz crystal, PLL x9 = 72 MHz. This table entry also sets
	 * APB1 = 36 MHz, the ADC prescaler (/6 = 12 MHz) and flash wait
	 * states. USB gets PLL / 1.5 = 48 MHz by default. */
	rcc_clock_setup_pll(&rcc_hse_configs[RCC_CLOCK_HSE8_72MHZ]);

	/* SysTick counts down from the reload value at 72 MHz:
	 * 72 000 counts = 1 ms, then it fires sys_tick_handler(). */
	systick_set_clocksource(STK_CSR_CLKSOURCE_AHB);
	systick_set_reload(rcc_ahb_frequency / 1000U - 1U);
	systick_clear();
	systick_interrupt_enable();
	systick_counter_enable();
}

/* libopencm3's vector table calls this name on every SysTick. */
void sys_tick_handler(void)
{
	ticks_ms++;
}

uint32_t millis(void)
{
	return ticks_ms;
}

void delay_ms(uint32_t ms)
{
	uint32_t start = millis();

	/* Subtraction works even when the counter wraps around. */
	while ((millis() - start) < ms) {
		__asm__ volatile("nop");
	}
}

int every_ms(uint32_t *last, uint32_t period_ms)
{
	uint32_t now = millis();

	if ((now - *last) < period_ms) {
		return 0;
	}
	*last = now;
	return 1;
}

/*
 * stm32f103c8.ld - linker script: WHERE in the chip things go.
 *
 * The STM32F103C8 has:
 *   64 KB flash at 0x08000000  - your program and constants (survives power off)
 *   20 KB RAM   at 0x20000000  - variables and the stack (lost at power off)
 *
 * Many "C8" Blue Pills really have 128 KB flash, but 64 KB is guaranteed.
 */
MEMORY
{
	rom (rx)  : ORIGIN = 0x08000000, LENGTH = 64K
	ram (rwx) : ORIGIN = 0x20000000, LENGTH = 20K
}

/* libopencm3's generic Cortex-M script places the vector table, .text,
 * .data, .bss and the stack into the regions above. */
INCLUDE cortex-m-generic.ld

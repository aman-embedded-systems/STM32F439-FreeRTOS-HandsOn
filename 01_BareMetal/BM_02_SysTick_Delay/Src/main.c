/*
 * BM_02_SysTick_Delay - STM32F439NI, registers only (no HAL)
 *
 * Goal: your first interrupt. The Cortex-M SysTick timer fires every 1 ms,
 * SysTick_Handler counts ticks, delay_ms() waits on that counter.
 * Runs LEDs PG6 -> PG7 -> PG10 -> PG12 (STM324x9I-EVAL LED1..LED4).
 *
 * Things to inspect:
 *   SysTick_Config()           -> Drivers/CMSIS/Include/core_cm4.h
 *   SysTick_Handler symbol     -> startup_stm32f439xx.s vector table (weak alias)
 *   SystemCoreClock (16 MHz)   -> system_stm32f4xx.c
 */
#include "stm32f4xx.h"

static volatile uint32_t g_ticks;

void SysTick_Handler(void)          /* overrides the weak default in the startup file */
{
    g_ticks++;
}

static void delay_ms(uint32_t ms)
{
    uint32_t start = g_ticks;
    while ((g_ticks - start) < ms) {
        __WFI();                    /* sleep until the next interrupt */
    }
}

static const uint8_t led_pins[] = { 6U, 7U, 10U, 12U };

int main(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOGEN;
    (void)RCC->AHB1ENR;

    for (unsigned i = 0; i < sizeof(led_pins); i++) {
        uint32_t p = led_pins[i];
        GPIOG->MODER = (GPIOG->MODER & ~(3U << (p * 2U))) | (1U << (p * 2U));
    }

    /* SysTick reload = 16 MHz / 1000 - 1 -> 1 ms; enables the SysTick exception */
    SysTick_Config(SystemCoreClock / 1000U);

    unsigned idx = 0;
    while (1) {
        GPIOG->BSRR = (1U << led_pins[idx]);
        delay_ms(250);
        GPIOG->BSRR = (1U << (led_pins[idx] + 16U));
        idx = (idx + 1U) % sizeof(led_pins);
    }
}

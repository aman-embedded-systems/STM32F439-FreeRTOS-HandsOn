/*
 * board.h - minimal register-level board support for the SD/SDIO projects (STM32F439NI)
 *
 * Clock tree set up by board_init():
 *   HSI 16 MHz -> PLL (M=16, N=336) -> VCO 336 MHz
 *        PLLP = 4 -> SYSCLK 84 MHz   (AHB 84, APB1 42, APB2 84 MHz)
 *        PLLQ = 7 -> PLL48CLK 48 MHz -> SDIOCLK (the SDIO kernel clock)
 *   SDIO_CK = SDIOCLK / (CLKDIV + 2): 400 kHz for identification, up to 24 MHz for data.
 */
#ifndef BOARD_H
#define BOARD_H

#include "stm32f4xx.h"
#include <stdint.h>

#define BOARD_SDIOCLK_HZ   48000000U

void     board_init(void);              /* clocks, SysTick 1 ms, DWT cycle counter, LEDs */
uint32_t board_ms(void);                /* milliseconds since board_init()              */
void     board_delay_ms(uint32_t ms);
uint32_t board_cycles(void);            /* DWT->CYCCNT, for throughput measurement      */

/* STM324x9I-EVAL LEDs: LED1 PG6, LED2 PG7, LED3 PG10, LED4 PG12 */
void board_led(unsigned led, int on);

#endif

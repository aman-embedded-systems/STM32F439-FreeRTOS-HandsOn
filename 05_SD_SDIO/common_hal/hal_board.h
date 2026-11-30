/*
 * hal_board.h - HAL board setup shared by the HAL SD projects (STM32F439NI, STM324x9I-EVAL)
 *
 * Clock tree (HAL_RCC_OscConfig / HAL_RCC_ClockConfig):
 *   HSE 25 MHz -> PLL M=25 N=336 -> VCO 336 MHz
 *       P=/2 -> SYSCLK 168 MHz (AHB 168, APB1 42, APB2 84 MHz)
 *       Q=/7 -> PLL48CLK 48 MHz -> SDIOCLK
 * printf() goes to USART1 (PA9/PA10) at 115200 8N1 through __io_putchar().
 */
#ifndef HAL_BOARD_H
#define HAL_BOARD_H

#include "stm32f4xx_hal.h"
#include <stdio.h>

void hal_board_init(void);          /* HAL_Init + clocks + LEDs + UART log */
void hal_board_led(unsigned led, int on);
void Error_Handler(void);

/* DWT cycle counter for timing (SystemCoreClock = 168 MHz) */
static inline uint32_t hal_board_cycles(void) { return DWT->CYCCNT; }

#endif

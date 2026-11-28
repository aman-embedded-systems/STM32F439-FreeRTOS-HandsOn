/*
 * BM_04_USART1_Polling - STM32F439NI, registers only (no HAL)
 *
 * Goal: configure a UART by hand and talk to a PC terminal (115200 8N1).
 *   USART1: TX = PA9, RX = PA10, alternate function AF7
 *   (STM324x9I-EVAL: COM1 / RS-232 connector, check the board's USART jumper settings)
 * Echoes back everything you type.
 *
 * Things to inspect:
 *   GPIOA->AFR[1]      AFRH: alternate function of pins 8..15 (4 bits per pin)
 *   USART1->BRR       baud rate divider: f_PCLK2 / baud (16 MHz / 115200 = 138.9 -> 139)
 *   USART_SR_TXE/RXNE status flags polled below
 */
#include "stm32f4xx.h"

#define UART_BAUD   115200U

static void uart_putc(char c)
{
    while (!(USART1->SR & USART_SR_TXE)) { }   /* wait: transmit data register empty */
    USART1->DR = (uint8_t)c;
}

static void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n') uart_putc('\r');
        uart_putc(*s++);
    }
}

static char uart_getc(void)
{
    while (!(USART1->SR & USART_SR_RXNE)) { }  /* wait: a byte has arrived */
    return (char)(USART1->DR & 0xFFU);
}

int main(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;

    /* PA9, PA10 -> alternate function mode (MODER = 10), AF7 = USART1 */
    GPIOA->MODER = (GPIOA->MODER & ~((3U << 18) | (3U << 20))) | ((2U << 18) | (2U << 20));
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~((0xFU << 4) | (0xFU << 8))) | ((7U << 4) | (7U << 8));
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(3U << 20)) | (1U << 20);          /* pull-up on RX */

    /* APB2 runs at SystemCoreClock (HSI 16 MHz, no prescaler) after reset */
    USART1->BRR = (SystemCoreClock + UART_BAUD / 2U) / UART_BAUD;
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE;                         /* 8N1, oversampling 16 */
    USART1->CR1 |= USART_CR1_UE;

    uart_puts("\nSTM32F439 bare-metal USART1 @115200. Type something:\n");
    while (1) {
        char c = uart_getc();
        uart_putc(c);
        if (c == '\r') uart_putc('\n');
    }
}

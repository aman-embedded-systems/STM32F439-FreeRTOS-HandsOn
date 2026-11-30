#include "log.h"
#include "stm32f4xx.h"

#define LOG_BAUD 115200U

void log_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;

    /* PA9 = TX, PA10 = RX: alternate function 7 */
    GPIOA->MODER  = (GPIOA->MODER & ~((3U << 18) | (3U << 20))) | ((2U << 18) | (2U << 20));
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~((0xFU << 4) | (0xFU << 8))) | ((7U << 4) | (7U << 8));
    GPIOA->PUPDR  = (GPIOA->PUPDR & ~(3U << 20)) | (1U << 20);

    /* USART1 is on APB2 = SystemCoreClock (84 MHz) */
    USART1->BRR = (SystemCoreClock + LOG_BAUD / 2U) / LOG_BAUD;
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_UE;
}

static void putc_raw(char c)
{
    while (!(USART1->SR & USART_SR_TXE)) { }
    USART1->DR = (uint8_t)c;
}

void log_str(const char *s)
{
    while (*s) {
        if (*s == '\n') putc_raw('\r');
        putc_raw(*s++);
    }
}

void log_dec(uint32_t v)
{
    char buf[11];
    int i = 10;
    buf[i] = '\0';
    do {
        buf[--i] = (char)('0' + (v % 10U));
        v /= 10U;
    } while (v && i);
    log_str(&buf[i]);
}

void log_hex(uint32_t v, unsigned digits)
{
    static const char hx[] = "0123456789ABCDEF";
    for (int s = (int)(digits * 4U) - 4; s >= 0; s -= 4) {
        putc_raw(hx[(v >> s) & 0xFU]);
    }
}

void log_kv_dec(const char *key, uint32_t v)
{
    log_str(key); log_str(": "); log_dec(v); log_str("\n");
}

void log_kv_hex(const char *key, uint32_t v)
{
    log_str(key); log_str(": 0x"); log_hex(v, 8); log_str("\n");
}

void log_hexdump(const void *data, uint32_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    for (uint32_t off = 0; off < len; off += 16U) {
        log_hex(off, 4); log_str(": ");
        for (uint32_t i = 0; i < 16U && (off + i) < len; i++) {
            log_hex(p[off + i], 2); putc_raw(' ');
        }
        log_str("\n");
    }
}

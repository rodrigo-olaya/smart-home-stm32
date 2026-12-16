#include <stdint.h>

// KY-040 bring-up on the carrier board's GPIO port, polling only.
//   PA8 = CLK   PA15 = DT   PB3 = SW   (inputs with pull-ups; PA15 and PB3 are JTAG pins at reset)
//
// The LEDs show the three lines, lit when the line is LOW:
//   PB7 (D1 target)   = CLK
//   PB8 (D2 approach) = DT
//   PC13 (Black Pill) = SW (pressed)
// At rest everything is off. Turn slowly: clockwise lights D1 first, counter-clockwise D2 first.

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830)

#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000)
#define GPIOA_PUPDR   (*(volatile uint32_t *)0x4002000C)
#define GPIOA_IDR     (*(volatile uint32_t *)0x40020010)
#define GPIOB_MODER   (*(volatile uint32_t *)0x40020400)
#define GPIOB_PUPDR   (*(volatile uint32_t *)0x4002040C)
#define GPIOB_IDR     (*(volatile uint32_t *)0x40020410)
#define GPIOB_BSRR    (*(volatile uint32_t *)0x40020418)
#define GPIOC_MODER   (*(volatile uint32_t *)0x40020800)
#define GPIOC_BSRR    (*(volatile uint32_t *)0x40020818)

#define CLK_PIN 8    // PA8
#define DT_PIN  15   // PA15
#define SW_PIN  3    // PB3

static void input_pullup(volatile uint32_t *moder, volatile uint32_t *pupdr, int pin) {
    *moder &= ~(3u << (pin * 2));                                   // input
    *pupdr = (*pupdr & ~(3u << (pin * 2))) | (1u << (pin * 2));     // pull-up
}

static void d1(int on)    { GPIOB_BSRR = on ? (1u << 7) : (1u << (7 + 16)); }
static void d2(int on)    { GPIOB_BSRR = on ? (1u << 8) : (1u << (8 + 16)); }
static void board(int on) { GPIOC_BSRR = on ? (1u << (13 + 16)) : (1u << 13); }

int main(void) {
    RCC_AHB1ENR |= (1u << 0) | (1u << 1) | (1u << 2);   // GPIOA, GPIOB, GPIOC

    GPIOB_MODER = (GPIOB_MODER & ~((3u << 14) | (3u << 16))) | (1u << 14) | (1u << 16);
    GPIOC_MODER = (GPIOC_MODER & ~(3u << 26)) | (1u << 26);

    input_pullup(&GPIOA_MODER, &GPIOA_PUPDR, CLK_PIN);
    input_pullup(&GPIOA_MODER, &GPIOA_PUPDR, DT_PIN);
    input_pullup(&GPIOB_MODER, &GPIOB_PUPDR, SW_PIN);

    while (1) {
        d1(!(GPIOA_IDR & (1u << CLK_PIN)));
        d2(!(GPIOA_IDR & (1u << DT_PIN)));
        board(!(GPIOB_IDR & (1u << SW_PIN)));
    }
}

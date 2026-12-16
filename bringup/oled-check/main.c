#include <stdint.h>

// OLED bring-up on the carrier board's I2C-2 port, polling only.
//   PB10 = I2C2 SCL (AF4)   PB9 = I2C2 SDA (AF9)   4.7k pull-ups are on the board
//   PC13 = Black Pill LED (pin LOW = LED on)
//   PB7 = D1 target LED     PB8 = D2 approach LED (pin HIGH = LED on)
//
// Result:
//   OLED answers at 0x3C -> D1 on, the screen shows a border, a diagonal and a checkerboard,
//                           and inverts every second. PC13 blinks with it.
//   no answer            -> D2 blinks fast (check VCC/GND order, SCL/SDA, the XH plug).

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830)
#define RCC_APB1ENR   (*(volatile uint32_t *)0x40023840)

#define GPIOB_MODER   (*(volatile uint32_t *)0x40020400)
#define GPIOB_OTYPER  (*(volatile uint32_t *)0x40020404)
#define GPIOB_OSPEEDR (*(volatile uint32_t *)0x40020408)
#define GPIOB_BSRR    (*(volatile uint32_t *)0x40020418)
#define GPIOB_AFRH    (*(volatile uint32_t *)0x40020424)
#define GPIOC_MODER   (*(volatile uint32_t *)0x40020800)
#define GPIOC_BSRR    (*(volatile uint32_t *)0x40020818)

#define I2C2_CR1      (*(volatile uint32_t *)0x40005800)
#define I2C2_CR2      (*(volatile uint32_t *)0x40005804)
#define I2C2_DR       (*(volatile uint32_t *)0x40005810)
#define I2C2_SR1      (*(volatile uint32_t *)0x40005814)
#define I2C2_SR2      (*(volatile uint32_t *)0x40005818)
#define I2C2_CCR      (*(volatile uint32_t *)0x4000581C)
#define I2C2_TRISE    (*(volatile uint32_t *)0x40005820)

#define TIM2_CR1      (*(volatile uint32_t *)0x40000000)
#define TIM2_EGR      (*(volatile uint32_t *)0x40000014)
#define TIM2_CNT      (*(volatile uint32_t *)0x40000024)
#define TIM2_PSC      (*(volatile uint32_t *)0x40000028)
#define TIM2_ARR      (*(volatile uint32_t *)0x4000002C)

#define CR1_PE        (1u << 0)
#define CR1_START     (1u << 8)
#define CR1_STOP      (1u << 9)
#define CR1_SWRST     (1u << 15)
#define SR1_SB        (1u << 0)
#define SR1_ADDR      (1u << 1)
#define SR1_BTF       (1u << 2)
#define SR1_TXE       (1u << 7)
#define SR1_AF        (1u << 10)

#define OLED_ADDR     0x3C
#define W             128
#define PAGES         8

static uint8_t fb[W * PAGES];    // one byte = 8 vertical pixels

static void delay_us(uint32_t us) {
    uint32_t start = TIM2_CNT;
    while ((TIM2_CNT - start) < us) { }
}

static void d1(int on)    { GPIOB_BSRR = on ? (1u << 7) : (1u << (7 + 16)); }
static void d2(int on)    { GPIOB_BSRR = on ? (1u << 8) : (1u << (8 + 16)); }
static void board(int on) { GPIOC_BSRR = on ? (1u << (13 + 16)) : (1u << 13); }

// Waits for a status flag. Gives up after 5 ms or on a NACK, so a missing screen cannot hang us.
static int wait_flag(uint32_t flag) {
    uint32_t start = TIM2_CNT;
    while (!(I2C2_SR1 & flag)) {
        if ((I2C2_SR1 & SR1_AF) || (TIM2_CNT - start) > 5000u) return 0;
    }
    return 1;
}

static void i2c_init(void) {
    I2C2_CR1 = CR1_SWRST;
    I2C2_CR1 = 0;
    I2C2_CR2 = 16;          // APB1 is 16 MHz (HSI)
    I2C2_CCR = 80;          // 100 kHz
    I2C2_TRISE = 17;
    I2C2_CR1 = CR1_PE;
}

static int i2c_abort(void) {
    I2C2_CR1 |= CR1_STOP;
    I2C2_SR1 &= ~SR1_AF;
    return 0;
}

// Sends one transaction: the control byte, then len bytes of data. Returns 1 if the screen acked.
static int oled_send(uint8_t control, const uint8_t *data, int len) {
    I2C2_CR1 |= CR1_START;
    if (!wait_flag(SR1_SB)) return i2c_abort();
    I2C2_DR = OLED_ADDR << 1;
    if (!wait_flag(SR1_ADDR)) return i2c_abort();
    (void)I2C2_SR1;         // reading SR1 then SR2 clears ADDR
    (void)I2C2_SR2;
    if (!wait_flag(SR1_TXE)) return i2c_abort();
    I2C2_DR = control;
    for (int i = 0; i < len; i++) {
        if (!wait_flag(SR1_TXE)) return i2c_abort();
        I2C2_DR = data[i];
    }
    if (!wait_flag(SR1_BTF)) return i2c_abort();
    I2C2_CR1 |= CR1_STOP;
    delay_us(20);
    return 1;
}

static void px(int x, int y) {
    fb[(y / 8) * W + x] |= (uint8_t)(1u << (y % 8));
}

int main(void) {
    RCC_AHB1ENR |= (1u << 1) | (1u << 2);       // GPIOB, GPIOC
    RCC_APB1ENR |= (1u << 0) | (1u << 22);      // TIM2, I2C2

    TIM2_PSC = 15;                              // 16 MHz / 16 = 1 MHz
    TIM2_ARR = 0xFFFFFFFFu;
    TIM2_EGR = 1;
    TIM2_CR1 = 1;

    // LEDs as outputs
    GPIOB_MODER = (GPIOB_MODER & ~((3u << 14) | (3u << 16))) | (1u << 14) | (1u << 16);
    GPIOC_MODER = (GPIOC_MODER & ~(3u << 26)) | (1u << 26);
    d1(0); d2(0); board(0);

    // PB9 and PB10: alternate function, open drain, fast
    GPIOB_AFRH = (GPIOB_AFRH & ~((0xFu << 4) | (0xFu << 8))) | (9u << 4) | (4u << 8);
    GPIOB_OTYPER |= (1u << 9) | (1u << 10);
    GPIOB_OSPEEDR |= (3u << 18) | (3u << 20);
    GPIOB_MODER = (GPIOB_MODER & ~((3u << 18) | (3u << 20))) | (2u << 18) | (2u << 20);

    delay_us(100000);                           // let the screen power up
    i2c_init();

    // Display off, clock, mux 64, no offset, start line 0, charge pump on, horizontal addressing,
    // segment and COM remap (upright), COM pins, contrast, precharge, VCOMH, show RAM, normal, on.
    static const uint8_t init[] = {
        0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00, 0xA1, 0xC8,
        0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF,
    };
    while (!oled_send(0x00, init, sizeof init)) {
        d2(1); delay_us(100000); d2(0); delay_us(100000);
        i2c_init();                             // retry, so you can re-plug without resetting
    }
    d1(1);

    for (int x = 0; x < W; x++) { px(x, 0); px(x, 63); }
    for (int y = 0; y < 64; y++) { px(0, y); px(W - 1, y); }
    for (int i = 0; i < 64; i++) px(i * (W - 1) / 63, i);
    for (int y = 20; y < 44; y++)
        for (int x = 80; x < 120; x++)
            if (((x / 4) + (y / 4)) % 2 == 0) px(x, y);

    static const uint8_t window[] = {0x21, 0, W - 1, 0x22, 0, PAGES - 1};
    oled_send(0x00, window, sizeof window);
    oled_send(0x40, fb, sizeof fb);

    static const uint8_t normal = 0xA6, inverse = 0xA7;
    int inv = 0;
    while (1) {
        delay_us(1000000);
        inv = !inv;
        board(inv);
        oled_send(0x00, inv ? &inverse : &normal, 1);
    }
}

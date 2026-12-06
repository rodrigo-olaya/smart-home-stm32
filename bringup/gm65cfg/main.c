#include <stdint.h>

// GM65 one-shot configuration. Run it once, then go back to bringup/gm65.
//
// Why: the GM65's factory default sends decoded barcodes to its USB keyboard
// output, so it beeps but nothing arrives on the UART (manual V1.3, section 1.2
// "Interface: USB KBW"). This sets, over the same UART the bring-up uses:
//
//   zone 0x000D bits 1:0 = 00   output through the serial port (UART)
//   zone 0x0060 bit 0    = 1    add a tail to every code ...
//   zone 0x0060 bits 6:5 = 00   ... and the tail is CR (0x0D) only
//   zone 0x0000 bits 1:0 = 01   scan mode = command triggered (the factory default
//                               is 10, continuous): it only scans after the start
//                               command, which the firmware sends when sonar sees an item
//   zone 0x0005         = 00    no wait between two reads (factory default is 1 s, during
//                               which the module may ignore the next start command)
//   zone 0x0006         = 20    a start command scans for at most 2 s (factory default
//                               is 5 s, and the module can't be told to stop sooner)
//
// and saves the result to the module's EEPROM (command 09). All other bits in
// those bytes are left as they were (read, change, write, read back).
//
// Wiring and UART: same as bringup/gm65 (USART1, 9600 8N1, PA9 TX, PA10 RX).
//
// LEDs are the only readout:
//   1. Boot: all LEDs on for 0.3 s.
//   2. Waits until the GM65 answers a read, retrying every second.
//   3. PC13 (board LED) blinks once to show what the output interface WAS:
//        1 blink  serial port (already UART, so the cause is elsewhere)
//        2 blinks USB PC keyboard (the factory default)
//        3 blinks reserved value
//        4 blinks USB virtual serial port
//   4. Writes both settings, reads them back, saves.
//   5. Done: D1 and D2 both on, steadily, PC13 off. D1 = interface verified as
//      UART, D2 = tail verified as CR, and the scan mode and the save were verified
//      and acknowledged (a failure there shows as a blink code instead).
//      If a step fails, PC13 blinks the number of the FIRST step that failed,
//      pauses for 2 s, and repeats forever (D1 and D2 show what had passed):
//        1  write of the interface byte got no good reply
//        2  read-back of the interface byte missing or different
//        3  read of the tail byte got no good reply
//        4  write of the tail byte got no good reply
//        5  read-back of the tail byte missing or different
//        6  save to EEPROM got no good reply
//        7  read of the scan-mode byte got no good reply
//        8  write of the scan-mode byte got no good reply
//        9  read-back of the scan-mode byte missing or different
//       10  write or read-back of the read-interval byte failed
//       11  write or read-back of the single-read-time byte failed
//
// Frames follow the manual, sections 8.2 to 8.4: 7E 00 <type> <len> <addr hi>
// <addr lo> <data> <crc hi> <crc lo>. The CRC (CRC-CCITT, polynomial 0x1021,
// initial value 0) covers <type> to <data>. The module answers 02 00 00 01
// <data> <crc hi> <crc lo>, and the CRC there covers the three bytes before it.
//
// TIM2 free-runs at 1 MHz (HSI 16 MHz / 16), so one count = 1 us.

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830)
#define RCC_APB1ENR   (*(volatile uint32_t *)0x40023840)
#define RCC_APB2ENR   (*(volatile uint32_t *)0x40023844)

#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000)
#define GPIOA_PUPDR   (*(volatile uint32_t *)0x4002000C)
#define GPIOA_AFRH    (*(volatile uint32_t *)0x40020024)
#define GPIOB_MODER   (*(volatile uint32_t *)0x40020400)
#define GPIOB_BSRR    (*(volatile uint32_t *)0x40020418)
#define GPIOC_MODER   (*(volatile uint32_t *)0x40020800)
#define GPIOC_BSRR    (*(volatile uint32_t *)0x40020818)

#define TIM2_CR1      (*(volatile uint32_t *)0x40000000)
#define TIM2_EGR      (*(volatile uint32_t *)0x40000014)
#define TIM2_CNT      (*(volatile uint32_t *)0x40000024)
#define TIM2_PSC      (*(volatile uint32_t *)0x40000028)
#define TIM2_ARR      (*(volatile uint32_t *)0x4000002C)

#define USART1_SR     (*(volatile uint32_t *)0x40011000)
#define USART1_DR     (*(volatile uint32_t *)0x40011004)
#define USART1_BRR    (*(volatile uint32_t *)0x40011008)
#define USART1_CR1    (*(volatile uint32_t *)0x4001100C)

#define SR_RXNE       (1u << 5)
#define SR_TC         (1u << 6)
#define SR_TXE        (1u << 7)

#define TARGET_PIN    7             // PB7, D1
#define APPROACH_PIN  8             // PB8, D2
#define BOARD_LED_PIN 13            // PC13, LOW = on

#define BRR_9600      1667u         // 16 MHz / 9600, see bringup/gm65

#define ZONE_INTERFACE 0x000D       // bits 1:0 = output interface
#define ZONE_TAIL      0x0060       // bit 0 = add tail, bits 6:5 = tail type
#define ZONE_MODE      0x0000       // bits 1:0 = scan mode (01 = command triggered)
#define ZONE_INTERVAL  0x0005       // whole byte = wait between two reads, 0.1 s units
#define ZONE_READ_TIME 0x0006       // whole byte = longest scan per start command, 0.1 s units
#define READ_TIME_VALUE 20          // 2.0 s (keep SCANNER_LISTEN_TIMEOUT_MS above this)

#define TYPE_READ  0x07
#define TYPE_WRITE 0x08
#define TYPE_SAVE  0x09

// CRC-BEGIN (checked on the Mac against the manual's worked examples in 8.2 to 8.4)
static uint16_t crc_ccitt(const uint8_t *p, int n) {
    uint16_t crc = 0;
    while (n--) {
        crc ^= (uint16_t)(*p++) << 8;
        for (int i = 0; i < 8; i++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

// Builds a 9-byte command frame into f.
static void build_frame(uint8_t *f, uint8_t type, uint16_t addr, uint8_t data) {
    f[0] = 0x7E;
    f[1] = 0x00;
    f[2] = type;
    f[3] = 0x01;
    f[4] = (uint8_t)(addr >> 8);
    f[5] = (uint8_t)(addr & 0xFF);
    f[6] = data;
    uint16_t crc = crc_ccitt(&f[2], 5);
    f[7] = (uint8_t)(crc >> 8);
    f[8] = (uint8_t)(crc & 0xFF);
}
// CRC-END

static void mode_output(volatile uint32_t *moder, int pin) {
    *moder &= ~(3u << (pin * 2));
    *moder |=  (1u << (pin * 2));
}

static void d1(int on)    { GPIOB_BSRR = on ? (1u << TARGET_PIN)   : (1u << (TARGET_PIN + 16)); }
static void d2(int on)    { GPIOB_BSRR = on ? (1u << APPROACH_PIN) : (1u << (APPROACH_PIN + 16)); }
static void board(int on) { GPIOC_BSRR = on ? (1u << (BOARD_LED_PIN + 16)) : (1u << BOARD_LED_PIN); }

static void delay_us(uint32_t us) {
    uint32_t start = TIM2_CNT;
    while ((TIM2_CNT - start) < us) { }
}

static void uart_send(const uint8_t *buf, int n) {
    for (int i = 0; i < n; i++) {
        while (!(USART1_SR & SR_TXE)) { }
        USART1_DR = buf[i];
    }
    while (!(USART1_SR & SR_TC)) { }
}

static int uart_getc(uint32_t timeout_us) {
    uint32_t t0 = TIM2_CNT;
    while ((TIM2_CNT - t0) < timeout_us) {
        if (USART1_SR & SR_RXNE) return (int)(USART1_DR & 0xFF);
    }
    return -1;
}

static void uart_flush(void) {
    while (USART1_SR & SR_RXNE) { (void)USART1_DR; }
}

// Waits for a 7-byte reply: 02 00 00 01 <data> <crc hi> <crc lo>.
// Returns 1 and stores <data> if the frame and its CRC are good.
static int read_reply(uint8_t *data, uint32_t byte_timeout_us) {
    uint8_t r[7];
    for (int n = 0; n < 7; n++) {
        int c = uart_getc(byte_timeout_us);
        if (c < 0) return 0;
        r[n] = (uint8_t)c;
    }
    if (r[0] != 0x02 || r[1] != 0x00 || r[2] != 0x00 || r[3] != 0x01) return 0;
    uint16_t crc = crc_ccitt(&r[2], 3);
    if (r[5] != (uint8_t)(crc >> 8) || r[6] != (uint8_t)(crc & 0xFF)) return 0;
    if (data) *data = r[4];
    return 1;
}

static int send_and_reply(const uint8_t *frame, uint8_t *data, uint32_t byte_timeout_us) {
    delay_us(100000);                               // let the module finish the last command
    uart_flush();
    uart_send(frame, 9);
    return read_reply(data, byte_timeout_us);
}

static int zone_read(uint16_t addr, uint8_t *value) {
    uint8_t f[9];
    build_frame(f, TYPE_READ, addr, 0x01);          // data = number of bytes to read
    return send_and_reply(f, value, 200000);
}

static int zone_write(uint16_t addr, uint8_t value) {
    uint8_t f[9];
    build_frame(f, TYPE_WRITE, addr, value);
    return send_and_reply(f, 0, 200000);
}

// Command 09 with address 0000 and data 00: save the zone bits to EEPROM.
static int zone_save(void) {
    uint8_t f[9];
    build_frame(f, TYPE_SAVE, 0x0000, 0x00);
    return send_and_reply(f, 0, 1000000);
}

static void blink_board(int times) {
    for (int i = 0; i < times; i++) {
        board(1); delay_us(250000);
        board(0); delay_us(250000);
    }
}

// Something failed: PC13 blinks the step number, pauses, repeats. D1 and D2 keep their state.
static void fail(int code) {
    while (1) {
        board(0);
        delay_us(2000000);
        for (int i = 0; i < code; i++) {
            board(1); delay_us(300000);
            board(0); delay_us(300000);
        }
    }
}

int main(void) {
    RCC_AHB1ENR |= (1u << 0) | (1u << 1) | (1u << 2);   // GPIOA, GPIOB, GPIOC
    RCC_APB1ENR |= (1u << 0);                           // TIM2
    RCC_APB2ENR |= (1u << 4);                           // USART1

    mode_output(&GPIOB_MODER, TARGET_PIN);
    mode_output(&GPIOB_MODER, APPROACH_PIN);
    mode_output(&GPIOC_MODER, BOARD_LED_PIN);
    d1(0); d2(0); board(0);

    TIM2_PSC = 15;
    TIM2_ARR = 0xFFFFFFFFu;
    TIM2_EGR = 1;
    TIM2_CR1 = 1;

    GPIOA_MODER = (GPIOA_MODER & ~((3u << 18) | (3u << 20))) | (2u << 18) | (2u << 20);
    GPIOA_AFRH  = (GPIOA_AFRH & ~(0xFFu << 4)) | (7u << 4) | (7u << 8);
    GPIOA_PUPDR = (GPIOA_PUPDR & ~(3u << 20)) | (1u << 20);

    USART1_BRR = BRR_9600;
    USART1_CR1 = (1u << 13) | (1u << 3) | (1u << 2);

    // 1. LED self-test
    d1(1); d2(1); board(1); delay_us(300000);
    d1(0); d2(0); board(0); delay_us(300000);

    // 2. Wait until the GM65 answers a read of the interface byte
    uint8_t iface;
    while (!zone_read(ZONE_INTERFACE, &iface)) delay_us(1000000);

    // 3. Show what the interface was set to
    delay_us(500000);
    blink_board((iface & 0x03) + 1);
    delay_us(500000);

    // 4a. Interface: bits 1:0 = 00 (serial port), the other bits unchanged
    uint8_t want = iface & (uint8_t)~0x03;
    uint8_t got = 0xFF;
    int step = 0;                                   // first failing step, 0 = none
    if (!zone_write(ZONE_INTERFACE, want)) {
        step = 1;
    } else if (!zone_read(ZONE_INTERFACE, &got) || got != want) {
        step = 2;
    } else {
        d1(1);
    }

    // 4b. Tail: bit 0 = 1 (add tail), bits 6:5 = 00 (CR), the other bits unchanged
    uint8_t tail;
    uint8_t tail_got = 0xFF;
    if (!zone_read(ZONE_TAIL, &tail)) {
        if (!step) step = 3;
    } else {
        uint8_t tail_want = (uint8_t)((tail & ~0x60) | 0x01);
        if (!zone_write(ZONE_TAIL, tail_want)) {
            if (!step) step = 4;
        } else if (!zone_read(ZONE_TAIL, &tail_got) || tail_got != tail_want) {
            if (!step) step = 5;
        } else {
            d2(1);
        }
    }

    // 4c. Scan mode: bits 1:0 = 01 (command triggered), the other bits unchanged
    uint8_t mode;
    uint8_t mode_got = 0xFF;
    if (!zone_read(ZONE_MODE, &mode)) {
        if (!step) step = 7;
    } else {
        uint8_t mode_want = (uint8_t)((mode & ~0x03) | 0x01);
        if (!zone_write(ZONE_MODE, mode_want)) {
            if (!step) step = 8;
        } else if (!zone_read(ZONE_MODE, &mode_got) || mode_got != mode_want) {
            if (!step) step = 9;
        }
    }

    // 4d. Read interval: the whole byte = 0 (no wait between reads)
    uint8_t interval_got = 0xFF;
    if (!zone_write(ZONE_INTERVAL, 0x00) ||
        !zone_read(ZONE_INTERVAL, &interval_got) || interval_got != 0x00) {
        if (!step) step = 10;
    }

    // 4e. Single read time: the whole byte = 2.0 s
    uint8_t read_time_got = 0xFF;
    if (!zone_write(ZONE_READ_TIME, READ_TIME_VALUE) ||
        !zone_read(ZONE_READ_TIME, &read_time_got) || read_time_got != READ_TIME_VALUE) {
        if (!step) step = 11;
    }

    // 4f. Save everything to EEPROM
    if (!zone_save() && !step) step = 6;

    // 5. Done, or blink the failing step number
    if (step) fail(step);

    while (1) { }
}

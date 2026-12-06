#include "scanner.h"
#include "scanner_io.h"
#include "../frame/frame.h"
#include "../drivers/uart/uart.h"
#include "../drivers/timers/timer.h"
#include "../drivers/pwm/pwm.h"

#define ERROR_FLASH_MS 1000
#define ERROR_BLINK_HALF_PERIOD_MS 125

// GM65 "start decoding" command, same frame the bring-up uses (AB CD = skip the CRC check)
static const uint8_t startScan[] = {0x7E, 0x00, 0x08, 0x01, 0x00, 0x02, 0x01, 0xAB, 0xCD};

static uint8_t errorActive;
static uint32_t errorStart;

void scannerSendTrigger(void) {
    for (uint8_t i = 0; i < sizeof startScan; i++) {
        uartTxEnqueue(&uart1, startScan[i]);
    }
}

void scannerSendBarcode(const uint8_t *data, uint8_t len) {
    uint8_t frame[FRAME_MAX_DATA + 3];
    int frameLen = frameEncodeBarcode(frame, data, len);

    if (frameLen < 0) return;

    for (int i = 0; i < frameLen; i++) {
        uartTxEnqueue(&uart2, frame[i]);
    }
}

void scannerSignalError(void) {
    errorActive = 1;
    errorStart = tick;
}

uint8_t scannerErrorActive(void) {
    return errorActive;
}

void scannerIoUpdate(void) {
    if (!errorActive) return;

    uint32_t elapsed = tick - errorStart;
    uint16_t duty = 0;

    if (elapsed >= ERROR_FLASH_MS) {
        errorActive = 0;
    }
    else if ((elapsed / ERROR_BLINK_HALF_PERIOD_MS) % 2 == 0) {
        duty = 1000;
    }

    pwmSetDuty(PWM_CH_TARGET, duty);
    pwmSetDuty(PWM_CH_APPROACH, duty);
}

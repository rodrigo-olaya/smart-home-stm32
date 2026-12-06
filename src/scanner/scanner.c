#include "scanner.h"

typedef enum {
    Idle = 0,
    WaitingForAck,
    Listening,
    Reading,
    Error
} barcodeScannerStateMachineState_t;

static barcodeScannerStateMachineState_t barcodeScannerStateMachineState;

static uint8_t current[MAX_CODE_LEN];   // code being collected
static uint8_t currentLen;              // bytes collected so far

static uint8_t previous[MAX_CODE_LEN];  // last code sent to the Pi
static uint8_t previousLen;             // 0 = nothing remembered

static uint32_t triggerTick;
static uint32_t listenTick;
static uint8_t triggerAttempts = 0;

static uint8_t itemNotPresentAfterError = 0;

static const uint8_t ack[ACK_LEN] = {02, 00, 00, 01, 00, 0x33, 0x31};

void scannerInit(void) {
    barcodeScannerStateMachineState = Idle;
    currentLen = 0;
    previousLen = 0;
    triggerAttempts = 0;
}
void scannerUpdate(uint8_t present, uint32_t nowMs) {
    if (present == 1 && barcodeScannerStateMachineState == Idle) {
        scannerSendTrigger();
        barcodeScannerStateMachineState = WaitingForAck;
        triggerTick = nowMs;
        triggerAttempts++;
    }
    else if (present == 1 && 
        barcodeScannerStateMachineState == WaitingForAck && 
        nowMs - triggerTick > SCANNER_ACK_TIMEOUT_MS) {
            if (triggerAttempts <= SCANNER_MAX_RETRIES) {
                scannerSendTrigger();
                triggerAttempts++;
            }
            else {
                barcodeScannerStateMachineState = Error;
                scannerSignalError();
            }
    }
    // else if (present == 1 && barcodeScannerStateMachineState == WaitingForAck)
    else if (barcodeScannerStateMachineState == Error && present == 0) {
        itemNotPresentAfterError = 1;
    }
    else if (barcodeScannerStateMachineState == Error && present == 1 && itemNotPresentAfterError == 1 ) {
        itemNotPresentAfterError = 0;
        barcodeScannerStateMachineState = Listening;
    }
    else if (present == 1 &&
        barcodeScannerStateMachineState == Listening &&
        nowMs - listenTick > SCANNER_LISTEN_TIMEOUT_MS) {
            scannerSendTrigger();
            barcodeScannerStateMachineState = WaitingForAck;
            triggerTick = nowMs;
            triggerAttempts++;
    }
}
void scannerOnByte(uint8_t byte, uint32_t nowMs) {

    if (barcodeScannerStateMachineState == WaitingForAck) {
        if (currentLen <= ACK_LEN) {
            current[currentLen] = byte;
            currentLen++;
        }
        else {
            uint8_t acked = 0;
            for (int i = 0; i < ACK_LEN; i++) {
                if (current[i] == ack[i]) {
                    acked = 1;
                    triggerAttempts = 0;
                    continue;
                }
                else {
                    currentLen = 0;
                    return;
                }
            }
            if (acked == 1) {
                barcodeScannerStateMachineState = Listening;
                listenTick = nowMs;
                currentLen = 0;
                triggerAttempts = 0;
            }
        }
        return;
    }
    // barcodeScannerStateMachineState = Reading;
    if (byte == '\r') {
        current[currentLen] = byte;
        currentLen++;

        if (currentLen != previousLen) {
            // we good

        }

        for (int i = 0; i < currentLen; i++) {
            if (previous[i] == current[i]) {
                if (previous[i] == '\r') {
                    // back to listening
                    barcodeScannerStateMachineState = Listening;
                }
            }
            else {
                // we good
                barcodeScannerStateMachineState = Listening;
            }
            previous[i] = current[i];
        }
        previousLen = currentLen;
        
    } else {
        if (currentLen < MAX_CODE_LEN) {
            current[currentLen] = byte;
            currentLen++;
        }
    }
}

#pragma once
#include <stdint.h>

#define SCANNER_MAX_RETRIES 3
#define SCANNER_ACK_TIMEOUT_MS 200
#define SCANNER_LISTEN_TIMEOUT_MS 2500   // just above the GM65's single read time (gm65cfg: 2 s)
#define SCANNER_END_SILENCE_MS 50

#define MAX_CODE_LEN 48

#define ACK_LEN 7

void scannerInit(void);
void scannerUpdate(uint8_t present, uint32_t nowMs);
void scannerOnByte(uint8_t byte, uint32_t nowMs);
void scannerSendTrigger(void);
void scannerSendBarcode(const uint8_t *data, uint8_t len);
void scannerSignalError(void);


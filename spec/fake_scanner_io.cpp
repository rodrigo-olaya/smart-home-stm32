#include <cstring>
#include "fake_scanner_io.h"

extern "C" {
#include "scanner/scanner.h"
}

// Fixed arrays, so CppUTest's leak detector has nothing to complain about
static const int MAX_RECORDED = 8;
static int triggers;
static int errors;
static int barcodes;
static char recorded[MAX_RECORDED][256];

void fakeReset() {
    triggers = 0;
    errors = 0;
    barcodes = 0;
    memset(recorded, 0, sizeof recorded);
}

int fakeTriggerCount() { return triggers; }
int fakeErrorCount()   { return errors; }
int fakeBarcodeCount() { return barcodes; }

const char *fakeBarcode(int i) {
    if (i < 0 || i >= barcodes || i >= MAX_RECORDED) return "";
    return recorded[i];
}

extern "C" void scannerSendTrigger(void) { triggers++; }

extern "C" void scannerSignalError(void) { errors++; }

extern "C" void scannerSendBarcode(const uint8_t *data, uint8_t len) {
    if (barcodes < MAX_RECORDED) memcpy(recorded[barcodes], data, len);
    barcodes++;
}

#ifndef FAKE_SCANNER_IO_H
#define FAKE_SCANNER_IO_H

// Stands in for the GM65 TX line, the Pi link and the user-facing error signal.
// It only records what the scanner module asked for.

void fakeReset();

int fakeTriggerCount();   // start-scan commands sent to the GM65
int fakeErrorCount();     // times the user was told something went wrong
int fakeBarcodeCount();   // barcodes sent to the Pi

// The i-th barcode sent to the Pi, as a C string ("" if there is none)
const char *fakeBarcode(int i);

#endif

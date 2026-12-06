#pragma once
#include <stdint.h>

// Real outputs for the scanner module (scannerSendTrigger, scannerSendBarcode and
// scannerSignalError live in scanner_io.c). The error cue is a non-blocking LED flash.

// Call every main-loop pass: runs the error flash
void scannerIoUpdate(void);

// 1 while the error flash is running, so the caller can keep other code off the LEDs
uint8_t scannerErrorActive(void);

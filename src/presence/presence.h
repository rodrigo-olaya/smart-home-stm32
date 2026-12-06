#pragma once
#include <stdint.h>

#define PRESENCE_MAX_CM       50
#define PRESENCE_ENTER_COUNT  3    // about 180 ms at one reading every 60 ms
#define PRESENCE_EXIT_COUNT   3

// Call once at boot, and to forget any half-counted run of readings.
void presenceInit(void);

// Call with every sonar reading in cm (0 = no echo).
// Returns 1 while an item is present, 0 otherwise.
uint8_t presenceUpdate(uint16_t distanceCm);

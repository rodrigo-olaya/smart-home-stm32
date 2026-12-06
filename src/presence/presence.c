#include "presence.h"

static uint8_t presenceEntryCounter;
static uint8_t presenceExitCounter;
static uint8_t present;

void presenceInit(void) {
    presenceEntryCounter = 0;
    presenceExitCounter = 0;
    present = 0;
}

uint8_t presenceUpdate(uint16_t distanceCm) {
    if (present == 0 && distanceCm <= PRESENCE_MAX_CM && distanceCm != 0) {
        if (presenceEntryCounter >= PRESENCE_ENTER_COUNT - 1) {
            presenceEntryCounter = 0;
            present = 1;
        }
        else {
            presenceEntryCounter++;
        }
    }
    else if (present == 1 && distanceCm <= PRESENCE_MAX_CM && distanceCm != 0) {
        presenceExitCounter = 0;
    }
    else if (present == 1 && (distanceCm > PRESENCE_MAX_CM || distanceCm == 0)) {
        if (presenceExitCounter >= PRESENCE_EXIT_COUNT - 1) {
            presenceExitCounter = 0;
            present = 0;
        }
        else {
            presenceExitCounter++;
        }
    }
    else if (present == 0 && (distanceCm > PRESENCE_MAX_CM || distanceCm == 0)) {
        presenceEntryCounter = 0;
    }
    return present;
}

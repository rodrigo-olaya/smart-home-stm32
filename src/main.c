#include <stdint.h>
#include "drivers/uart/uart.h"
#include "drivers/timers/timer.h"
#include "drivers/gpio/gpio.h"
#include "drivers/sonar/sonar.h"
#include "drivers/exti/exti.h"
#include "drivers/pwm/pwm.h"
#include "heartbeatHandler/heartbeatHandler.h"
#include "positionHandler/positionHandler.h"
#include "presence/presence.h"
#include "scanner/scanner.h"
#include "scanner/scanner_io.h"

void main() {
    gpioInit();
    uartInit();
    initTimers();
    sonarInit();
    extiInit();
    pwmInit();
    presenceInit();
    scannerInit();

    uint32_t startTick = tick;
    triggerSonar();

    uint8_t present = 0;

    while (1) {
        // uartSendByte('B');
        // uint32_t start = tick;
        // while (tick - start < 1000);

        // Everything the GM65 sent since the last pass goes to the scanner module
        int16_t received;
        while ((received = uartRxDequeue(&uart1)) != -1) {
            scannerOnByte((uint8_t)received, tick);
        }

        // One sonar reading every 60 ms: it feeds both the guide LEDs and the presence check
        if (tick - lastSonarTrigger >= 60) {
            uint16_t distanceCm = handleSonar();
            present = presenceUpdate(distanceCm);
            if (!scannerErrorActive()) {
                handlePosition(distanceCm);
            }
        }

        scannerUpdate(present, tick);
        scannerIoUpdate();

        if (tick - lastHeartbeat >= 1000) {
            handleHeartbeat();
        }
        // while (tick - start < 1000);
    }
}
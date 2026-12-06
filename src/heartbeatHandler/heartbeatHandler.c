#include "heartbeatHandler.h"

volatile uint32_t lastHeartbeat;

void handleHeartbeat() {
    uartTxEnqueue(&uart2, 0xAA);
    uartTxEnqueue(&uart2, 0x01);
    uartTxEnqueue(&uart2, 'H');
    uartTxEnqueue(&uart2, 'B');
    uartTxEnqueue(&uart2, 'H');
    uartTxEnqueue(&uart2, 'B');
    lastHeartbeat = tick;
}   
#include "uart.h"

static const int clock = 16000000; // 16MH
static const int baud = 9600;
static const int baudMantissa = clock / (16 * baud);
static const int baudFraction = ((clock % (16 * baud)) * 16) / (16 * baud);  // = 2

uart_t uart1 = { .port = pUSART1 };
uart_t uart2 = { .port = pUSART2 };



// typedef struct {
//     Circular_Buffer_t uartTxBuffer;
//     Circular_Buffer_t uartRxBuffer;
//     USART_RegDef_t *port;
// } uart2_t;

// The part of setup that is identical for every port: 9600 8N1, RX interrupt on
static void uartEnable(uart_t *uart) {
    uart->port->CR1 |= (1 << USART_CR1_RE); // Enable RE
    uart->port->CR1 |= (1 << USART_CR1_TE); // Enable TE
    uart->port->BRR |= (baudMantissa << 4) | baudFraction; //9600 baud
    uart->port->CR1 |= (1 << USART_CR1_UE); // Enable UE

    uart->port->CR1 |= (1 << USART_CR1_RXNEIE);
}

void uartInit() {
    // USART2: Pi link on PA2 (TX) / PA3 (RX)
    pRCC->APB1ENR |= (1 << RCC_APB1ENR_USART2_EN);

    pGPIOA->MODER &= ~(3 << (TX_PIN * 2));
    pGPIOA->MODER &= ~(3 << (RX_PIN * 2));

    pGPIOA->MODER |= (MODER_ALT_FUNC << (TX_PIN * 2));
    pGPIOA->MODER |= (MODER_ALT_FUNC << (RX_PIN * 2));

    pGPIOA->AFR[0] &= ~(GPIO_AF15 << (TX_PIN * 4));
    pGPIOA->AFR[0] &= ~(GPIO_AF15 << (RX_PIN * 4));

    pGPIOA->AFR[0] |= (GPIO_AF7 << (TX_PIN * 4));
    pGPIOA->AFR[0] |= (GPIO_AF7 << (RX_PIN * 4));

    // pUSART2->CR1 |= (1 << USART_CR1_RE); // Enable RE
    // pUSART2->CR1 |= (1 << USART_CR1_TE); // Enable TE
    // pUSART2->BRR |= (baudMantissa << 4) | baudFraction; //9600 baud
    // pUSART2->CR1 |= (1 << USART_CR1_UE); // Enable UE

    // pUSART2->CR1 |= (1 << USART_CR1_RXNEIE);

    *NVIC_ISER1 |= (1 << ISER1_UART2_POSITION);

    uartEnable(&uart2);

    // USART1: GM65 scanner on PA9 (TX) / PA10 (RX). It is on APB2 and pins 8+ use AFR[1].
    pRCC->APB2ENR |= (1 << RCC_APB2ENR_USART1_EN);

    pGPIOA->MODER &= ~(3 << (USART1_TX_PIN * 2));
    pGPIOA->MODER &= ~(3 << (USART1_RX_PIN * 2));

    pGPIOA->MODER |= (MODER_ALT_FUNC << (USART1_TX_PIN * 2));
    pGPIOA->MODER |= (MODER_ALT_FUNC << (USART1_RX_PIN * 2));

    pGPIOA->AFR[1] &= ~(GPIO_AF15 << ((USART1_TX_PIN - 8) * 4));
    pGPIOA->AFR[1] &= ~(GPIO_AF15 << ((USART1_RX_PIN - 8) * 4));

    pGPIOA->AFR[1] |= (GPIO_AF7 << ((USART1_TX_PIN - 8) * 4));
    pGPIOA->AFR[1] |= (GPIO_AF7 << ((USART1_RX_PIN - 8) * 4));

    // Pull-up on RX so the line idles high with the GM65 unplugged
    pGPIOA->PUPDR &= ~(3 << (USART1_RX_PIN * 2));
    pGPIOA->PUPDR |= (GPIO_PULL_UP << (USART1_RX_PIN * 2));

    *NVIC_ISER1 |= (1 << ISER1_UART1_POSITION);

    uartEnable(&uart1);
}

int uartTxEnqueue(uart_t *uart, uint8_t byteToEnqueue) {
    if ((uart->uartTxBuffer.tail + 1) % UART_BUF_MAX != uart->uartTxBuffer.head) {
        uart->uartTxBuffer.buffer[uart->uartTxBuffer.tail] = byteToEnqueue; 
        uart->uartTxBuffer.tail = (uart->uartTxBuffer.tail + 1) % UART_BUF_MAX;
        uart->port->CR1 |= (1 << USART_CR1_TXEIE);
    }
    else {
        return -1;
    }
    return 0;
}

int16_t uartTxDequeue(uart_t *uart) {
    int16_t dequeued;
    if (uart->uartTxBuffer.head != uart->uartTxBuffer.tail) {
        dequeued = uart->uartTxBuffer.buffer[uart->uartTxBuffer.head];
        uart->uartTxBuffer.head = (uart->uartTxBuffer.head + 1) % UART_BUF_MAX;
    }
    else {
        uart->port->CR1 &= ~(1 << USART_CR1_TXEIE);
        return -1;
    }
    return dequeued;
}

int uartRxEnqueue(uart_t *uart) {
    uint8_t data = (uint8_t)uart->port->DR;

    if ((uart->uartRxBuffer.tail + 1) % UART_BUF_MAX != uart->uartRxBuffer.head) {
        uart->uartRxBuffer.buffer[uart->uartRxBuffer.tail] = data;
        uart->uartRxBuffer.tail = (uart->uartRxBuffer.tail + 1) % UART_BUF_MAX;
    }
    else {
        return -1;
    }

    return 0;
}

int16_t uartRxDequeue(uart_t *uart) {
    int16_t dequeued;
    if (uart->uartRxBuffer.head != uart->uartRxBuffer.tail) {
        dequeued = uart->uartRxBuffer.buffer[uart->uartRxBuffer.head];
        uart->uartRxBuffer.head = (uart->uartRxBuffer.head + 1) % UART_BUF_MAX;
    }
    else {
        return -1;
    }
    return dequeued;
}


void uartISR() {
    if (uart1.port->SR & (1 << USART_SR_RXNE)){
        int enqueued = uartRxEnqueue(&uart1);
    }
    if (uart1.port->SR & (1 << USART_SR_TXE)){
        int16_t dequeued = uartTxDequeue(&uart1);
        if (dequeued != -1) {
            uart1.port->DR = (uint8_t)dequeued;
        }
        else {
            // buffer is empty
        }
    }
    if (uart2.port->SR & (1 << USART_SR_RXNE)){
        int enqueued = uartRxEnqueue(&uart2);
    }
    if (uart2.port->SR & (1 << USART_SR_TXE)){
        int16_t dequeued = uartTxDequeue(&uart2);
        if (dequeued != -1) {
            uart2.port->DR = (uint8_t)dequeued;
        }
        else {
            // buffer is empty
        }
    }
}
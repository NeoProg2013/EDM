#include "usart2.h"
#include "core.h"

// PD5 - TX
// PD6 - RX
// DMA1 Stream5 Channel 4 - USART2_RX (circular)
// DMA1 Stream6 Channel 4 - USART2_TX (normal)
#define USART2_TX_PIN       (GPIO_PIN_5)
#define USART2_TX_PORT      (GPIOD)
#define USART2_RX_PIN       (GPIO_PIN_6)
#define USART2_RX_PORT      (GPIOD)

static UART_HandleTypeDef g_usart2 = {};

static uint8_t  g_rx_buffer[512] = {};
static uint32_t g_rx_tail = 0;

static uint8_t  g_tx_buffer[512] = {};
static uint32_t g_tx_size = 0;
static bool     g_tx_is_started = false;



/// ***************************************************************************
/// @brief Initialize USART2 (PD5 TX, PD6 RX, 115200 8N1) with DMA RX/TX
/// ***************************************************************************
void usart2_init() {
    // Setup TX pin
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin       = USART2_TX_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(USART2_TX_PORT, &gpio);

    // Setup RX pin
    gpio.Pin       = USART2_RX_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(USART2_RX_PORT, &gpio);

    // Setup USART
    g_usart2.Instance          = USART2;
    g_usart2.Init.BaudRate     = 115200;
    g_usart2.Init.WordLength   = UART_WORDLENGTH_8B;
    g_usart2.Init.StopBits     = UART_STOPBITS_1;
    g_usart2.Init.Parity       = UART_PARITY_NONE;
    g_usart2.Init.Mode         = UART_MODE_TX_RX;
    g_usart2.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    g_usart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&g_usart2) != HAL_OK) {
        while (1);
    }

    // Setup RX DMA: peripheral to memory, circular
    DMA1_Stream5->CR   = 0;
    DMA1_Stream5->PAR  = (uint32_t)&USART2->DR;
    DMA1_Stream5->M0AR = (uint32_t)g_rx_buffer;
    DMA1_Stream5->NDTR = std::size(g_rx_buffer);
    DMA1_Stream5->CR   = DMA_SxCR_CHSEL_2 | DMA_SxCR_MINC | DMA_SxCR_CIRC;
    DMA1_Stream5->CR  |= DMA_SxCR_EN;

    // Setup TX DMA: memory to peripheral, normal
    DMA1_Stream6->CR   = 0;
    DMA1_Stream6->PAR  = (uint32_t)&USART2->DR;
    DMA1_Stream6->CR   = DMA_SxCR_CHSEL_2 | DMA_SxCR_MINC | DMA_SxCR_DIR_0;

    SET_BIT(USART2->CR3, USART_CR3_DMAR | USART_CR3_DMAT);
}

/// ***************************************************************************
/// @brief Read received bytes from RX buffer
/// @param data Pointer to output buffer.
/// @param size Output buffer size in bytes.
/// @return number of bytes read
/// ***************************************************************************
uint16_t usart2_read(uint8_t* data, uint16_t size) {
    uint32_t rx_head = (std::size(g_rx_buffer) - DMA1_Stream5->NDTR) % std::size(g_rx_buffer);

    uint16_t count = 0;
    while (g_rx_tail != rx_head && count < size) {
        data[count++] = g_rx_buffer[g_rx_tail];
        g_rx_tail = (g_rx_tail + 1) % std::size(g_rx_buffer);
    }
    return count;
}

/// ***************************************************************************
/// @brief Append bytes to TX buffer, all or nothing
/// @param data Pointer to data buffer.
/// @param size Buffer size in bytes.
/// @return false if transmission is in progress or there is not enough space
/// ***************************************************************************
bool usart2_write(const uint8_t* data, uint16_t size) {
    if (usart2_is_tx_busy()) {
        return false; // TX buffer locked while TX is in progress
    }
    if (size > std::size(g_tx_buffer) - g_tx_size) {
        while (1); // TX buffer overflow
    }

    memcpy(&g_tx_buffer[g_tx_size], data, size);
    g_tx_size += size;

    return true;
}

/// ***************************************************************************
/// @brief Start transmission of TX buffer content
/// @return false if transmission is in progress or TX buffer is empty
/// ***************************************************************************
bool usart2_start_tx() {
    if (usart2_is_tx_busy() || g_tx_size == 0) {
        return false;
    }

    DMA1->HIFCR = DMA_HIFCR_CTCIF6 | DMA_HIFCR_CHTIF6 | DMA_HIFCR_CTEIF6 | DMA_HIFCR_CDMEIF6 | DMA_HIFCR_CFEIF6;
    DMA1_Stream6->M0AR = (uint32_t)g_tx_buffer;
    DMA1_Stream6->NDTR = g_tx_size;
    DMA1_Stream6->CR  |= DMA_SxCR_EN;
    g_tx_is_started = true;

    return true;
}

/// ***************************************************************************
/// @brief Check whether transmission is in progress
/// @return true if TX buffer is being transmitted
/// ***************************************************************************
bool usart2_is_tx_busy() {
    if (DMA1_Stream6->CR & DMA_SxCR_EN) {
        return true;
    }
    
    if (g_tx_is_started) {
        g_tx_is_started = false;
        g_tx_size = 0; // Previous transfer done, release buffer
    }
    return false;
}

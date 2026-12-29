#include "spi1.h"
#include "stm32f4xx_hal.h"

static SPI_HandleTypeDef spi1 = {};

// PA4 - CS
// PA5 - SCK
// PA7 - MOSI
#define SPI1_CS_PIN     (GPIO_PIN_4)
#define SPI1_CS_PORT    (GPIOA)
#define SPI1_SCK_PIN    (GPIO_PIN_5)
#define SPI1_SCK_PORT   (GPIOA)
// #define SPI1_MISO_PIN   (GPIO_PIN_6)
// #define SPI1_MISO_PORT  (GPIOA)
#define SPI1_MOSI_PIN   (GPIO_PIN_7)
#define SPI1_MOSI_PORT  (GPIOA)

/// ***************************************************************************
/// @brief Initialize SPI
/// ***************************************************************************
void spi1_init() {
    // Setup CS pin
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = SPI1_CS_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(SPI1_CS_PORT, &gpio);
    HAL_GPIO_WritePin(SPI1_CS_PORT, SPI1_CS_PIN, GPIO_PIN_SET);

    // Setup SPI1 pins
    gpio.Pin       = SPI1_SCK_PIN | SPI1_MOSI_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF5_SPI1;
    HAL_GPIO_Init(GPIOA, &gpio);

    // Setup SPI
    spi1.Instance               = SPI1;
    spi1.Init.Mode              = SPI_MODE_MASTER;         // Master mode
    spi1.Init.Direction         = SPI_DIRECTION_2LINES;
    spi1.Init.DataSize          = SPI_DATASIZE_8BIT;       // 8 bit
    spi1.Init.CLKPolarity       = SPI_POLARITY_LOW;        // CPOL = 0
    spi1.Init.CLKPhase          = SPI_PHASE_1EDGE;         // CPHA = 0
    spi1.Init.NSS               = SPI_NSS_SOFT;
    spi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2; // 84 MHz / 2 = 42 MHz
    spi1.Init.FirstBit          = SPI_FIRSTBIT_MSB;        // MSB first
    if (HAL_SPI_Init(&spi1) != HAL_OK) {
        while(1);
    }
    __HAL_SPI_ENABLE(&spi1); // spi1_write() bypasses HAL and expects SPE set
}

/// ***************************************************************************
/// @brief Pull CS low to select SPI device.
/// ***************************************************************************
void spi1_select() {
    HAL_GPIO_WritePin(SPI1_CS_PORT, SPI1_CS_PIN, GPIO_PIN_RESET);
}

/// ***************************************************************************
/// @brief Release CS high to deselect SPI device.
/// ***************************************************************************
void spi1_deselect() {
    HAL_GPIO_WritePin(SPI1_CS_PORT, SPI1_CS_PIN, GPIO_PIN_SET);
}

/// ***************************************************************************
/// @brief Transmit data buffer over SPI.
/// @param data Pointer to data buffer.
/// @param size Buffer size in bytes.
/// ***************************************************************************
void spi1_write(uint8_t* data, uint16_t size) {
    SPI_TypeDef* spi = spi1.Instance;

    for (uint16_t i = 0; i < size; ++i) {
        while (!(spi->SR & SPI_SR_TXE)) {}
        spi->DR = data[i];
    }

    // Wait end of transfer
    while (!(spi->SR & SPI_SR_TXE)) {}
    while (spi->SR & SPI_SR_BSY) {}

    // Clear OVR: RX data is not read in 2-line mode
    (void)spi->DR;
    (void)spi->SR;
}

/// ***************************************************************************
/// @brief  Exchange bytes in place over SPI1
/// @param  data: writable buffer for the transmitted and received bytes
/// @param  size: number of bytes to exchange
/// @return True if HAL reports a successful transfer
/// ***************************************************************************
bool spi1_exchange(uint8_t* data, uint16_t size) {
    return HAL_SPI_TransmitReceive(&spi1, data, data, size, 25) == HAL_OK;
}

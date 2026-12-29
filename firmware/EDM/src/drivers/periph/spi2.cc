#include "spi2.h"
#include "core.h"

static SPI_HandleTypeDef spi2 = {};

// PC0  - CS
// PB10 - SCK
// PC3  - MOSI
// PC2  - MISO
#define SPI2_CS_PIN     (GPIO_PIN_0)
#define SPI2_CS_PORT    (GPIOC)
#define SPI2_SCK_PIN    (GPIO_PIN_10)
#define SPI2_SCK_PORT   (GPIOB)
#define SPI2_MOSI_PIN   (GPIO_PIN_3)
#define SPI2_MOSI_PORT  (GPIOC)
#define SPI2_MISO_PIN   (GPIO_PIN_2)
#define SPI2_MISO_PORT  (GPIOC)



/// ***************************************************************************
/// @brief  Initialize SPI2
/// ***************************************************************************
void spi2_init() {
    // Setup CS pin
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = SPI2_CS_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(SPI2_CS_PORT, &gpio);
    HAL_GPIO_WritePin(SPI2_CS_PORT, SPI2_CS_PIN, GPIO_PIN_SET);

    // Setup SCK pin
    gpio.Pin       = SPI2_SCK_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(SPI2_SCK_PORT, &gpio);

    // Setup MOSI pin
    gpio.Pin       = SPI2_MOSI_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(SPI2_MOSI_PORT, &gpio);

    // Setup MISO pin
    gpio.Pin       = SPI2_MISO_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(SPI2_MISO_PORT, &gpio);

    // Setup SPI
    spi2.Instance               = SPI2;
    spi2.Init.Mode              = SPI_MODE_MASTER;
    spi2.Init.Direction         = SPI_DIRECTION_2LINES;
    spi2.Init.DataSize          = SPI_DATASIZE_8BIT;
    spi2.Init.CLKPolarity       = SPI_POLARITY_LOW;
    spi2.Init.CLKPhase          = SPI_PHASE_1EDGE;
    spi2.Init.NSS               = SPI_NSS_SOFT;
    spi2.Init.FirstBit          = SPI_FIRSTBIT_MSB;
    spi2.Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
    spi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_128; // 42 MHz / 128 = 328 kHz
    if (HAL_SPI_Init(&spi2) != HAL_OK) {
        while (1);
    }
}

/// ***************************************************************************
/// @brief Switch SPI to fast speed mode
/// ***************************************************************************
void spi2_set_fast_speed() {
    spi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4; // 10.5 MHz
    if (HAL_SPI_Init(&spi2) != HAL_OK) {
        while (1);
    }
}

/// ***************************************************************************
/// @brief Pull CS low to select SPI device.
/// ***************************************************************************
void spi2_select()   { 
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_RESET);
}

/// ***************************************************************************
/// @brief Release CS high to deselect SPI device.
/// ***************************************************************************
void spi2_deselect() { 
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_0, GPIO_PIN_SET);
}

/// ***************************************************************************
/// @brief  Transmit bytes over SPI2
/// @param  data: buffer containing the bytes to transmit
/// @param  size: number of bytes to transmit
/// @return True if HAL reports a successful transfer
/// ***************************************************************************
bool spi2_write(uint8_t* data, uint16_t size) {
    return HAL_SPI_Transmit(&spi2, data, size, 25) == HAL_OK;
}

/// ***************************************************************************
/// @brief  Exchange bytes in place over SPI2
/// @param  data: writable buffer for the transmitted and received bytes
/// @param  size: number of bytes to exchange
/// @return True if HAL reports a successful transfer
/// ***************************************************************************
bool spi2_exchange(uint8_t* data, uint16_t size) {
    return HAL_SPI_TransmitReceive(&spi2, data, data, size, 25) == HAL_OK;
}

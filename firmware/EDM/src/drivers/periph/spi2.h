#ifndef SPI2_H
#define SPI2_H
#include <stdbool.h>
#include <stdint.h>

/// ***************************************************************************
/// @brief Initialize SPI
/// ***************************************************************************
void spi2_init();

/// ***************************************************************************
/// @brief Switch SPI to fast speed mode
/// ***************************************************************************
void spi2_set_fast_speed();

/// ***************************************************************************
/// @brief Pull CS low to select SPI device.
/// ***************************************************************************
void spi2_select();

/// ***************************************************************************
/// @brief Release CS high to deselect SPI device.
/// ***************************************************************************
void spi2_deselect();

/// ***************************************************************************
/// @brief Transmit data buffer over SPI.
/// @param data Pointer to data buffer.
/// @param size Buffer size in bytes.
/// ***************************************************************************
bool spi2_write(uint8_t* data, uint16_t size);

/// ***************************************************************************
/// @brief Exchange bytes in place: each transmitted byte is replaced by the received byte.
/// @param data Pointer to data buffer.
/// @param size Buffer size in bytes.
/// ***************************************************************************
bool spi2_exchange(uint8_t* data, uint16_t size);

#endif // SPI2_H

#ifndef _SPI1_H_
#define	_SPI1_H_
#include <stdint.h>

/// ***************************************************************************
/// @brief Initialize SPI
/// ***************************************************************************
void spi1_init();

/// ***************************************************************************
/// @brief Pull CS low to select SPI device.
/// ***************************************************************************
void spi1_select();

/// ***************************************************************************
/// @brief Release CS high to deselect SPI device.
/// ***************************************************************************
void spi1_deselect();

/// ***************************************************************************
/// @brief Transmit data buffer over SPI.
/// @param data Pointer to data buffer.
/// @param size Buffer size in bytes.
/// ***************************************************************************
void spi1_write(uint8_t* data, uint16_t size);

/// ***************************************************************************
/// @brief Exchange bytes in place: each transmitted byte is replaced by the received byte.
/// @param data Pointer to data buffer.
/// @param size Buffer size in bytes.
/// ***************************************************************************
bool spi1_exchange(uint8_t* data, uint16_t size);

#endif // _SPI1_H_

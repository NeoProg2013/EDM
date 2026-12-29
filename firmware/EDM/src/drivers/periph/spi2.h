#ifndef SPI2_H
#define SPI2_H
#include "core.h"

/// ***************************************************************************
/// @brief  Initialize SPI2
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
/// @brief  Transmit bytes over SPI2
/// @param  data: buffer containing the bytes to transmit
/// @param  size: number of bytes to transmit
/// @return True if HAL reports a successful transfer
/// ***************************************************************************
bool spi2_write(uint8_t* data, uint16_t size);

/// ***************************************************************************
/// @brief  Exchange bytes in place over SPI2
/// @param  data: writable buffer for the transmitted and received bytes
/// @param  size: number of bytes to exchange
/// @return True if HAL reports a successful transfer
/// ***************************************************************************
bool spi2_exchange(uint8_t* data, uint16_t size);

#endif // SPI2_H

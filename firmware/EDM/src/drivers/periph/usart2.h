#ifndef USART2_H
#define USART2_H
#include "core.h"

/// ***************************************************************************
/// @brief Initialize USART2 (PD5 TX, PD6 RX, 115200 8N1) with DMA RX/TX
/// ***************************************************************************
void usart2_init();

/// ***************************************************************************
/// @brief Read received bytes from RX buffer
/// @param data Pointer to output buffer.
/// @param size Output buffer size in bytes.
/// @return number of bytes read
/// ***************************************************************************
uint16_t usart2_read(uint8_t* data, uint16_t size);

/// ***************************************************************************
/// @brief Append bytes to TX buffer, all or nothing
/// @param data Pointer to data buffer.
/// @param size Buffer size in bytes.
/// @return false if transmission is in progress or there is not enough space
/// ***************************************************************************
bool usart2_write(const uint8_t* data, uint16_t size);

/// ***************************************************************************
/// @brief Start transmission of TX buffer content
/// @return false if transmission is in progress or TX buffer is empty
/// ***************************************************************************
bool usart2_start_tx();

/// ***************************************************************************
/// @brief Check whether transmission is in progress
/// @return true if TX buffer is being transmitted
/// ***************************************************************************
bool usart2_is_tx_busy();

#endif // USART2_H

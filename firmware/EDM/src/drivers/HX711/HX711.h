#ifndef _HX711_H_
#define _HX711_H_
#include "stm32f4xx_hal.h"

class hx711_t {
protected:
    // Serial Data Output Pin
    GPIO_TypeDef* m_dout_port   { };
    uint16_t m_dout_pin         { };

    // Power Down and Serial Clock Input Pin
    GPIO_TypeDef* m_sck_port    { };
    uint16_t m_sck_pin          { };

    uint8_t m_gain              { }; // Amplification factor
    int32_t m_offset            { }; // Used for tare weight

public:
    /// ***************************************************************************
    /// @brief  Configure the HX711 pins and select the gain for the next read
    /// @param  dout_port: GPIO port for the HX711 data output
    /// @param  dout_pin: GPIO pin mask for the HX711 data output
    /// @param  sck_port: GPIO port for the HX711 clock input
    /// @param  sck_pin: GPIO pin mask for the HX711 clock input
    /// @param  gain: 64 or 128 for channel A, or 32 for channel B; default is 128
    /// ***************************************************************************
    void begin(GPIO_TypeDef* dout_port, uint16_t dout_pin, GPIO_TypeDef* sck_port, uint16_t sck_pin, uint8_t gain = 128);

    /// ***************************************************************************
    /// @brief  Check the HX711 data-ready signal with the serial clock low
    /// @return True if DOUT is low and a reading is ready
    /// ***************************************************************************
    bool is_ready();
    
    /// ***************************************************************************
    /// @brief  Select the channel and gain that read() sends to the HX711
    /// @param  gain: 64 or 128 for channel A, or 32 for channel B
    /// @note   The new gain applies to conversions after the next read
    /// ***************************************************************************
    void set_gain(uint8_t gain);

    /// ***************************************************************************
    /// @brief  Read the current conversion and set the channel and gain for the next one
    /// @return Signed ADC reading in counts, minus the tare offset
    /// @note   Call after is_ready() returns true and with interrupts enabled
    ///         This function disables interrupts during the transfer and then enables them
    /// @thread main
    /// ***************************************************************************
    int32_t read();

    /// ***************************************************************************
    /// @brief  Set the tare offset for future readings
    /// @param  offset: value in ADC counts to subtract from each reading
    /// ***************************************************************************
    void set_offset(int32_t offset);
};

#endif // _HX711_H_

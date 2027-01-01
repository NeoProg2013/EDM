#pragma once
#include "core.h"

class endstop_t {
private:
    io_t m_sig;
    io_t m_gnd;

public:
    /// ***************************************************************************
    /// @brief  Bind the GPIO pins of one NC endstop
    /// @param  sig: input pin with pull-up
    /// @param  gnd: open-drain return pin
    /// ***************************************************************************
    endstop_t(io_t sig, io_t gnd) : m_sig(sig), m_gnd(gnd)  {

    }

    /// ***************************************************************************
    /// @brief  Configure the pulled-up input and open-drain return
    /// @note   GPIO port clocks must be enabled before this call
    /// @thread main
    /// ***************************************************************************
    void init() const {
        GPIO_InitTypeDef return_gpio { };
        return_gpio.Pin   = m_gnd.pin;
        return_gpio.Mode  = GPIO_MODE_OUTPUT_OD;
        return_gpio.Pull  = GPIO_NOPULL;
        return_gpio.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(m_gnd.port, &return_gpio);

        GPIO_InitTypeDef signal_gpio { };
        signal_gpio.Pin  = m_sig.pin;
        signal_gpio.Mode = GPIO_MODE_INPUT;
        signal_gpio.Pull = GPIO_PULLUP;
        HAL_GPIO_Init(m_sig.port, &signal_gpio);
    }

    /// ***************************************************************************
    /// @brief  Read the raw endstop input after initialization
    /// @return True if the input is low, which means the NO switch is closed (triggered)
    /// @note   Temporary NO wiring. For NC switches compare with GPIO_PIN_SET
    /// @thread main
    /// ***************************************************************************
    bool is_open() const {
        return HAL_GPIO_ReadPin(m_sig.port, m_sig.pin) == GPIO_PIN_RESET;
    }
};

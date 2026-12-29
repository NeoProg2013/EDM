#ifndef PERIPHERY_H
#define PERIPHERY_H
#include "core.h"

/// ***************************************************************************
/// @brief  Configure TIM1 PWM for the pump and wire motors with outputs off
/// ***************************************************************************
void periphery_init();

/// ***************************************************************************
/// @brief  Force the pump and wire motor outputs low and stop TIM1
/// @note   Call only from the HardFault handler after it disables interrupts
/// @thread isr
/// ***************************************************************************
void periphery_hardfault_shutdown();

/// ***************************************************************************
/// @brief  Set the pump PWM to its operating pulse width
/// ***************************************************************************
void periphery_pump_on();

/// ***************************************************************************
/// @brief  Set the pump PWM pulse width to zero
/// ***************************************************************************
void periphery_pump_off();

/// ***************************************************************************
/// @brief  Check the commanded pump state
/// @return True if the pump PWM compare value is nonzero
/// ***************************************************************************
bool periphery_pump_is_on();

/// ***************************************************************************
/// @brief  Set the wire supply motor PWM to its operating pulse width
/// ***************************************************************************
void periphery_wire_supply_on();

/// ***************************************************************************
/// @brief  Set the wire supply motor PWM pulse width to zero
/// ***************************************************************************
void periphery_wire_supply_off();

/// ***************************************************************************
/// @brief  Check the commanded wire supply motor state
/// @return True if the wire supply motor PWM compare value is nonzero
/// ***************************************************************************
bool periphery_wire_supply_is_on();

/// ***************************************************************************
/// @brief  Set the wire take-up motor PWM to its operating pulse width
/// ***************************************************************************
void periphery_wire_takeup_on();

/// ***************************************************************************
/// @brief  Set the wire take-up motor PWM pulse width to zero
/// ***************************************************************************
void periphery_wire_takeup_off();

/// ***************************************************************************
/// @brief  Check the commanded wire take-up motor state
/// @return True if the wire take-up motor PWM compare value is nonzero
/// ***************************************************************************
bool periphery_wire_takeup_is_on();

#endif // PERIPHERY_H

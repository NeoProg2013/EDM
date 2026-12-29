#ifndef PULSE_GENERATOR_H
#define PULSE_GENERATOR_H
#include "core.h"


/// ***************************************************************************
/// @brief  Configure TIM2 spark PWM and TIM8 feedback capture without starting them
/// ***************************************************************************
void pulse_generator_init();

/// ***************************************************************************
/// @brief  Start feedback capture and spark PWM if not already active
/// @thread main
/// ***************************************************************************
void pulse_generator_start();

/// ***************************************************************************
/// @brief  Stop feedback capture and spark PWM and clear the feedback state
/// @thread main
/// ***************************************************************************
void pulse_generator_stop();

/// ***************************************************************************
/// @brief  Write the configured spark timing to the PWM timer
/// ***************************************************************************
void pulse_generator_update();

/// ***************************************************************************
/// @brief  Stop the generator if the feedback timeout counter reaches its limit
/// @return False if this call stopped the generator, true otherwise
/// @thread main
/// ***************************************************************************
bool pulse_generator_process();

/// ***************************************************************************
/// @brief  Stop both timers and force the MOSFET gate low
/// @note   Call only from the HardFault handler after it disables interrupts
/// @thread isr
/// ***************************************************************************
void pulse_generator_hardfault_shutdown();

/// ***************************************************************************
/// @brief  Get the configured spark OFF time
/// @return OFF time in microseconds
/// ***************************************************************************
uint16_t pulse_generator_get_t0();

/// ***************************************************************************
/// @brief  Get the configured spark ON time
/// @return ON time in microseconds
/// ***************************************************************************
uint16_t pulse_generator_get_t1();

/// ***************************************************************************
/// @brief  Set the spark OFF time and update the PWM timer
/// @param  t: OFF time in microseconds, limited to 200 through 500
/// ***************************************************************************
void pulse_generator_set_t0(uint16_t t);

/// ***************************************************************************
/// @brief  Set the spark ON time and update the PWM timer
/// @param  t: ON time in microseconds, limited to 1 through 10
/// @thread main
/// ***************************************************************************
void pulse_generator_set_t1(uint16_t t);

/// ***************************************************************************
/// @brief  Check whether spark PWM is enabled
/// @return True if the generator is enabled
/// ***************************************************************************
bool pulse_generator_is_active();

/// ***************************************************************************
/// @brief  Check the erosion flag and feedback timeout counter
/// @return True if the erosion flag is set or the timeout counter is nonzero
/// @thread main
/// ***************************************************************************
bool pulse_generator_is_erosion_active();

#endif // PULSE_GENERATOR_H
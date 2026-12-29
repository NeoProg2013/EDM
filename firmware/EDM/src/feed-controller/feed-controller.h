#ifndef FEED_CONTROLLER_H
#define FEED_CONTROLLER_H
#include "core.h"

/// ***************************************************************************
/// @brief  Configure the wire step timers and initialize the tension sensor
/// ***************************************************************************
void tension_init();

/// ***************************************************************************
/// @brief  Enable the shared stepper drivers and start feeder and brake pulses
/// ***************************************************************************
void tension_start();

/// ***************************************************************************
/// @brief  Stop feeder and brake pulses without changing the shared driver enable
/// ***************************************************************************
void tension_stop();

/// ***************************************************************************
/// @brief  Collect tension samples and update the feeder timing when enabled
/// ***************************************************************************
void tension_process();

/// ***************************************************************************
/// @brief  Stop the wire step timers and disable all stepper drivers
/// @note   Call only from the HardFault handler after it disables interrupts
/// @thread isr
/// ***************************************************************************
void tension_hardfault_shutdown();

/// ***************************************************************************
/// @brief  Get the configured feeder step period
/// @return Period setting in microseconds, limited to the uint16_t range
/// ***************************************************************************
uint16_t tension_get_feeder_period_us();

/// ***************************************************************************
/// @brief  Get the configured brake step period
/// @return Period setting in microseconds, limited to the uint16_t range
/// ***************************************************************************
uint16_t tension_get_brake_period_us();

/// ***************************************************************************
/// @brief  Get the latest averaged wire tension
/// @return Tension in whole grams
/// ***************************************************************************
uint16_t tension_get_tension_g();


#endif // FEED_CONTROLLER_H
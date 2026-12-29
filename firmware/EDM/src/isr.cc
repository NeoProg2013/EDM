#include "core.h"
#include "pulse-generator.h"
#include "feed-controller.h"
#include "periphery.h"

/// ***************************************************************************
/// @brief  Disable machine outputs and stop execution after a HardFault
/// @thread isr
/// ***************************************************************************
extern "C" void HardFault_Handler(void) {
    __disable_irq();
    pulse_generator_hardfault_shutdown();
    tension_hardfault_shutdown();
    periphery_hardfault_shutdown();
    while (true);
}

/// ***************************************************************************
/// @brief  Advance the HAL millisecond tick
/// @thread isr
/// ***************************************************************************
extern "C" void SysTick_Handler(void) {
    HAL_IncTick();
}

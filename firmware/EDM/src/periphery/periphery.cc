#include "core.h"
#include "periphery.h"

#define PUMP_SIG_PIN                (GPIO_PIN_13)
#define PUMP_SIG_PORT               (GPIOE)
#define PUMP_GND_PIN                (GPIO_PIN_14)
#define PUMP_GND_PORT               (GPIOE)

#define WIRE_SUPPLY_SIG_PIN         (GPIO_PIN_9)
#define WIRE_SUPPLY_SIG_PORT        (GPIOE)
#define WIRE_SUPPLY_GND_PIN         (GPIO_PIN_10)
#define WIRE_SUPPLY_GND_PORT        (GPIOE)

#define WIRE_TAKEUP_SIG_PIN         (GPIO_PIN_11)
#define WIRE_TAKEUP_SIG_PORT        (GPIOE)
#define WIRE_TAKEUP_GND_PIN         (GPIO_PIN_12)
#define WIRE_TAKEUP_GND_PORT        (GPIOE)

#define PUMP_PWM_FREQUENCY_HZ       (500)  // TIM1 frequency shared by all three PWM channels
#define PUMP_PWM_PULSE_US           (500)  // Pump power: ON time per period
#define WIRE_SUPPLY_PWM_PULSE_US    (10)   // Fresh wire spool motor power (light pretension): ON time per period
#define WIRE_TAKEUP_PWM_PULSE_US    (10)   // Used wire take-up motor power: ON time per period


static TIM_HandleTypeDef g_htim1 = {0};


/// ***************************************************************************
/// @brief  Configure TIM1 PWM for the pump and wire motors with outputs off
/// ***************************************************************************
void periphery_init() {
    // TIM1 runs at twice the APB2 clock (2 * 84 MHz).
    g_htim1.Instance               = TIM1;
    g_htim1.Init.Prescaler         = 167; // one tick = 1 us
    g_htim1.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_htim1.Init.Period            = 1000000 / PUMP_PWM_FREQUENCY_HZ - 1;
    g_htim1.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_htim1.Init.RepetitionCounter = 0;
    g_htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_PWM_Init(&g_htim1);

    // Setup PWM channels: everything off at startup
    // CH1 = wire supply motor, CH2 = wire take-up motor, CH3 = pump
    TIM_OC_InitTypeDef pwm = {0};
    pwm.OCMode       = TIM_OCMODE_PWM1; // HIGH while counter < CCR
    pwm.Pulse        = 0;
    pwm.OCPolarity   = TIM_OCPOLARITY_HIGH;
    pwm.OCNPolarity  = TIM_OCNPOLARITY_HIGH;
    pwm.OCFastMode   = TIM_OCFAST_DISABLE;
    pwm.OCIdleState  = TIM_OCIDLESTATE_RESET;
    pwm.OCNIdleState = TIM_OCNIDLESTATE_RESET;
    HAL_TIM_PWM_ConfigChannel(&g_htim1, &pwm, TIM_CHANNEL_1);
    HAL_TIM_PWM_ConfigChannel(&g_htim1, &pwm, TIM_CHANNEL_2);
    HAL_TIM_PWM_ConfigChannel(&g_htim1, &pwm, TIM_CHANNEL_3);
    HAL_TIM_PWM_Start(&g_htim1, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&g_htim1, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&g_htim1, TIM_CHANNEL_3);

    // Connect PE9/PE11/PE13 to TIM1_CH1/CH2/CH3 only after the timer is driving them low.

    // Wire supply motor
    GPIO_InitTypeDef wire_supply_gnd_gpio = {0};
    wire_supply_gnd_gpio.Pin   = WIRE_SUPPLY_GND_PIN;
    wire_supply_gnd_gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    wire_supply_gnd_gpio.Pull  = GPIO_NOPULL;
    wire_supply_gnd_gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(WIRE_SUPPLY_GND_PORT, WIRE_SUPPLY_GND_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(WIRE_SUPPLY_GND_PORT, &wire_supply_gnd_gpio);

    GPIO_InitTypeDef wire_supply_sig_gpio = {0};
    wire_supply_sig_gpio.Pin       = WIRE_SUPPLY_SIG_PIN;
    wire_supply_sig_gpio.Mode      = GPIO_MODE_AF_PP;
    wire_supply_sig_gpio.Pull      = GPIO_NOPULL;
    wire_supply_sig_gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    wire_supply_sig_gpio.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(WIRE_SUPPLY_SIG_PORT, &wire_supply_sig_gpio);

    // Wire take-up motor
    GPIO_InitTypeDef wire_takeup_gnd_gpio = {0};
    wire_takeup_gnd_gpio.Pin   = WIRE_TAKEUP_GND_PIN;
    wire_takeup_gnd_gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    wire_takeup_gnd_gpio.Pull  = GPIO_NOPULL;
    wire_takeup_gnd_gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(WIRE_TAKEUP_GND_PORT, WIRE_TAKEUP_GND_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(WIRE_TAKEUP_GND_PORT, &wire_takeup_gnd_gpio);

    GPIO_InitTypeDef wire_takeup_sig_gpio = {0};
    wire_takeup_sig_gpio.Pin       = WIRE_TAKEUP_SIG_PIN;
    wire_takeup_sig_gpio.Mode      = GPIO_MODE_AF_PP;
    wire_takeup_sig_gpio.Pull      = GPIO_NOPULL;
    wire_takeup_sig_gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    wire_takeup_sig_gpio.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(WIRE_TAKEUP_SIG_PORT, &wire_takeup_sig_gpio);

    // Pump
    GPIO_InitTypeDef pump_gnd_gpio = {0};
    pump_gnd_gpio.Pin   = PUMP_GND_PIN;
    pump_gnd_gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    pump_gnd_gpio.Pull  = GPIO_NOPULL;
    pump_gnd_gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(PUMP_GND_PORT, PUMP_GND_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(PUMP_GND_PORT, &pump_gnd_gpio);

    GPIO_InitTypeDef pump_sig_gpio = {0};
    pump_sig_gpio.Pin       = PUMP_SIG_PIN;
    pump_sig_gpio.Mode      = GPIO_MODE_AF_PP;
    pump_sig_gpio.Pull      = GPIO_NOPULL;
    pump_sig_gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    pump_sig_gpio.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(PUMP_SIG_PORT, &pump_sig_gpio);
}

/// ***************************************************************************
/// @brief  Force the pump and wire motor outputs low and stop TIM1
/// @note   Call only from the HardFault handler after it disables interrupts
/// @thread isr
/// ***************************************************************************
void periphery_hardfault_shutdown() {
    // Pump and wire motor pins: AF (TIM1_CH1/CH2/CH3) -> GPIO output low
    GPIO_InitTypeDef pump_sig_gpio = {0};
    pump_sig_gpio.Pin   = PUMP_SIG_PIN;
    pump_sig_gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    pump_sig_gpio.Pull  = GPIO_NOPULL;
    pump_sig_gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(PUMP_SIG_PORT, PUMP_SIG_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(PUMP_SIG_PORT, &pump_sig_gpio);

    GPIO_InitTypeDef wire_supply_sig_gpio = {0};
    wire_supply_sig_gpio.Pin   = WIRE_SUPPLY_SIG_PIN;
    wire_supply_sig_gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    wire_supply_sig_gpio.Pull  = GPIO_NOPULL;
    wire_supply_sig_gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(WIRE_SUPPLY_SIG_PORT, WIRE_SUPPLY_SIG_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(WIRE_SUPPLY_SIG_PORT, &wire_supply_sig_gpio);

    GPIO_InitTypeDef wire_takeup_sig_gpio = {0};
    wire_takeup_sig_gpio.Pin   = WIRE_TAKEUP_SIG_PIN;
    wire_takeup_sig_gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    wire_takeup_sig_gpio.Pull  = GPIO_NOPULL;
    wire_takeup_sig_gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(WIRE_TAKEUP_SIG_PORT, WIRE_TAKEUP_SIG_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(WIRE_TAKEUP_SIG_PORT, &wire_takeup_sig_gpio);

    TIM1->BDTR &= ~TIM_BDTR_MOE;
    TIM1->CR1  &= ~TIM_CR1_CEN;
}

/// ***************************************************************************
/// @brief  Set the pump PWM to its operating pulse width
/// ***************************************************************************
void periphery_pump_on() {
    __HAL_TIM_SET_COMPARE(&g_htim1, TIM_CHANNEL_3, PUMP_PWM_PULSE_US);
}

/// ***************************************************************************
/// @brief  Set the pump PWM pulse width to zero
/// ***************************************************************************
void periphery_pump_off() {
    __HAL_TIM_SET_COMPARE(&g_htim1, TIM_CHANNEL_3, 0);
}

/// ***************************************************************************
/// @brief  Check the commanded pump state
/// @return True if the pump PWM compare value is nonzero
/// ***************************************************************************
bool periphery_pump_is_on() {
    return __HAL_TIM_GET_COMPARE(&g_htim1, TIM_CHANNEL_3) != 0;
}

/// ***************************************************************************
/// @brief  Set the wire supply motor PWM to its operating pulse width
/// ***************************************************************************
void periphery_wire_supply_on() {
    __HAL_TIM_SET_COMPARE(&g_htim1, TIM_CHANNEL_1, WIRE_SUPPLY_PWM_PULSE_US);
}

/// ***************************************************************************
/// @brief  Set the wire supply motor PWM pulse width to zero
/// ***************************************************************************
void periphery_wire_supply_off() {
    __HAL_TIM_SET_COMPARE(&g_htim1, TIM_CHANNEL_1, 0);
}

/// ***************************************************************************
/// @brief  Check the commanded wire supply motor state
/// @return True if the wire supply motor PWM compare value is nonzero
/// ***************************************************************************
bool periphery_wire_supply_is_on() {
    return __HAL_TIM_GET_COMPARE(&g_htim1, TIM_CHANNEL_1) != 0;
}

/// ***************************************************************************
/// @brief  Set the wire take-up motor PWM to its operating pulse width
/// ***************************************************************************
void periphery_wire_takeup_on() {
    __HAL_TIM_SET_COMPARE(&g_htim1, TIM_CHANNEL_2, WIRE_TAKEUP_PWM_PULSE_US);
}

/// ***************************************************************************
/// @brief  Set the wire take-up motor PWM pulse width to zero
/// ***************************************************************************
void periphery_wire_takeup_off() {
    __HAL_TIM_SET_COMPARE(&g_htim1, TIM_CHANNEL_2, 0);
}

/// ***************************************************************************
/// @brief  Check the commanded wire take-up motor state
/// @return True if the wire take-up motor PWM compare value is nonzero
/// ***************************************************************************
bool periphery_wire_takeup_is_on() {
    return __HAL_TIM_GET_COMPARE(&g_htim1, TIM_CHANNEL_2) != 0;
}

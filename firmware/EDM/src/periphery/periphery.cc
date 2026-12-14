#include "core.h"
#include "periphery.h"

#define PUMP_SIG_PIN            (GPIO_PIN_13)
#define PUMP_SIG_PORT           (GPIOE)
#define PUMP_GND_PIN            (GPIO_PIN_14)
#define PUMP_GND_PORT           (GPIOE)

#define PUMP_PWM_PERIOD_US      (1000) // 1 kHz
#define PUMP_PWM_PULSE_US       (2)  // Pump power: ON time per period


static TIM_HandleTypeDef g_pump_htim1 = {0};
static bool g_is_pump_on = false;


void periphery_init() {
    //
    // PUMP

    // Hold both optocoupler inputs low until PWM is running with zero duty.
    GPIO_InitTypeDef pump_gpio = {0};
    pump_gpio.Pin       = PUMP_GND_PIN;
    pump_gpio.Mode      = GPIO_MODE_OUTPUT_PP;
    pump_gpio.Pull      = GPIO_NOPULL;
    pump_gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(PUMP_GND_PORT, PUMP_GND_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(PUMP_GND_PORT, &pump_gpio);
    pump_gpio.Pin = PUMP_SIG_PIN;
    HAL_GPIO_WritePin(PUMP_SIG_PORT, PUMP_SIG_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(PUMP_SIG_PORT, &pump_gpio);

    // TIM1 runs at twice the APB2 clock (2 * 84 MHz).
    g_pump_htim1.Instance               = TIM1;
    g_pump_htim1.Init.Prescaler         = 167; // one tick = 1 us
    g_pump_htim1.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_pump_htim1.Init.Period            = 1000 - 1; // 1 kHz
    g_pump_htim1.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_pump_htim1.Init.RepetitionCounter = 0;
    g_pump_htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_PWM_Init(&g_pump_htim1);

    // Setup PWM channel: pump off at startup
    TIM_OC_InitTypeDef pump_pwm = {0};
    pump_pwm.OCMode       = TIM_OCMODE_PWM1; // HIGH while counter < CCR
    pump_pwm.Pulse        = 0;
    pump_pwm.OCPolarity   = TIM_OCPOLARITY_HIGH;
    pump_pwm.OCNPolarity  = TIM_OCNPOLARITY_HIGH;
    pump_pwm.OCFastMode   = TIM_OCFAST_DISABLE;
    pump_pwm.OCIdleState  = TIM_OCIDLESTATE_RESET;
    pump_pwm.OCNIdleState = TIM_OCNIDLESTATE_RESET;
    HAL_TIM_PWM_ConfigChannel(&g_pump_htim1, &pump_pwm, TIM_CHANNEL_3);
    HAL_TIM_PWM_Start(&g_pump_htim1, TIM_CHANNEL_3);

    // Connect PE13 to TIM1_CH3 only after the timer is driving it low.
    pump_gpio.Mode      = GPIO_MODE_AF_PP;
    pump_gpio.Alternate = GPIO_AF1_TIM1;
    HAL_GPIO_Init(PUMP_SIG_PORT, &pump_gpio);

    g_is_pump_on = false;
}

/// ***************************************************************************
/// @brief  Force pump pin low and stop timer. Called from HardFault
/// ***************************************************************************
void periphery_hardfault_shutdown() {
    // Pump pin: AF (TIM1_CH3) -> GPIO output low
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = PUMP_SIG_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(PUMP_SIG_PORT, PUMP_SIG_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(PUMP_SIG_PORT, &gpio);

    TIM1->BDTR &= ~TIM_BDTR_MOE;
    TIM1->CR1  &= ~TIM_CR1_CEN;
}

void periphery_pump_on() {
    __HAL_TIM_SET_COMPARE(&g_pump_htim1, TIM_CHANNEL_3, PUMP_PWM_PULSE_US);
    g_is_pump_on = true;
}

void periphery_pump_off() {
    __HAL_TIM_SET_COMPARE(&g_pump_htim1, TIM_CHANNEL_3, 0);
    g_is_pump_on = false;
}

bool periphery_pump_is_on() {
    return g_is_pump_on;
}

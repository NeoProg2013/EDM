#include "core.h"
#include "periphery.h"

#define PUMP_PIN                    (GPIO_PIN_2)
#define PUMP_PORT                   (GPIOA)

#define PUMP_PWM_PERIOD_US          (1000) // 1 kHz
#define PUMP_PWM_PULSE_US           (500)  // Pump power: ON time per period


static TIM_HandleTypeDef g_pump_htim5 = {0};
static bool g_is_pump_on = false;


void periphery_init() {
    //
    // PUMP

    // Setup pump: PA2 PWM
    GPIO_InitTypeDef pump_gpio = {0};
    pump_gpio.Pin       = PUMP_PIN;
    pump_gpio.Mode      = GPIO_MODE_AF_PP;
    pump_gpio.Pull      = GPIO_NOPULL;
    pump_gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    pump_gpio.Alternate = GPIO_AF2_TIM5;
    HAL_GPIO_Init(PUMP_PORT, &pump_gpio);

    // Setup TIM5: ABP1 clock source (42 MHz)
    g_pump_htim5.Instance               = TIM5;
    g_pump_htim5.Init.Prescaler         = 83; // Prescaler = 2 * 42 - 1 = 83: one tick = 1 us
    g_pump_htim5.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_pump_htim5.Init.Period            = PUMP_PWM_PERIOD_US - 1;
    g_pump_htim5.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_pump_htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_PWM_Init(&g_pump_htim5);

    // Setup PWM channel: pump off at startup
    TIM_OC_InitTypeDef pump_pwm = {0};
    pump_pwm.OCMode     = TIM_OCMODE_PWM1; // HIGH while counter < CCR
    pump_pwm.Pulse      = 0; // CCR
    pump_pwm.OCPolarity = TIM_OCPOLARITY_HIGH;
    pump_pwm.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&g_pump_htim5, &pump_pwm, TIM_CHANNEL_3);
    HAL_TIM_PWM_Start(&g_pump_htim5, TIM_CHANNEL_3);

    g_is_pump_on = false;
}

/// ***************************************************************************
/// @brief  Force pump pin low and stop timer. Called from HardFault
/// ***************************************************************************
void periphery_hardfault_shutdown() {
    TIM5->CR1 &= ~TIM_CR1_CEN;

    // Pump pin: AF (TIM5_CH3) -> GPIO output low
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = PUMP_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(PUMP_PORT, PUMP_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(PUMP_PORT, &gpio);
}

void periphery_pump_on() {
    __HAL_TIM_SET_COMPARE(&g_pump_htim5, TIM_CHANNEL_3, PUMP_PWM_PULSE_US);
    g_is_pump_on = true;
}

void periphery_pump_off() {
    __HAL_TIM_SET_COMPARE(&g_pump_htim5, TIM_CHANNEL_3, 0);
    g_is_pump_on = false;
}

bool periphery_pump_is_on() {
    return g_is_pump_on;
}

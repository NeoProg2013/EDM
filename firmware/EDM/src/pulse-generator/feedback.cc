#include "core.h"
#include "feedback.h"

#define FEEDBACK_PIN            (GPIO_PIN_6)
#define FEEDBACK_PORT           (GPIOC)

TIM_HandleTypeDef g_htim8 = {0};


void feedback_init() {
    GPIO_InitTypeDef x_step_gpio = {0};
    x_step_gpio.Pin       = FEEDBACK_PIN;
    x_step_gpio.Mode      = GPIO_MODE_AF_PP;
    x_step_gpio.Pull      = GPIO_NOPULL;
    x_step_gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    x_step_gpio.Alternate = GPIO_AF3_TIM8;
    HAL_GPIO_Init(FEEDBACK_PORT, &x_step_gpio);

    // Setup TIM8
    g_htim8.Instance               = TIM8;
    g_htim8.Init.Prescaler         = 167; // 1 tick = 1 us
    g_htim8.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_htim8.Init.Period            = 0xFFFF;
    g_htim8.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_htim8.Init.RepetitionCounter = 0;
    g_htim8.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_IC_Init(&g_htim8);

    // TIM8: захват сигнала на PC6, 1 тик CNT = 1 мкс.
    //
    // Переход  | TIM8
    // ---------|---------------------------------------------------
    //  1 -> 0  | CCR1 <- CNT, CNT = 0
    //  0 -> 1  | CCR2 <- CNT = T0
    //  1 -> 0  | CCR1 <- CNT = T0 + T1, CNT = 0
    //
    // Сразу после спада CCR1 и CCR2 относятся к одному завершённому периоду:
    //   T0 = CCR2;         // длительность низкого уровня
    //   T1 = CCR1 - CCR2;  // длительность высокого уровня
    //
    // Setup slave mode
    TIM_SlaveConfigTypeDef slave = {0};
    slave.SlaveMode        = TIM_SLAVEMODE_RESET;         // Reset CNT to 0 by trigger
    slave.InputTrigger     = TIM_TS_TI1FP1;               // Connect trigger to CH1 (TI1)
    slave.TriggerPolarity  = TIM_TRIGGERPOLARITY_FALLING; // Trigger polarity
    slave.TriggerFilter    = 0;
    HAL_TIM_SlaveConfigSynchro(&g_htim8, &slave);

    // Setup input CH2 (FALLING)
    TIM_IC_InitTypeDef in = {0};
    in.ICPolarity  = TIM_ICPOLARITY_FALLING;
    in.ICSelection = TIM_ICSELECTION_DIRECTTI;
    in.ICPrescaler = TIM_ICPSC_DIV1;
    in.ICFilter    = 4; 
    HAL_TIM_IC_ConfigChannel(&g_htim8, &in, TIM_CHANNEL_1);

    // Setup input CH1 (RISING)
    in.ICPolarity  = TIM_ICPOLARITY_RISING;
    in.ICSelection = TIM_ICSELECTION_INDIRECTTI; // Indirect link CH1 to CH2 pin
    HAL_TIM_IC_ConfigChannel(&g_htim8, &in, TIM_CHANNEL_2);
}

void feedback_start() {
    HAL_TIM_IC_Start(&g_htim8, TIM_CHANNEL_1);
    HAL_TIM_IC_Start(&g_htim8, TIM_CHANNEL_2);
}

void feedback_stop() {
    HAL_TIM_IC_Stop(&g_htim8, TIM_CHANNEL_1);
    HAL_TIM_IC_Stop(&g_htim8, TIM_CHANNEL_2);
}

std::pair<uint32_t, uint32_t> feedback_read() {
    return { __HAL_TIM_GET_COUNTER(&g_htim8), HAL_TIM_ReadCapturedValue(&g_htim8, TIM_CHANNEL_2) };
}

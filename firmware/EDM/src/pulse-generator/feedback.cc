#include "core.h"
#include "feedback.h"

#define FEEDBACK_PIN            (GPIO_PIN_6)
#define FEEDBACK_PORT           (GPIOC)

static const uint32_t SHORT_CIRCUIT_LIMIT = 1000; // ~1000 ms

static TIM_HandleTypeDef g_htim8 = {0};
static volatile bool g_is_spark_active = false;
static volatile uint32_t g_is_short_circuit_counter = 0;

static volatile uint32_t g_ram_ring_buffer[16 * 1024] = {};
static volatile uint32_t g_ram_ring_buffer_idx = 0;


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
    g_htim8.Init.Period            = 999; // Overflow after 1 ms without falling edge
    g_htim8.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_htim8.Init.RepetitionCounter = 0;
    g_htim8.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_IC_Init(&g_htim8);
    __HAL_TIM_URS_ENABLE(&g_htim8); // UIF only on overflow, not on slave reset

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

    // Enable IRQ for TIM8
    HAL_NVIC_SetPriority(TIM8_CC_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM8_CC_IRQn);
    HAL_NVIC_SetPriority(TIM8_UP_TIM13_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM8_UP_TIM13_IRQn);
}

void feedback_start() {
    g_is_short_circuit_counter = 0;
    g_is_spark_active = false;

    HAL_TIM_IC_Start(&g_htim8, TIM_CHANNEL_1);
    HAL_TIM_IC_Start(&g_htim8, TIM_CHANNEL_2);

    // Drop captures left from the previous session
    __HAL_TIM_CLEAR_FLAG(&g_htim8, TIM_FLAG_CC1 | TIM_FLAG_CC2 | TIM_FLAG_CC1OF | TIM_FLAG_CC2OF | TIM_FLAG_UPDATE);
    __HAL_TIM_ENABLE_IT(&g_htim8, TIM_IT_CC2 | TIM_IT_UPDATE);
}

void feedback_stop() {
    __HAL_TIM_DISABLE_IT(&g_htim8, TIM_IT_CC2 | TIM_IT_UPDATE);
    HAL_TIM_IC_Stop(&g_htim8, TIM_CHANNEL_1);
    HAL_TIM_IC_Stop(&g_htim8, TIM_CHANNEL_2);
}

bool feedback_is_spark_active()  { return g_is_spark_active; }
bool feedback_is_short_circuit() { return g_is_short_circuit_counter >= SHORT_CIRCUIT_LIMIT; }



// Rising edge: CCR2 = LOW duration of the pulse just finished,
// CCR1 = previous falling-to-falling period
extern "C" void TIM8_CC_IRQHandler(void) {
    if (TIM8->SR & TIM_SR_CC2IF) {
        uint32_t low_us  = TIM8->CCR2; // Clears CC2IF
        TIM8->SR = ~(TIM_SR_CC1OF | TIM_SR_CC2OF);
        
        // Алгоритм работы:
        // - При коротком замыкании через проволоку длительность импульса составляет 3us
        // - Условие "current_cnt > 10000" защита от жесткого КЗ, но такого быть не должно,
        //   т.к. проволока имеет сопротивление и напряжение не упадет ниже порога срабатывания оптопары
        // - Длительность импульса холостого хода - 3-12 us, видимо это связано с закрытием транзистора оптопары
        // - При обычной работе генератора во время реза, длительность 1-2 us.
        // Мы ждем пока станок полностью прорежет текущий отрезок и только потом делаем следующий шаг
        // В качестве критерия используется отсутствие искры, т.е. длительность LOW >= 3 более 100мс
        //
        // low_us < 2 - for 3 us T1
        // low_us < 1 - for 1 us T1
        g_is_spark_active = (low_us < 1);
        g_is_short_circuit_counter = 0;

        // Debug
        size_t idx = g_ram_ring_buffer_idx;
        g_ram_ring_buffer[idx % std::size(g_ram_ring_buffer)] = low_us;
        g_ram_ring_buffer_idx = idx + 1;
    }
}

// No falling edge for 1000 us: TIM8 overflowed without slave reset
extern "C" void TIM8_UP_TIM13_IRQHandler(void) {
    if (TIM8->SR & TIM_SR_UIF) {
        TIM8->SR = ~TIM_SR_UIF;
        g_is_short_circuit_counter = g_is_short_circuit_counter + 1;
    }
}
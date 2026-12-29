#include "core.h"
#include "pulse-generator.h"

#define MOSFET_GATE_CTRL_PIN        (GPIO_PIN_1)
#define MOSFET_GATE_CTRL_PORT       (GPIOA)
#define MOSFET_GATE_GND_PIN         (GPIO_PIN_0)
#define MOSFET_GATE_GND_PORT        (GPIOA)
#define FEEDBACK_PIN                (GPIO_PIN_6)
#define FEEDBACK_PORT               (GPIOC)

static const uint32_t SHORT_CIRCUIT_LIMIT    = 2000; // ~2000 ms
static const uint32_t FEEDBACK_TIM_CLOCK_MHZ = 168;  // TIM8 on APB2 x2
static const uint32_t FEEDBACK_TIM_PSC       = 2;    // 168 / 3 = 56 MHz: 1 tick = 17.86 ns
static const uint32_t FEEDBACK_TIM_PERIOD    = FEEDBACK_TIM_CLOCK_MHZ * 1000 / (FEEDBACK_TIM_PSC + 1) - 1; // 1 ms
static_assert(FEEDBACK_TIM_PERIOD <= 0xFFFF, "TIM8 is 16-bit");

/// ***************************************************************************
/// @brief  Convert a TIM8 capture duration to whole nanoseconds
/// @param  ticks: duration in TIM8 ticks from a 16-bit capture register
/// @return Duration in nanoseconds, rounded down
/// @thread isr
/// ***************************************************************************
static constexpr uint32_t feedback_ticks_to_ns(uint32_t ticks) {
    return ticks * (FEEDBACK_TIM_PSC + 1) * 1000 / FEEDBACK_TIM_CLOCK_MHZ;
}

// Common
static bool g_is_enabled = false;

// Feedback
static TIM_HandleTypeDef g_feedback_htim8    = {0};
static volatile bool     g_is_spark_active   = false;
static bool              g_is_erosion_active = false; // true - one spark detected for time interval [0; 100] ms
static volatile uint32_t g_is_sc_counter     = 0;

// Pulse generator
static TIM_HandleTypeDef g_spark_htim2 = {0};
static uint16_t g_spark_t1_us = 4;
static uint16_t g_spark_t0_us = 300;

// Debug
static volatile uint32_t g_ram_ring_buffer[16 * 1024] = {};
static volatile uint32_t g_ram_ring_buffer_idx = 0;


/// ***************************************************************************
/// @brief  Configure TIM2 spark PWM and TIM8 feedback capture without starting them
/// ***************************************************************************
void pulse_generator_init() {
    //
    // Init pulse generator

    // MOFSET GND: PA0 GND
    GPIO_InitTypeDef gnd = {0};
    gnd.Pin   = MOSFET_GATE_GND_PIN;
    gnd.Mode  = GPIO_MODE_OUTPUT_PP;
    gnd.Pull  = GPIO_NOPULL;
    gnd.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(MOSFET_GATE_GND_PORT, &gnd);
    HAL_GPIO_WritePin(MOSFET_GATE_GND_PORT, MOSFET_GATE_GND_PIN, GPIO_PIN_RESET);

    // MOFSET CTRL: PA1 PWM
    GPIO_InitTypeDef ctrl = {0};
    ctrl.Pin       = MOSFET_GATE_CTRL_PIN;
    ctrl.Mode      = GPIO_MODE_AF_PP;
    ctrl.Pull      = GPIO_NOPULL;
    ctrl.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    ctrl.Alternate = GPIO_AF1_TIM2;
    HAL_GPIO_Init(MOSFET_GATE_CTRL_PORT, &ctrl);

    // Setup TIM1: ABP1 clock source (42 MHz)
    g_spark_htim2.Instance               = TIM2;
    g_spark_htim2.Init.Prescaler         = 83; // Prescaler = 2 * 42 - 1 = 83: 1 tick = 1 us
    g_spark_htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_spark_htim2.Init.Period            = g_spark_t1_us + g_spark_t0_us;
    g_spark_htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_spark_htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE; // To avoid glitch for period update
    HAL_TIM_PWM_Init(&g_spark_htim2);

    // Setup PWM channel
    TIM_OC_InitTypeDef pwm = {0};
    pwm.OCMode     = TIM_OCMODE_PWM1; // HIGH while counter < CCR
    pwm.Pulse      = 0;               // CCR
    pwm.OCPolarity = TIM_OCPOLARITY_HIGH;
    pwm.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&g_spark_htim2, &pwm, TIM_CHANNEL_2);

    //
    // Init feedback
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin       = FEEDBACK_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF3_TIM8;
    HAL_GPIO_Init(FEEDBACK_PORT, &gpio);

    // Setup TIM8
    g_feedback_htim8.Instance               = TIM8;
    g_feedback_htim8.Init.Prescaler         = FEEDBACK_TIM_PSC;
    g_feedback_htim8.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_feedback_htim8.Init.Period            = FEEDBACK_TIM_PERIOD; // Overflow after ~1 ms without falling edge
    g_feedback_htim8.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_feedback_htim8.Init.RepetitionCounter = 0;
    g_feedback_htim8.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_IC_Init(&g_feedback_htim8);
    __HAL_TIM_URS_ENABLE(&g_feedback_htim8); // UIF only on overflow, not on slave reset

    // TIM8: захват сигнала на PC6, 1 тик CNT = (PSC + 1) / 168 мкс (17.86 нс при PSC = 2).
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
    HAL_TIM_SlaveConfigSynchro(&g_feedback_htim8, &slave);

    // Setup input CH2 (FALLING)
    TIM_IC_InitTypeDef in = {0};
    in.ICPolarity  = TIM_ICPOLARITY_FALLING;
    in.ICSelection = TIM_ICSELECTION_DIRECTTI;
    in.ICPrescaler = TIM_ICPSC_DIV1;
    in.ICFilter    = 4; 
    HAL_TIM_IC_ConfigChannel(&g_feedback_htim8, &in, TIM_CHANNEL_1);

    // Setup input CH1 (RISING)
    in.ICPolarity  = TIM_ICPOLARITY_RISING;
    in.ICSelection = TIM_ICSELECTION_INDIRECTTI; // Indirect link CH1 to CH2 pin
    HAL_TIM_IC_ConfigChannel(&g_feedback_htim8, &in, TIM_CHANNEL_2);

    // Enable IRQ for TIM8
    HAL_NVIC_SetPriority(TIM8_CC_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM8_CC_IRQn);
    HAL_NVIC_SetPriority(TIM8_UP_TIM13_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM8_UP_TIM13_IRQn);
}

/// ***************************************************************************
/// @brief  Start feedback capture and spark PWM if not already active
/// @thread main
/// ***************************************************************************
void pulse_generator_start() {
    if (g_is_enabled) {
        return;
    }

    //
    // Start feedback
    HAL_TIM_IC_Start(&g_feedback_htim8, TIM_CHANNEL_1);
    HAL_TIM_IC_Start(&g_feedback_htim8, TIM_CHANNEL_2);

    // Drop captures left from the previous session
    __HAL_TIM_CLEAR_FLAG(&g_feedback_htim8, TIM_FLAG_CC1 | TIM_FLAG_CC2 | TIM_FLAG_CC1OF | TIM_FLAG_CC2OF | TIM_FLAG_UPDATE);
    __HAL_TIM_ENABLE_IT(&g_feedback_htim8, TIM_IT_CC2 | TIM_IT_UPDATE);

    //
    // Start pulse generator
    pulse_generator_update();
    HAL_TIM_PWM_Start(&g_spark_htim2, TIM_CHANNEL_2);

    g_is_enabled = true;
}

/// ***************************************************************************
/// @brief  Stop feedback capture and spark PWM and clear the feedback state
/// @thread main
/// ***************************************************************************
void pulse_generator_stop() {
    if (!g_is_enabled) {
        return;
    }

    //
    // Stop feedback
    __HAL_TIM_DISABLE_IT(&g_feedback_htim8, TIM_IT_CC2 | TIM_IT_UPDATE);
    HAL_TIM_IC_Stop(&g_feedback_htim8, TIM_CHANNEL_1);
    HAL_TIM_IC_Stop(&g_feedback_htim8, TIM_CHANNEL_2);

    //
    // Stop pulse generator
    HAL_TIM_PWM_Stop(&g_spark_htim2, TIM_CHANNEL_2);

    g_is_enabled         = false;
    g_is_erosion_active  = false;
    g_is_spark_active    = false;
    g_is_sc_counter      = 0;
}

/// ***************************************************************************
/// @brief  Stop both timers and force the MOSFET gate low
/// @note   Call only from the HardFault handler after it disables interrupts
/// @thread isr
/// ***************************************************************************
void pulse_generator_hardfault_shutdown() {
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM8->CR1 &= ~TIM_CR1_CEN;

    // Gate pin: AF (TIM2_CH2) -> GPIO output low
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = MOSFET_GATE_CTRL_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(MOSFET_GATE_CTRL_PORT, MOSFET_GATE_CTRL_PIN, GPIO_PIN_RESET);
    HAL_GPIO_Init(MOSFET_GATE_CTRL_PORT, &gpio);
}

/// ***************************************************************************
/// @brief  Write the configured spark timing to the PWM timer
/// ***************************************************************************
void pulse_generator_update() {
    __HAL_TIM_SET_AUTORELOAD(&g_spark_htim2, g_spark_t1_us + g_spark_t0_us);
    __HAL_TIM_SET_COMPARE(&g_spark_htim2, TIM_CHANNEL_2, g_spark_t1_us);
}

/// ***************************************************************************
/// @brief  Stop the generator if the feedback timeout counter reaches its limit
/// @return False if this call stopped the generator, true otherwise
/// @thread main
/// ***************************************************************************
bool pulse_generator_process() {
    if (!g_is_enabled) {
        return true;
    }

    // Short circuit - shutdown
    if (g_is_sc_counter >= SHORT_CIRCUIT_LIMIT) {
        LOG_DEBUG("SHORT_CIRCUIT_LIMIT");
        pulse_generator_stop();
        return false;
    }
    
    // Алгоритм работы:
    // Мы ждем пока станок полностью прорежет текущий отрезок и только потом делаем следующий шаг
    // В качестве критерия используется отсутствие искры 100 ms
    // static uint32_t s_arc_last_time_ms = 0;
    // if (g_is_spark_active) {
    //     s_arc_last_time_ms = HAL_GetTick();
    // } else {
    //     if (HAL_GetTick() - s_arc_last_time_ms > 100) { // 100 ms
    //         g_is_erosion_active = false;
    //     }
    // }

    return true;
}

/// ***************************************************************************
/// @brief  Get the configured spark OFF time
/// @return OFF time in microseconds
/// ***************************************************************************
uint16_t pulse_generator_get_t0() { return g_spark_t0_us; }

/// ***************************************************************************
/// @brief  Get the configured spark ON time
/// @return ON time in microseconds
/// ***************************************************************************
uint16_t pulse_generator_get_t1() { return g_spark_t1_us; }

/// ***************************************************************************
/// @brief  Set the spark OFF time and update the PWM timer
/// @param  t: OFF time in microseconds, limited to 200 through 500
/// ***************************************************************************
void pulse_generator_set_t0(uint16_t t) { 
    g_spark_t0_us = constrain(t, 200, 500); 
    pulse_generator_update();
}

/// ***************************************************************************
/// @brief  Set the spark ON time and update the PWM timer
/// @param  t: ON time in microseconds, limited to 1 through 10
/// @thread main
/// ***************************************************************************
void pulse_generator_set_t1(uint16_t t) {
    g_spark_t1_us = constrain(t, 1, 10);
    pulse_generator_update();
}

/// ***************************************************************************
/// @brief  Check whether spark PWM is enabled
/// @return True if the generator is enabled
/// ***************************************************************************
bool pulse_generator_is_active() { return g_is_enabled; }

/// ***************************************************************************
/// @brief  Check the erosion flag and feedback timeout counter
/// @return True if the erosion flag is set or the timeout counter is nonzero
/// @thread main
/// ***************************************************************************
bool pulse_generator_is_erosion_active() { return g_is_erosion_active || g_is_sc_counter != 0; }



/// ***************************************************************************
/// @brief  Process the captured feedback low time and reset the timeout counter
/// @note   On the rising edge CCR2 has the low time and CCR1 has the previous period
/// @thread isr
/// ***************************************************************************
extern "C" void TIM8_CC_IRQHandler(void) {
    if (TIM8->SR & TIM_SR_CC2IF) {
        uint32_t low_ns = feedback_ticks_to_ns(TIM8->CCR2); // Clears CC2IF
        TIM8->SR = ~(TIM_SR_CC1OF | TIM_SR_CC2OF);
        
        // Алгоритм работы:
        // - Длительность импульса холостого хода - 4-12 us, видимо это связано с закрытием транзистора оптопары
        // - При обычной работе генератора во время реза, длительность 1-2 us.
        // - Мы ждем пока станок полностью прорежет текущий отрезок и только потом делаем следующий шаг
        // - В качестве критерия используется отсутствие искры более 100мс, т.е. длительность LOW >= 3 
        //
        // low_ns < 2000 - for 3 us T1
        // low_ns < 1000 - for 1 us T1
        static uint32_t s_arc_last_time_ms = 0;
        if ((g_spark_t1_us == 1 && low_ns < 1000) || (g_spark_t1_us == 3 && low_ns < 2000) || (g_spark_t1_us == 4 && low_ns < 4000)) {
            if (!g_is_spark_active) {
                LOG_DEBUG("SPARK!");
            }
            s_arc_last_time_ms = HAL_GetTick();
            g_is_spark_active = true;
            g_is_erosion_active = true;
        } else {
            if (HAL_GetTick() - s_arc_last_time_ms > 500) {
                if (g_is_spark_active) {
                    LOG_DEBUG("NO SPARK!");
                }
                g_is_spark_active = false;
                g_is_erosion_active = false;
            }
        }
        g_is_sc_counter = 0;

        // Debug
        size_t idx = g_ram_ring_buffer_idx;
        g_ram_ring_buffer[idx % std::size(g_ram_ring_buffer)] = low_ns;
        g_ram_ring_buffer_idx = idx + 1;
    }
}

/// ***************************************************************************
/// @brief  Count TIM8 overflows when feedback does not reset the timer
/// @thread isr
/// ***************************************************************************
extern "C" void TIM8_UP_TIM13_IRQHandler(void) {
    if (TIM8->SR & TIM_SR_UIF) {
        TIM8->SR = ~TIM_SR_UIF;
        g_is_sc_counter = g_is_sc_counter + 1;
    }
}
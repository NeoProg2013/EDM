#include "core.h"
#include "pulse-generator.h"
#include "feedback.h"

#define MOSFET_GATE_CTRL_PIN        (GPIO_PIN_1)
#define MOSFET_GATE_CTRL_PORT       (GPIOA)
#define MOSFET_GATE_GND_PIN         (GPIO_PIN_0)
#define MOSFET_GATE_GND_PORT        (GPIOA)


static TIM_HandleTypeDef g_spark_htim = {0};

static uint16_t g_spark_t1_us   = 1;
static uint16_t g_spark_t0_us   = 300;
static uint16_t g_spark_freq    = 0;
static bool g_is_enabled        = false;
static bool g_is_erosion_active = false;


void pulse_generator_init() {
    // MOFSET gnd: PA0 GND
    GPIO_InitTypeDef gnd = {0};
    gnd.Pin   = MOSFET_GATE_GND_PIN;
    gnd.Mode  = GPIO_MODE_OUTPUT_PP;
    gnd.Pull  = GPIO_NOPULL;
    gnd.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(MOSFET_GATE_GND_PORT, &gnd);
    HAL_GPIO_WritePin(MOSFET_GATE_GND_PORT, MOSFET_GATE_GND_PIN, GPIO_PIN_RESET);

    // MOFSET ctrl: PA1 PWM
    GPIO_InitTypeDef ctrl = {0};
    ctrl.Pin       = MOSFET_GATE_CTRL_PIN;
    ctrl.Mode      = GPIO_MODE_AF_PP;
    ctrl.Pull      = GPIO_NOPULL;
    ctrl.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    ctrl.Alternate = GPIO_AF1_TIM2;
    HAL_GPIO_Init(MOSFET_GATE_CTRL_PORT, &ctrl);

    // Setup TIM1: ABP1 clock source (42 MHz)
    g_spark_htim.Instance               = TIM2;
    g_spark_htim.Init.Prescaler         = 83; // Prescaler = 2 * 42 - 1 = 83: 1 tick = 1 us
    g_spark_htim.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_spark_htim.Init.Period            = g_spark_t1_us + g_spark_t0_us;
    g_spark_htim.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_spark_htim.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE; // To avoid glitch for period update
    HAL_TIM_PWM_Init(&g_spark_htim);

    // Setup PWM channel
    TIM_OC_InitTypeDef pwm = {0};
    pwm.OCMode     = TIM_OCMODE_PWM1; // HIGH while counter < CCR
    pwm.Pulse      = 0;               // CCR
    pwm.OCPolarity = TIM_OCPOLARITY_HIGH;
    pwm.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&g_spark_htim, &pwm, TIM_CHANNEL_2);

    // Init feedback
    feedback_init();
}

void pulse_generator_start() {
    feedback_start();
    pulse_generator_update();
    HAL_TIM_PWM_Start(&g_spark_htim, TIM_CHANNEL_2);

    g_is_enabled = true;
    g_is_erosion_active = false;
}

void pulse_generator_stop() {
    feedback_stop();
    HAL_TIM_PWM_Stop(&g_spark_htim, TIM_CHANNEL_2);

    g_is_enabled = false;
    g_is_erosion_active = false;
}

void pulse_generator_update() {
    g_spark_freq = static_cast<uint32_t>(1'000'000UL) / static_cast<uint32_t>(g_spark_t1_us + g_spark_t0_us);
    __HAL_TIM_SET_AUTORELOAD(&g_spark_htim, g_spark_t1_us + g_spark_t0_us);
    __HAL_TIM_SET_COMPARE(&g_spark_htim, TIM_CHANNEL_2, g_spark_t1_us);
}

void pulse_generator_process() {
    if (!g_is_enabled) {
        return;
    }
    
    static uint32_t s_arc_last_time_ms = 0;

    // Алгоритм работы:
    // - При коротком замыкании через проволоку длительность импульса составляет 3us
    // - Условие "current_cnt > 10000" защита от жесткого КЗ, но такого быть не должно,
    //   т.к. проволока имеет сопротивление и напряжение не упадет ниже порога срабатывания оптопары
    // - Длительность импульса холостого хода - 3-12 us, видимо это связано с закрытием транзистора оптопары
    // - При обычной работе генератора во время реза, длительность 1-2 us.
    // Мы ждем пока станок полностью прорежет текущий отрезок и только потом делаем следующий шаг
    // В качестве критерия используется отсутствие искры, т.е. длительность HIGH >= 3 более 100мс
    //
    // low_us < 2 - for 3 us T1
    // low_us < 1 - for 1 us T1
    auto [current_cnt, low_us] = feedback_read();
    if (current_cnt > 1000 || low_us < 1) { // current_cnt > 1000 us -- no pulse long time
        g_is_erosion_active = true;
        s_arc_last_time_ms = HAL_GetTick();
    } else {
        if (HAL_GetTick() - s_arc_last_time_ms > 100) { // 100 ms
            g_is_erosion_active = false;
        }
    }
}

uint16_t pulse_generator_get_t0() { return g_spark_t0_us; }
uint16_t pulse_generator_get_t1() { return g_spark_t1_us; }

void pulse_generator_set_t0(uint16_t t) { 
    g_spark_t0_us = constrain(t, 200, 500); 
    pulse_generator_update();
}
void pulse_generator_set_t1(uint16_t t) {
    g_spark_t1_us = constrain(t, 1, 10);
    pulse_generator_update();
}

bool pulse_generator_is_active() { return g_is_enabled; }
bool pulse_generator_is_erosion_active() { return g_is_erosion_active; }
uint16_t pulse_generator_get_freq() { return g_spark_freq; }

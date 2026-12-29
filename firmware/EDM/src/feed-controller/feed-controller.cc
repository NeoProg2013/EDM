#include "core.h"
#include "feed-controller.h"
#include "HX711.h"

#define HEAD_MOTORS_EN_PIN          (GPIO_PIN_8)
#define HEAD_MOTORS_EN_PORT         (GPIOA)
#define HEAD_FEEDER_STEP_PIN        (GPIO_PIN_12)
#define HEAD_FEEDER_STEP_PORT       (GPIOD)
#define HEAD_BRAKE_STEP_PIN         (GPIO_PIN_9)
#define HEAD_BRAKE_STEP_PORT        (GPIOC)

#define HEAD_HX711_VCC_PIN          (GPIO_PIN_11)
#define HEAD_HX711_VCC_PORT         (GPIOB)
#define HEAD_HX711_GND_PIN          (GPIO_PIN_12)
#define HEAD_HX711_GND_PORT         (GPIOB)
#define HEAD_HX711_DOUT_PIN         (GPIO_PIN_13)
#define HEAD_HX711_DOUT_PORT        (GPIOB)
#define HEAD_HX711_SCK_PIN          (GPIO_PIN_14)
#define HEAD_HX711_SCK_PORT         (GPIOB)

#define TENSION_SCALE               (1700) // 1700 bins = 1g


static hx711_t g_tension_sensor;

static TIM_HandleTypeDef g_head_feeder_htim = {0};
static TIM_HandleTypeDef g_head_brake_htim  = {0};

static int32_t g_feeder_period_us = 1'000'000UL / 100;
static int32_t g_brake_period_us  = 1'000'000UL / 90;
static const int32_t g_brake_period_base_us = 1000000UL / 100;

static bool     g_is_enabled   = false;
static int32_t  g_tension_bins = 0;


static void    update_head_speed();
static int32_t tension_pi_regulator(int32_t tension_bins);


/// ***************************************************************************
/// @brief  Configure the wire step timers and initialize the tension sensor
/// ***************************************************************************
void tension_init() {
    //
    // FEEDER

    // Setup head feeder: PA8 EN
    GPIO_InitTypeDef feeder_en_gpio = {0};
    feeder_en_gpio.Pin       = HEAD_MOTORS_EN_PIN;
    feeder_en_gpio.Mode      = GPIO_MODE_OUTPUT_PP;
    feeder_en_gpio.Pull      = GPIO_NOPULL;
    feeder_en_gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HEAD_MOTORS_EN_PORT, &feeder_en_gpio);
    HAL_GPIO_WritePin(HEAD_MOTORS_EN_PORT, HEAD_MOTORS_EN_PIN, GPIO_PIN_SET);

    // Setup head feeder: PD12 STEP PWM
    GPIO_InitTypeDef feeder_step_gpio = {0};
    feeder_step_gpio.Pin       = HEAD_FEEDER_STEP_PIN;
    feeder_step_gpio.Mode      = GPIO_MODE_AF_PP;
    feeder_step_gpio.Pull      = GPIO_NOPULL;
    feeder_step_gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    feeder_step_gpio.Alternate = GPIO_AF2_TIM4;
    HAL_GPIO_Init(HEAD_FEEDER_STEP_PORT, &feeder_step_gpio);

    // Setup TIM4: ABP1 clock source (42 MHz)
    g_head_feeder_htim.Instance               = TIM4;
    g_head_feeder_htim.Init.Prescaler         = 83; // Prescaler = 2 * 42 - 1 = 83: one tick = 1 us
    g_head_feeder_htim.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_head_feeder_htim.Init.Period            = g_feeder_period_us;
    g_head_feeder_htim.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_head_feeder_htim.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE; // To avoid glitch for period update
    HAL_TIM_PWM_Init(&g_head_feeder_htim);

    // Setup PWM channel: duty 50%
    TIM_OC_InitTypeDef feeder_pwm = {0};
    feeder_pwm.OCMode     = TIM_OCMODE_PWM1; // HIGH while counter < CCR
    feeder_pwm.Pulse      = 0; // CCR
    feeder_pwm.OCPolarity = TIM_OCPOLARITY_HIGH;
    feeder_pwm.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&g_head_feeder_htim, &feeder_pwm, TIM_CHANNEL_1);

    //
    // BRAKE

    // Setup head brake: PC9 STEP PWM
    GPIO_InitTypeDef brake_step_gpio = {0};
    brake_step_gpio.Pin       = HEAD_BRAKE_STEP_PIN;
    brake_step_gpio.Mode      = GPIO_MODE_AF_PP;
    brake_step_gpio.Pull      = GPIO_NOPULL;
    brake_step_gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    brake_step_gpio.Alternate = GPIO_AF2_TIM3;
    HAL_GPIO_Init(HEAD_BRAKE_STEP_PORT, &brake_step_gpio);

    // Setup TIM3: ABP1 clock source (42 MHz)
    g_head_brake_htim.Instance               = TIM3;
    g_head_brake_htim.Init.Prescaler         = 83; // Prescaler = 2 * 42 - 1 = 83: one tick = 1 us
    g_head_brake_htim.Init.CounterMode       = TIM_COUNTERMODE_UP;
    g_head_brake_htim.Init.Period            = g_brake_period_us;
    g_head_brake_htim.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    g_head_brake_htim.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE; // To avoid glitch for period update
    HAL_TIM_PWM_Init(&g_head_brake_htim);

    // Setup PWM channel: duty 50%
    TIM_OC_InitTypeDef brake_pwm = {0};
    brake_pwm.OCMode     = TIM_OCMODE_PWM1; // HIGH while counter < CCR
    brake_pwm.Pulse      = 0; // CCR
    brake_pwm.OCPolarity = TIM_OCPOLARITY_HIGH;
    brake_pwm.OCFastMode = TIM_OCFAST_DISABLE;
    HAL_TIM_PWM_ConfigChannel(&g_head_brake_htim, &brake_pwm, TIM_CHANNEL_4);

    //
    // Setup head tension sensor (HX711)

    // VCC: PB11
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = HEAD_HX711_VCC_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HEAD_HX711_VCC_PORT, &gpio);
    HAL_GPIO_WritePin(HEAD_HX711_VCC_PORT, HEAD_HX711_VCC_PIN, GPIO_PIN_SET);

    // GND: PB12
    gpio.Pin   = HEAD_HX711_GND_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(HEAD_HX711_GND_PORT, &gpio);
    HAL_GPIO_WritePin(HEAD_HX711_GND_PORT, HEAD_HX711_GND_PIN, GPIO_PIN_RESET);

    g_tension_sensor.begin(HEAD_HX711_DOUT_PORT, HEAD_HX711_DOUT_PIN, HEAD_HX711_SCK_PORT, HEAD_HX711_SCK_PIN);
    g_tension_sensor.set_offset(175000);
    // 500g = 850 000
}

/// ***************************************************************************
/// @brief  Enable the shared stepper drivers and start feeder and brake pulses
/// ***************************************************************************
void tension_start() {
    if (g_is_enabled) {
        return;
    }

    update_head_speed();

    // Enable drivers
    HAL_GPIO_WritePin(HEAD_MOTORS_EN_PORT, HEAD_MOTORS_EN_PIN, GPIO_PIN_RESET); 
    HAL_TIM_PWM_Start(&g_head_feeder_htim, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&g_head_brake_htim, TIM_CHANNEL_4);

    g_is_enabled = true;
}

/// ***************************************************************************
/// @brief  Stop feeder and brake pulses without changing the shared driver enable
/// ***************************************************************************
void tension_stop() {
    if (!g_is_enabled) {
        return;
    }

    // Disable drivers
    // HAL_GPIO_WritePin(HEAD_MOTORS_EN_PORT, HEAD_MOTORS_EN_PIN, GPIO_PIN_SET);  // Disable feeder driver
    HAL_TIM_PWM_Stop(&g_head_feeder_htim, TIM_CHANNEL_1);
    HAL_TIM_PWM_Stop(&g_head_brake_htim, TIM_CHANNEL_4);

    g_is_enabled = false;
}

/// ***************************************************************************
/// @brief  Stop the wire step timers and disable all stepper drivers
/// @note   Call only from the HardFault handler after it disables interrupts
/// @thread isr
/// ***************************************************************************
void tension_hardfault_shutdown() {
    TIM3->CR1 &= ~TIM_CR1_CEN;
    TIM4->CR1 &= ~TIM_CR1_CEN;
    HAL_GPIO_WritePin(HEAD_MOTORS_EN_PORT, HEAD_MOTORS_EN_PIN, GPIO_PIN_SET); // Shared EN: X, Y, feeder, brake
}

/// ***************************************************************************
/// @brief  Collect tension samples and update the feeder timing when enabled
/// ***************************************************************************
void tension_process() {
    static int32_t s_tension_acc = 0;
    static int32_t s_tension_acc_n = 0;

    if (g_tension_sensor.is_ready()) {
        int32_t s24 = g_tension_sensor.read();
        s24 = -s24; // Flip
        if (s24 < 0) {
            s24 = 0; // Cutout wrong load direction
        }
        s_tension_acc += s24;
        s_tension_acc_n++;
    }

    if (s_tension_acc_n >= 20) {
        if (g_is_enabled) {
            g_feeder_period_us = tension_pi_regulator(s_tension_acc / s_tension_acc_n);
            update_head_speed();


            // int32_t v = (s_tension_acc / s_tension_acc_n);
            // int32_t d = 800 * TENSION_SCALE - v; // 800g
            // int32_t offset_us = d / 255; // Just I regulator (I=0.004)
            
            // // g_brake_period_us = constrain(g_brake_period_base_us + offset_us, 9000, 13000);
            // g_feeder_period_us = constrain(g_feeder_period_us - offset_us, 6000, 10000);
            
            // LOG_DEBUGF("v=%d d=%d offset_us=%d g_feeder_period_us=%d", v, d, offset_us, g_feeder_period_us);

            // update_head_speed();
        }
        
        g_tension_bins = s_tension_acc / s_tension_acc_n;

        s_tension_acc = 0;
        s_tension_acc_n = 0;
    }
}



/// ***************************************************************************
/// @brief  Get the configured feeder step period
/// @return Period setting in microseconds, limited to the uint16_t range
/// ***************************************************************************
uint16_t tension_get_feeder_period_us() { return constrain(g_feeder_period_us, 0, UINT16_MAX); }

/// ***************************************************************************
/// @brief  Get the configured brake step period
/// @return Period setting in microseconds, limited to the uint16_t range
/// ***************************************************************************
uint16_t tension_get_brake_period_us()  { return constrain(g_brake_period_us, 0, UINT16_MAX);  }

/// ***************************************************************************
/// @brief  Get the latest averaged wire tension
/// @return Tension in whole grams
/// ***************************************************************************
uint16_t tension_get_tension_g()        { return abs(g_tension_bins) / TENSION_SCALE; }




/// ***************************************************************************
/// @brief  Apply the feeder and brake step periods with a minimum setting of 2 us
/// ***************************************************************************
static void update_head_speed() {
    if (g_feeder_period_us < 2) g_feeder_period_us = 2;
    if (g_brake_period_us < 2)  g_brake_period_us  = 2;

    // Update feeder freq
    __HAL_TIM_SET_AUTORELOAD(&g_head_feeder_htim, g_feeder_period_us);
    __HAL_TIM_SET_COMPARE(&g_head_feeder_htim, TIM_CHANNEL_1, g_feeder_period_us / 2);

    // Update brake freq
    __HAL_TIM_SET_AUTORELOAD(&g_head_brake_htim, g_brake_period_us);
    __HAL_TIM_SET_COMPARE(&g_head_brake_htim, TIM_CHANNEL_4, g_brake_period_us / 2);
}

/// ***************************************************************************
/// @brief  PI regulator for wire tension: calculate feeder step period
/// @param  tension_bins: averaged tension, bins
/// @return feeder step period, us
/// ***************************************************************************
static int32_t tension_pi_regulator(int32_t tension_bins) {
    // PI regulator:
    // Output: period = base - (P + I), where I = s_integral / s_ki_div.
    static const int32_t s_target_bins    = 800 * TENSION_SCALE; // 800g
    static const int32_t s_kp_div         = 255;  // P: 1 us per 255 bins
    static const int32_t s_ki_div         = 1020; // I: Ti = 4 regulator cycles
    static const int32_t s_period_base_us = 8000;
    static const int32_t s_period_min_us  = 6000;
    static const int32_t s_period_max_us  = 10000;

    static int32_t s_integral = 0; // Sum of errors, bins

    int32_t error     = s_target_bins - tension_bins;
    int32_t integral  = s_integral + error;

    int32_t p_us      = error / s_kp_div;
    int32_t i_us      = integral / s_ki_div;
    int32_t period_us = s_period_base_us - (p_us + i_us);

    // Anti-windup: freeze the integral while the output is saturated
    if (period_us >= s_period_min_us && period_us <= s_period_max_us) {
        s_integral = integral;
    }

    // LOG_DEBUGF("v=%d e=%d p=%d i=%d period=%d", tension_bins, error, p_us, i_us, period_us);
    return period_us;
}
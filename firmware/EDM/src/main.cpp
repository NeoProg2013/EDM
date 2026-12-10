#include "core.h"
#include "feed-controller.h"
#include "pulse-generator.h"
#include "motion_controller.h"
#include "gui.h"
#include "periphery.h"

// #define DEBUG_PIN_1                 (PD10)
// #define DEBUG_PIN_2                 (PD9)
// #define DEBUG_PIN_3                 (PD8)
// #define DEBUG_PIN_4                 (PD15)

motion_controller_t motion_controller;
bool g_is_enabled = false;


static void system_clock_init() {
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    
    // Init HSE & PLL
    RCC_OscInitTypeDef osc = {0};
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState       = RCC_HSE_ON;
    osc.PLL.PLLState   = RCC_PLL_ON;
    osc.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = 8;             // 8 MHz -> 1 MHz
    osc.PLL.PLLN = 336;           // 1 MHz -> 336 MHz
    osc.PLL.PLLP = RCC_PLLP_DIV2; // SYSCLK: 336 MHz -> 168 MHz
    osc.PLL.PLLQ = 7;             // USB/SDIO: 336 MHz -> 48 MHz
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        while (1);
    }

    // Setup clock source as PLL
    // For 3V3 on 168 MHz require 5 ticks for flash memory
    RCC_ClkInitTypeDef clk = {0};
    clk.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1; // HCLK = 168 MHz
    clk.APB1CLKDivider = RCC_HCLK_DIV4;   // PCLK1 = 42 MHz
    clk.APB2CLKDivider = RCC_HCLK_DIV2;   // PCLK2 = 84 MHz
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK) {
        while (1);
    }

    __HAL_RCC_SYSCFG_CLK_ENABLE();
    __HAL_RCC_TIM1_CLK_ENABLE();
    __HAL_RCC_TIM2_CLK_ENABLE();
    __HAL_RCC_TIM3_CLK_ENABLE();
    __HAL_RCC_TIM4_CLK_ENABLE();
    __HAL_RCC_TIM5_CLK_ENABLE();
    __HAL_RCC_TIM8_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_SPI1_CLK_ENABLE();
    __HAL_RCC_SPI2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
}

int main() {
    HAL_Init();
    system_clock_init();

    // SEGGER_RTT_Init();
    // SEGGER_RTT_WriteString(0, "Hello from PlatformIO via J-Link RTT!\r\n");

    //
    // Periph
    periphery_init();
    tension_init();
    tension_start();
    pulse_generator_init();
    gui_init();

    // Motion core
    motion_controller.init();

    while (1) {
        //
        // GUI
        gui_input_t gui_input = {
            .erosion_status = g_is_enabled,
            .pump_status    = periphery_pump_is_on(),
            .motion_state   = !motion_controller.is_busy(),
            .tension_g      = tension_get_tension_g(),
            .feeder_us      = tension_get_feeder_period_us(),
            .brake_us       = tension_get_brake_period_us(),
            .t1             = pulse_generator_get_t1(),
            .t0             = pulse_generator_get_t0(),
            .x              = motion_controller.get_current_x(),
            .y              = motion_controller.get_current_y()
        };
        gui_output_t gui_output = gui_process(gui_input);

        // Update EDM parameters
        switch (gui_output.cmd) {
        case gui_output_t::CMD_TOOGLE_EROSION:
            g_is_enabled = !g_is_enabled;
            break;
        case gui_output_t::CMD_INC_T0:
            pulse_generator_set_t0(pulse_generator_get_t0() + 10);
            break;
        case gui_output_t::CMD_DEC_T0:
            pulse_generator_set_t0(pulse_generator_get_t0() - 10);
            break;
        case gui_output_t::CMD_INC_T1:
            pulse_generator_set_t1(pulse_generator_get_t1() + 1);
            break;
        case gui_output_t::CMD_DEC_T1:
            pulse_generator_set_t1(pulse_generator_get_t1() - 1);
            break;
        case gui_output_t::CMD_PUMP_ON:
            motion_controller.move_rel(-50000, 0);
            periphery_pump_on();
            break;
        case gui_output_t::CMD_PUMP_OFF:
            periphery_pump_off();
            break;
        }
    
        // Manual head adjust
        if (!motion_controller.is_busy()) {
            switch (gui_output.cmd) {
            case gui_output_t::CMD_INC_X:
                motion_controller.move_rel(500, 0);
                break;
            case gui_output_t::CMD_DEC_X:
                motion_controller.move_rel(-500, 0);
                break;
            case gui_output_t::CMD_INC_Y:
                motion_controller.move_rel(0, 500);
                break;
            case gui_output_t::CMD_DEC_Y:
                motion_controller.move_rel(0, -500);
                break;
            }
        }

        //
        // Erosion control
        if (!pulse_generator_process()) {
            g_is_enabled = false; // Shutdown request
        }
        if (pulse_generator_is_active()) {
            // Мы ждем пока станок полностью прорежет текущий отрезок и только потом делаем следующий шаг
            if (pulse_generator_is_erosion_active()) {
                motion_controller.lock();
            } else {
                motion_controller.unlock();
            }
        }
        
        // 
        // Tension control
        tension_process();

        //
        // Motion core
        motion_controller.process();

        //
        // Shutdown
        static bool is_periph_enabled = false;
        if (g_is_enabled) {
            if (!is_periph_enabled) {
                tension_start();
                pulse_generator_start();
                motion_controller.unlock(); // Resume motion
                is_periph_enabled = true;
            }
        } else {
            if (is_periph_enabled) {
                tension_stop();
                pulse_generator_stop();
                motion_controller.lock(); // Pause motion
                is_periph_enabled = false;
            }
        }
    }
}

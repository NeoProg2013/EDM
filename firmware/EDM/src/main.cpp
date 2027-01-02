#include "core.h"
#include "edm-debug.h"
#include "feed-controller.h"
#include "pulse-generator.h"
#include "motion_controller.h"
#include "gui.h"
#include "periphery.h"
#include "commands.h"
#include "ring-buffer.h"
#include "reprap.h"

// #define DEBUG_PIN_1                 (PD10)
// #define DEBUG_PIN_2                 (PD9)
// #define DEBUG_PIN_3                 (PD8)
// #define DEBUG_PIN_4                 (PD15)

motion_controller_t motion_controller;

static ring_buffer_t<cmd_t, 64> g_cmd_queue;
static bool g_is_paused = false;
static bool g_is_halted { }; // Machine halt latched by an emergency stop and cleared by M999


/// ***************************************************************************
/// @brief  Configure the system clock and enable the peripheral clocks
/// ***************************************************************************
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
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
}

/// ***************************************************************************
/// @brief  Start wire tension control and pulse generator
/// ***************************************************************************
static void erosion_start() {
    motion_controller.set_slow_mode();
    periphery_pump_on();
    periphery_wire_supply_on();
    periphery_wire_takeup_on();
    pulse_generator_start();
    tension_start();
}

/// ***************************************************************************
/// @brief  Stop wire tension control and pulse generator
/// ***************************************************************************
static void erosion_stop() {
    motion_controller.set_fast_mode();
    tension_stop();
    periphery_pump_off();
    periphery_wire_supply_off();
    periphery_wire_takeup_off();
    pulse_generator_stop();
}

/// ***************************************************************************
/// @brief  Execute one command
/// @param  cmd: command to execute
/// ***************************************************************************
static void execute_cmd(const cmd_t& cmd) {
    if (cmd.id == cmd_t::CMD_NONE) {
        
    }
    else if (cmd.id == cmd_t::CMD_EROSION_START) {
        erosion_start();
    }
    else if (cmd.id == cmd_t::CMD_EROSION_STOP) {
        erosion_stop();
    }
    else if (cmd.id == cmd_t::CMD_PAUSE_TOGGLE) {
        if (g_is_paused) {
            erosion_start();
            g_is_paused = false;
        } else {
            erosion_stop();
            g_is_paused = true;
        }
    }
    else if (cmd.id == cmd_t::CMD_PUMP_ON) {
        periphery_pump_on();
    }
    else if (cmd.id == cmd_t::CMD_PUMP_OFF) {
        periphery_pump_off();
    }
    else if (cmd.id == cmd_t::CMD_WIRE_SUPPLY_ON) {
        periphery_wire_supply_on();
    }
    else if (cmd.id == cmd_t::CMD_WIRE_SUPPLY_OFF) {
        periphery_wire_supply_off();
    }
    else if (cmd.id == cmd_t::CMD_WIRE_TAKEUP_ON) {
        periphery_wire_takeup_on();
    }
    else if (cmd.id == cmd_t::CMD_WIRE_TAKEUP_OFF) {
        periphery_wire_takeup_off();
    }
    else if (cmd.id == cmd_t::CMD_T0_ADJUST) {
        pulse_generator_set_t0(pulse_generator_get_t0() + cmd.get<cmd_t::adjust_t>().delta);
    }
    else if (cmd.id == cmd_t::CMD_T1_ADJUST) {
        pulse_generator_set_t1(pulse_generator_get_t1() + cmd.get<cmd_t::adjust_t>().delta);
    }
    else if (cmd.id == cmd_t::CMD_MOVE) {
        if (motion_controller.is_busy()) {
            return;
        }

        // Relative offsets are added to the last commanded position (mm), so rounding to steps does not accumulate
        const cmd_t::xy_t& move = cmd.get<cmd_t::xy_t>();
        float x = motion_controller.get_target_x_mm();
        if (move.x.has_value()) {
            x = move.is_relative ? x + move.x.value() : move.x.value();
        }
        float y = motion_controller.get_target_y_mm();
        if (move.y.has_value()) {
            y = move.is_relative ? y + move.y.value() : move.y.value();
        }
        motion_controller.start_move(x, y);
    }
    else if (cmd.id == cmd_t::CMD_SET_POSITION) {
        if (motion_controller.is_busy()) {
            return;
        }

        const cmd_t::xy_t& move = cmd.get<cmd_t::xy_t>();
        motion_controller.set_position(move.x.value_or(motion_controller.get_target_x_mm()),
                                       move.y.value_or(motion_controller.get_target_y_mm()));
    }
    else if (cmd.id == cmd_t::CMD_EMERGENCY_STOP) {
        erosion_stop();
        g_cmd_queue.clear();
        motion_controller.abort();
        g_is_paused = false;
        g_is_halted = true;
    }
    else if (cmd.id == cmd_t::CMD_CLEAR_HALT) {
        g_is_halted = false;
    }
    else if (cmd.id == cmd_t::CMD_PAUSE) {
        erosion_stop();
        g_is_paused = true;
    }
    else if (cmd.id == cmd_t::CMD_PROGRAM_END) {
        erosion_stop();
    }
    else { // Unknown command: programmer error
        ASSERT(false);  
    }
}

/// ***************************************************************************
/// @brief  Execute next queued command when motion is done and not paused
/// ***************************************************************************
static void process_cmd_queue() {
    cmd_t cmd;
    if (!g_cmd_queue.pop(&cmd)) {
        return;
    }
    execute_cmd(cmd);
}

/// ***************************************************************************
/// @brief  Get the machine state displayed on the status page
/// ***************************************************************************
static gui_input_t::state_t get_state() {
    if (g_is_halted) {
        return gui_input_t::STATE_HALTED;
    }
    else if (g_is_paused) {
        return gui_input_t::STATE_PAUSE;
    }
    else if (pulse_generator_is_active()) {
        return gui_input_t::STATE_RUN;
    }
    return gui_input_t::STATE_IDLE;
}

/// ***************************************************************************
/// @brief  Initialize the controller and run the main processing loop
/// @return Does not return
/// ***************************************************************************
int main() {
    HAL_Init();
    system_clock_init();

    debug_init();
    debug_log("Hello from PlatformIO via J-Link RTT!\r\n");

    //
    // Periph
    periphery_init();
    tension_init();
    pulse_generator_init();
    gui_init();

    // Motion core
    motion_controller.init();

    // Host link
    reprap_init();

    while (1) {
        //
        // Read one host command before processing motion
        {
            const reprap_input_t reprap_input = {
                .is_idle   = g_cmd_queue.is_empty() && !motion_controller.is_busy(),
                .is_halted = g_is_halted,
                .x_mm      = motion_controller.get_x_mm(),
                .y_mm      = motion_controller.get_y_mm(),
                .x_steps   = motion_controller.get_x_steps(),
                .y_steps   = motion_controller.get_y_steps()
            };
            const cmd_t host_cmd = reprap_process(reprap_input);

            if (host_cmd.id != cmd_t::CMD_NONE) {
                switch (host_cmd.id) {
                case cmd_t::CMD_EMERGENCY_STOP: // Emergency stop bypass the queue
                    execute_cmd(host_cmd);
                    reprap_report_halt(reprap_get_last_error());
                    reprap_ack();
                    break;
                case cmd_t::CMD_CLEAR_HALT: // Fault reset bypass the queue
                    execute_cmd(host_cmd);
                    reprap_ack();
                    break;
                default:
                    if (g_is_halted) {
                        reprap_ack(); // Acknowledge the discarded host command without enqueuing it
                    } else {
                        if (g_cmd_queue.push(host_cmd)) {
                            reprap_ack();
                        }
                    }
                }
            }
        }

        //
        // Erosion process
        if (!pulse_generator_process()) { // Short circuit is detected?
            erosion_stop();
            g_is_paused = true;
        }

        // Wait until the machine finishes cutting the current segment before proceeding to the next step
        if (pulse_generator_is_erosion_active()) {
            motion_controller.lock();
        } else {
            motion_controller.unlock();
        }

        //
        // Motion controller
        {
            const cmd_t motion_cmd = motion_controller.process();
            if (motion_cmd.id == cmd_t::CMD_EMERGENCY_STOP && !g_is_halted) {
                execute_cmd(motion_cmd);
                reprap_report_halt(motion_controller.get_last_error());
            }
        }

        //
        // GUI
        {
            const gui_input_t gui_input = {
                .state              = get_state(),
                .pump_status        = periphery_pump_is_on(),
                .wire_supply_status = periphery_wire_supply_is_on(),
                .wire_takeup_status = periphery_wire_takeup_is_on(),
                .motion_state       = !motion_controller.is_busy(),
                .tension_g          = tension_get_tension_g(),
                .t1                 = pulse_generator_get_t1(),
                .t0                 = pulse_generator_get_t0(),
                .x                  = scast<int16_t>(lroundf(motion_controller.get_x_mm())),
                .y                  = scast<int16_t>(lroundf(motion_controller.get_y_mm()))
            };
            const gui_output_t gui_output = gui_process(gui_input);

            if (pulse_generator_is_active()) {
                // Keyboard: only pause/resume while host program is running
                if (gui_output.cmd.id == cmd_t::CMD_PAUSE_TOGGLE) {
                    execute_cmd(gui_output.cmd);
                }
            } else {
                execute_cmd(gui_output.cmd);
            }
        }

        //
        // Command queue
        if (!g_is_paused && !motion_controller.is_busy()) {
            process_cmd_queue();
        }

        // 
        // Tension control
        tension_process();
    }
}

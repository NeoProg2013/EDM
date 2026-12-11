#ifndef CORE_H
#define CORE_H

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <optional>
#include <string_view>
#include <ctype.h>
#include <cstring>
#include <cstdarg>
#include <cstdio>
#include <variant>
#include "SEGGER_RTT.h"

#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define BUILD_UINT16(msb, lsb)   (((uint16_t)(msb) << 8) | (uint8_t)(lsb))

// Programmer error: trap to HardFault
#define ASSERT(cond)  do { if (!(cond)) { __builtin_trap(); } } while (0)

extern uint64_t HAL_GetTickUs();

// SYSCLK = 168 MHz 
// HCLK (AHB) = 168 MHz 
// PCLK1 (APB1) = 42 MHz
// PCLK2 (APB2) = 84 MHz


// Pin map
//
// +------+------------------+--------------------+---------------------------------+-----------------------------------+
// | Pin  | Signal           | Peripheral         | Notes                           | File(s)                           |
// +------+------------------+--------------------+---------------------------------+-----------------------------------+
// | PA0  | MOSFET_GATE_GND  | GPIO output        | Spark module, gate GND control  | spark.cpp                         |
// | PA1  | MOSFET_GATE_CTRL | TIM2_CH2           | Spark PWM output, AF1           | spark.cpp                         |
// | PA2  | PUMP             | TIM5_CH3           | Pump PWM 1 kHz, AF2, active high| periphery.cc                      |
// | PA3  | RESERVED         | GPIO output        | Future periphery                | -                                 |
// | PA8  | STEPPERS_EN      | GPIO output        | All steppers driver enable      | tension.cpp, motion_controller.cc |
// | PA9  | Y_STEP           | GPIO output        | Y axis step                     | motion_controller.cc              |
// | PA10 | Y_DIR            | GPIO output        | Y axis direction                | motion_controller.cc              |
// | PA11 | X_STEP           | GPIO output        | X axis step                     | motion_controller.cc              |
// | PA12 | X_DIR            | GPIO output        | X axis direction                | motion_controller.cc              |
// | PB11 | HEAD_HX711_VCC   | GPIO output        | HX711 software-powered VCC      | tension.cpp                       |
// | PB12 | HEAD_HX711_GND   | GPIO output        | HX711 software-driven GND       | tension.cpp                       |
// | PB13 | HEAD_HX711_DOUT  | GPIO input         | HX711 data output               | tension.cpp, HX711.cpp,           |
// | PB14 | HEAD_HX711_SCK   | GPIO output        | HX711 serial clock              | tension.cpp, HX711.cpp,           |
// | PC6  | FEEDBACK         | TIM8 input capture | Feedback pulse measurement, AF3 | main.cpp                          |
// | PC9  | HEAD_BRAKE_STEP  | TIM3_CH4           | Brake PWM output, AF2           | tension.cpp                       |
// | PD12 | HEAD_FEEDER_STEP | TIM4_CH1           | Feeder PWM output, AF2          | tension.cpp                       |
// | PD5  | HOST_TX          | USART2_TX          | RepRap host link, AF7, DMA1 S6  | usart2.cc                         |
// | PD6  | HOST_RX          | USART2_RX          | RepRap host link, AF7, DMA1 S5  | usart2.cc                         |
// | PB6  | BTN_CENTER       | GPIO input         | Keyboard, pull-up, active low   | keyboard.cc                       |
// | PB7  | BTN_RIGHT        | GPIO input         | Keyboard, pull-up, active low   | keyboard.cc                       |
// | PB8  | BTN_UP           | GPIO input         | Keyboard, pull-up, active low   | keyboard.cc                       |
// | PB9  | BTN_DOWN         | GPIO input         | Keyboard, pull-up, active low   | keyboard.cc                       |
// | PE0  | BTN_LEFT         | GPIO input         | Keyboard, pull-up, active low   | keyboard.cc                       |
// | PE1  | BTN_START_STOP   | GPIO input         | Keyboard, pull-up, active low   | keyboard.cc                       |
// +------+------------------+--------------------+---------------------------------+-----------------------------------+
//
// Peripheral summary:
// - GPIO outputs: PA0 spark GND, PA8 steppers enable, PA9 Y_STEP, PA10 Y_DIR,
//   PA11 X_STEP, PA12 X_DIR, PB11 HX711 VCC, PB12 HX711 GND, PB14 HX711 SCK
// - GPIO inputs: PB13 HX711 DOUT, PB6-PB9 and PE0-PE1 keyboard buttons
// - TIM2_CH2: PA1 spark PWM (spark.cpp)
// - TIM3_CH4: PC9 brake PWM (tension.cpp)
// - TIM4_CH1: PD12 feeder PWM (tension.cpp)
// - TIM5_CH3: PA2 pump PWM (periphery.cc)
// - TIM8 input capture: PC6 feedback (main.cpp)
//
// Notes:
// - PA8 is shared as common enable for both X and Y stepper drivers.

// - SPI: PA5 / PA6 / PA7
// - CS: PA4

#endif // CORE_H

#ifndef _CORE_H_
#define _CORE_H_

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <expected>
#include <optional>
#include <string_view>
#include <ctype.h>
#include <cstring>

#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define BUILD_UINT16(msb, lsb)   (((uint16_t)(msb) << 8) | (uint8_t)(lsb))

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
// | PA2  | USART2_TX        | USART2             | Telemetry TX, AF7               | telemetry.cc, isr.cc,             |
// | PA3  | USART2_RX        | USART2             | Telemetry RX, AF7               | telemetry.cc, isr.cc,             |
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
// +------+------------------+--------------------+---------------------------------+-----------------------------------+
//
// Peripheral summary:
// - GPIO outputs: PA0 spark GND, PA8 steppers enable, PA9 Y_STEP, PA10 Y_DIR,
//   PA11 X_STEP, PA12 X_DIR, PB11 HX711 VCC, PB12 HX711 GND, PB14 HX711 SCK
// - GPIO inputs: PB13 HX711 DOUT
// - TIM2_CH2: PA1 spark PWM (spark.cpp)
// - TIM3_CH4: PC9 brake PWM (tension.cpp)
// - TIM4_CH1: PD12 feeder PWM (tension.cpp)
// - TIM8 input capture: PC6 feedback (main.cpp)
// - USART2: PA2 TX, PA3 RX (telemetry.cc, telemetry.h, isr.cc)
// - DMA1_Stream6: USART2 TX DMA (telemetry.cc, telemetry.h, isr.cc)
// - IRQs: USART2_IRQn, DMA1_Stream6_IRQn (telemetry.cc, isr.cc)
//
// Notes:
// - TIM1 clock is enabled in main.cpp, but active TIM1 channel usage was not found in the current code.
// - GPIOE clock is enabled in main.cpp, but active GPIOE pin usage was not found in the current code.
// - PA8 is shared as common enable for both X and Y stepper drivers.


// - SPI: PA5 / PA6 / PA7
// - CS: PA4


#endif // _CORE_H_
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
#include <iterator>
#include <utility>
#include "SEGGER_RTT.h"

#define rcast reinterpret_cast
#define scast static_cast

#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#define BUILD_UINT16(msb, lsb)   (((uint16_t)(msb) << 8) | (uint8_t)(lsb))

// Programmer error: trap to HardFault
#define ASSERT(cond)  do { if (!(cond)) { __builtin_trap(); } } while (0)

#define LOG_INIT()           SEGGER_RTT_Init()
#define LOG_DEBUG(S)         SEGGER_RTT_WriteString(0, S "\r\n")
#define LOG_DEBUGF(fmt, ...) SEGGER_RTT_printf(0, fmt "\r\n", ##__VA_ARGS__)

/// ***************************************************************************
/// @brief  Read the HAL tick with microsecond resolution from SysTick
/// @return Time since startup in microseconds, based on the wrapping HAL tick
/// @thread main
/// ***************************************************************************
extern uint64_t HAL_GetTickUs();

// SYSCLK = 168 MHz 
// HCLK (AHB) = 168 MHz 
// PCLK1 (APB1) = 42 MHz
// PCLK2 (APB2) = 84 MHz


// ****************************************************************************
// Black STM32F407VE board: header pins and MCU peripheral functions
// (ETH, DCMI, FSMC, OTG_HS ULPI, TRACE and I2S are omitted)
// J1 = on-board TFT header (FSMC + touch), J6 = on-board serial header
// U  = '*' if the pin is used by this firmware
// ****************************************************************************
//
// J2 (2x24): odd pins in the left row, even pins in the right row
// ----+------+---+-------------------------+----------------------------------------------------
//  #  | Pin  | U | On board                | Functions
// ----+------+---+-------------------------+----------------------------------------------------
//  1  | 5V   |   |                         |
//  2  | 5V   |   |                         |
//  3  | 5V   |   |                         |
//  4  | 5V   |   |                         |
//  5  | 3V3  |   |                         |
//  6  | 3V3  |   |                         |
//  7  | 3V3  |   |                         |
//  8  | 3V3  |   |                         |
//  9  | GND  |   |                         |
// 10  | GND  |   |                         |
// 11  | PE2  |   |                         | -
// 12  | PE3  |   | button K1 (active low)  | -
// 13  | PE4  |   | button K0 (active low)  | -
// 14  | PE5  |   |                         | TIM9_CH1
// 15  | PE6  |   |                         | TIM9_CH2
// 16  | PC13 |   |                         | RTC_AF1 (low drive: 3 mA, 2 MHz max)
// 17  | PC0  | * |                         | ADC123_IN10
// 18  | PC1  |   |                         | ADC123_IN11
// 19  | PC2  | * |                         | SPI2_MISO, ADC123_IN12
// 20  | PC3  | * |                         | SPI2_MOSI, ADC123_IN13
// 21  | VR-  |   |                         |
// 22  | VR+  |   |                         |
// 23  | PA0  | * | button WK_UP (act. high)| TIM2_CH1_ETR, TIM5_CH1, TIM8_ETR, USART2_CTS, UART4_TX, ADC123_IN0, WKUP
// 24  | PA1  | * |                         | TIM2_CH2, TIM5_CH2, USART2_RTS, UART4_RX, ADC123_IN1
// 25  | PA2  |   |                         | TIM2_CH3, TIM5_CH3, TIM9_CH1, USART2_TX, ADC123_IN2
// 26  | PA3  |   |                         | TIM2_CH4, TIM5_CH4, TIM9_CH2, USART2_RX, ADC123_IN3
// 27  | PA4  | * |                         | SPI1_NSS, SPI3_NSS, USART2_CK, ADC12_IN4, DAC_OUT1
// 28  | PA5  | * |                         | TIM2_CH1_ETR, TIM8_CH1N, SPI1_SCK, ADC12_IN5, DAC_OUT2
// 29  | PA6  | * | LED D1 (sink)           | TIM1_BKIN, TIM3_CH1, TIM8_BKIN, TIM13_CH1, SPI1_MISO, ADC12_IN6
// 30  | PA7  | * | LED D3 (sink)           | TIM1_CH1N, TIM3_CH2, TIM8_CH1N, TIM14_CH1, SPI1_MOSI, ADC12_IN7
// 31  | PC4  | * |                         | ADC12_IN14
// 32  | PC5  | * | J1 touch PEN            | ADC12_IN15
// 33  | PB0  |   | W25Q16 /CS              | TIM1_CH2N, TIM3_CH3, TIM8_CH2N, ADC12_IN8
// 34  | PB1  |   | J1 LCD backlight        | TIM1_CH3N, TIM3_CH4, TIM8_CH3N, ADC12_IN9
// 35  | PE7  |   | J1 FSMC D4              | TIM1_ETR
// 36  | PE8  |   | J1 FSMC D5              | TIM1_CH1N
// 37  | PE9  |   | J1 FSMC D6              | TIM1_CH1
// 38  | PE10 |   | J1 FSMC D7              | TIM1_CH2N
// 39  | PE11 |   | J1 FSMC D8              | TIM1_CH2
// 40  | PE12 |   | J1 FSMC D9              | TIM1_CH3N
// 41  | PE13 | * | J1 FSMC D10             | TIM1_CH3
// 42  | PE14 | * | J1 FSMC D11             | TIM1_CH4
// 43  | PE15 |   | J1 FSMC D12             | TIM1_BKIN
// 44  | PB10 | * |                         | TIM2_CH3, I2C2_SCL, SPI2_SCK, USART3_TX
// 45  | PB11 | * |                         | TIM2_CH4, I2C2_SDA, USART3_RX
// 46  | PB12 | * | J1 touch CS             | TIM1_BKIN, I2C2_SMBA, SPI2_NSS, USART3_CK, CAN2_RX
// 47  | PB13 | * | J1 touch CLK            | TIM1_CH1N, SPI2_SCK, USART3_CTS, CAN2_TX
// 48  | PB14 | * | J1 touch MISO           | TIM1_CH2N, TIM8_CH2N, TIM12_CH1, SPI2_MISO, USART3_RTS
// ----+------+---+-------------------------+----------------------------------------------------
//
// J3 (2x24): odd pins in the left row, even pins in the right row
// ----+------+---+-------------------------+----------------------------------------------------
//  #  | Pin  | U | On board                | Functions
// ----+------+---+-------------------------+----------------------------------------------------
//  1  | 3V3  |   |                         |
//  2  | 3V3  |   |                         |
//  3  | 3V3  |   |                         |
//  4  | 3V3  |   |                         |
//  5  | BT0  |   | BOOT0 jumper            |
//  6  | BT1  |   | BOOT1 jumper            | PB2/BOOT1
//  7  | GND  |   |                         |
//  8  | GND  |   |                         |
//  9  | GND  |   |                         |
// 10  | GND  |   |                         |
// 11  | PE1  | * |                         | -
// 12  | PE0  | * |                         | TIM4_ETR
// 13  | PB9  | * |                         | TIM4_CH4, TIM11_CH1, I2C1_SDA, SPI2_NSS, CAN1_TX, SDIO_D5
// 14  | PB8  | * | nRF24 IRQ               | TIM4_CH3, TIM10_CH1, I2C1_SCL, CAN1_RX, SDIO_D4
// 15  | PB7  | * | nRF24 CSN               | TIM4_CH2, I2C1_SDA, USART1_RX
// 16  | PB6  | * | nRF24 CE                | TIM4_CH1, I2C1_SCL, USART1_TX, CAN2_TX
// 17  | PB5  |   | W25Q16 DI, nRF24 MOSI   | TIM3_CH2, I2C1_SMBA, SPI1_MOSI, SPI3_MOSI, CAN2_RX
// 18  | PB3  |   | W25Q16 CLK, nRF24 SCK,  | JTDO/SWO, TIM2_CH2, SPI1_SCK, SPI3_SCK
//     |      |   | JTAG TDO/SWO            |
// 19  | PD7  |   | J1 FSMC NE1             | USART2_CK
// 20  | PD6  | * |                         | USART2_RX
// 21  | PD5  | * | J1 FSMC NWE             | USART2_TX
// 22  | PD4  |   | J1 FSMC NOE             | USART2_RTS
// 23  | PD3  |   |                         | USART2_CTS
// 24  | PD2  |   | microSD CMD             | TIM3_ETR, UART5_RX, SDIO_CMD
// 25  | PD1  |   | J1 FSMC D3              | CAN1_TX
// 26  | PD0  |   | J1 FSMC D2              | CAN1_RX
// 27  | PC12 |   | microSD CLK             | SPI3_MOSI, USART3_CK, UART5_TX, SDIO_CK
// 28  | PC11 |   | microSD DAT3            | SPI3_MISO, USART3_RX, UART4_RX, SDIO_D3
// 29  | PC10 |   | microSD DAT2            | SPI3_SCK, USART3_TX, UART4_TX, SDIO_D2
// 30  | PA15 |   | JTAG TDI                | JTDI, TIM2_CH1_ETR, SPI1_NSS, SPI3_NSS
// 31  | PA12 | * | USB D+ (R21 1.5k to 3V3)| TIM1_ETR, USART1_RTS, CAN1_TX, OTG_FS_DP
// 32  | PA11 | * | USB D-                  | TIM1_CH4, USART1_CTS, CAN1_RX, OTG_FS_DM
// 33  | PA10 | * | J6 RX                   | TIM1_CH3, USART1_RX, OTG_FS_ID
// 34  | PA9  | * | J6 TX                   | TIM1_CH2, I2C3_SMBA, USART1_TX, OTG_FS_VBUS
// 35  | PA8  | * |                         | MCO1, TIM1_CH1, I2C3_SCL, USART1_CK, OTG_FS_SOF
// 36  | PC9  | * | microSD DAT1            | MCO2, TIM3_CH4, TIM8_CH4, I2C3_SDA, SDIO_D1
// 37  | PC8  |   | microSD DAT0            | TIM3_CH3, TIM8_CH3, USART6_CK, SDIO_D0
// 38  | PC7  |   |                         | TIM3_CH2, TIM8_CH2, USART6_RX, SDIO_D7
// 39  | PC6  | * |                         | TIM3_CH1, TIM8_CH1, USART6_TX, SDIO_D6
// 40  | PD15 |   | J1 FSMC D1              | TIM4_CH4
// 41  | PD14 |   | J1 FSMC D0              | TIM4_CH3
// 42  | PD13 |   | J1 FSMC A18             | TIM4_CH2
// 43  | PD12 | * |                         | TIM4_CH1, USART3_RTS
// 44  | PD11 |   |                         | USART3_CTS
// 45  | PD10 |   | J1 FSMC D15             | USART3_CK
// 46  | PD9  |   | J1 FSMC D14             | USART3_RX
// 47  | PD8  |   | J1 FSMC D13             | USART3_TX
// 48  | PB15 |   | J1 touch MOSI           | TIM1_CH3N, TIM8_CH3N, TIM12_CH2, SPI2_MOSI, RTC_REFIN
// ----+------+---+-------------------------+----------------------------------------------------
//
// Not on the headers: PA13 SWDIO, PA14 SWCLK, PB4 (W25Q16 DO, nRF24 MISO, JTAG TRST)
// ****************************************************************************


#endif // CORE_H

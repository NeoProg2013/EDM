#include "edm-debug.h"
#include "SEGGER_RTT.h"

static constexpr uint32_t g_scope_channel = 1; // RTT up channel reserved for J-Scope
static uint8_t g_scope_buffer[4096]; // Storage in bytes for the J-Scope up channel, valid for the full run



/// ***************************************************************************
/// @brief Initialize RTT logging and start the J-Scope time base
/// @note Call once after the system clock setup enables the TIM5 clock
/// @thread main
/// ***************************************************************************
void debug_init() {
    SEGGER_RTT_Init();
    SEGGER_RTT_ConfigUpBuffer(g_scope_channel, "JScope_t4u2", g_scope_buffer, std::size(g_scope_buffer), SEGGER_RTT_MODE_NO_BLOCK_SKIP);

    // Run TIM5 at 1 MHz from the 84 MHz timer clock
    __HAL_RCC_TIM5_CLK_ENABLE();
    TIM5->CR1 = 0;
    TIM5->PSC = 83;
    TIM5->ARR = 0xFFFFFFFFU;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->SR  = 0;
    TIM5->CR1 = TIM_CR1_CEN;
}

/// ***************************************************************************
/// @brief Write a line to the RTT terminal
/// @param text: non-null, null-terminated text with CRLF, valid for the call
/// @note Drop the line if it does not fit the terminal buffer
/// @thread main
/// ***************************************************************************
void debug_log(const char* text) {
    SEGGER_RTT_WriteString(0, text);
}

/// ***************************************************************************
/// @brief Write a formatted line to the RTT terminal without adding CRLF
/// @param format: non-null, null-terminated SEGGER RTT printf format with CRLF, valid for the call
/// @param ...: arguments required by the format string
/// @note Use only RTT conversions: `%c`, `%d`, `%u`, `%x`, `%X`, `%s`, `%p`, and `%%`
/// @thread main
/// ***************************************************************************
void debug_logf(const char* format, ...) {
    va_list args;
    va_start(args, format);
    SEGGER_RTT_vprintf(0, format, &args);
    va_end(args);
}

/// ***************************************************************************
/// @brief Send a J-Scope sample with a microsecond timestamp that wraps at 32 bits
/// @param sample: unsigned 16-bit sample in caller-defined units
/// @note Drop the complete sample if the RTT buffer is full
/// @thread isr
/// ***************************************************************************
void debug_scope_write(uint16_t sample) {
    const uint32_t time_us = TIM5->CNT;

    // Serialize t4 and u2 in little-endian byte order
    const uint8_t packet[6] {
        scast<uint8_t>(time_us),
        scast<uint8_t>(time_us >> 8),
        scast<uint8_t>(time_us >> 16),
        scast<uint8_t>(time_us >> 24),
        scast<uint8_t>(sample),
        scast<uint8_t>(sample >> 8),
    };
    SEGGER_RTT_WriteNoLock(g_scope_channel, packet, std::size(packet));
}

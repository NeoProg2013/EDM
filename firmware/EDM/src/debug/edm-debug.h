#pragma once

// Keep this header distinct from libstdc++'s <debug/debug.h>

#include "core.h"

/// ***************************************************************************
/// @brief Initialize RTT logging and start the J-Scope time base
/// @note Call once after the system clock setup enables the TIM5 clock
/// @thread main
/// ***************************************************************************
void debug_init();

/// ***************************************************************************
/// @brief Write a line to the RTT terminal as supplied
/// @param text: non-null, null-terminated text with CRLF, valid for the call
/// @note Drop the line if it does not fit the terminal buffer
/// @thread main
/// ***************************************************************************
void debug_log(const char* text);

/// ***************************************************************************
/// @brief Write a formatted line to the RTT terminal without adding CRLF
/// @param format: non-null, null-terminated SEGGER RTT printf format with CRLF, valid for the call
/// @param ...: arguments required by the format string
/// @note Use only RTT conversions: `%c`, `%d`, `%u`, `%x`, `%X`, `%s`, `%p`, and `%%`
/// @note GCC format checking does not verify RTT compatibility
/// @thread main
/// ***************************************************************************
__attribute__((format(printf, 1, 2)))
void debug_logf(const char* format, ...);

/// ***************************************************************************
/// @brief Send a J-Scope sample with a microsecond timestamp that wraps at 32 bits
/// @param value: unsigned 16-bit sample in caller-defined units
/// @note Call after debug_init(), only from ISRs at the same preemption priority
/// @note Drop the complete sample if the RTT buffer is full
/// @thread isr
/// ***************************************************************************
void debug_scope_write(uint16_t value);

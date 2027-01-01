#pragma once
#include "core.h"
#include "commands.h"

struct reprap_input_t {
    bool    is_idle             { };    // command queue is empty and motion is done (M400)
    bool    is_halted           { };    // machine halt state set by the main loop
    float   x_mm                { };    // actual position (M114)
    float   y_mm                { };
    int32_t x_steps             { };
    int32_t y_steps             { };
};

/// ***************************************************************************
/// @brief  Initialize RepRap host protocol and send "start" to the host
/// ***************************************************************************
void reprap_init();

/// ***************************************************************************
/// @brief  Get the last error that caused a host emergency stop
/// @return Complete error line with static storage duration, or nullptr if no such error occurred
/// ***************************************************************************
const char* reprap_get_last_error();

/// ***************************************************************************
/// @brief  Add a machine halt message to the host reply without waiting for TX
/// @param  message: non-null error line with a trailing newline; must fit in the reply buffer
/// @thread main
/// ***************************************************************************
void reprap_report_halt(const char* message);

/// ***************************************************************************
/// @brief  Process host link: send replies, receive and handle one line
/// @param  input: machine state for halt checks, M114 and M400
/// @return command waiting for the queue (CMD_NONE if nothing). The same
///         command is returned until reprap_ack() is called
/// ***************************************************************************
cmd_t reprap_process(const reprap_input_t& input);

/// ***************************************************************************
/// @brief  Confirm that the returned command is accepted and send "ok"
/// ***************************************************************************
void reprap_ack();

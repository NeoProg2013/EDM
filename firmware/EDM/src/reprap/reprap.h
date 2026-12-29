#ifndef REPRAP_H
#define REPRAP_H
#include "core.h"
#include "commands.h"

struct reprap_input_t {
    bool    is_idle             { };    // command queue is empty and motion is done (M400)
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
/// @brief  Return whether the host link is halted
/// @return True if a host halt is latched
/// ***************************************************************************
bool reprap_is_halted();

/// ***************************************************************************
/// @brief  Process host link: send replies, receive and handle one line
/// @param  input: machine state for M114/M400
/// @return command waiting for the queue (CMD_NONE if nothing). The same
///         command is returned until reprap_ack() is called
/// ***************************************************************************
cmd_t reprap_process(const reprap_input_t& input);

/// ***************************************************************************
/// @brief  Confirm that the returned command is accepted and send "ok"
/// ***************************************************************************
void reprap_ack();

#endif // REPRAP_H

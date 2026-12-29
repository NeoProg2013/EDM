#ifndef GUI_H
#define GUI_H
#include "core.h"
#include "gui-data.h"

/// ***************************************************************************
/// @brief  Initialize the keyboard and display and set the default text style
/// ***************************************************************************
void gui_init();

/// ***************************************************************************
/// @brief  Draw one display update or process keyboard input
/// @param  input: current machine values for the status page
/// @return GUI command, or CMD_NONE if no action was requested
/// ***************************************************************************
gui_output_t gui_process(const gui_input_t& input);

#endif // GUI_H
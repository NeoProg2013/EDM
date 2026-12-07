#ifndef GUI_H
#define GUI_H
#include "core.h"
#include "gui-data.h"

void gui_init();
gui_output_t gui_process(const gui_input_t& input);

#endif // GUI_H
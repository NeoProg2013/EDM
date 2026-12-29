#ifndef KEYBOARD_H
#define KEYBOARD_H
#include "core.h"

struct keyboard_state_t {
    bool btn_start_stop { };
    bool btn_left       { };
    bool btn_down       { };
    bool btn_center     { };
    bool btn_right      { };
    bool btn_up         { };
};

/// ***************************************************************************
/// @brief  Configure the active-low keyboard inputs with pull-ups
/// ***************************************************************************
void keyboard_init();

/// ***************************************************************************
/// @brief  Poll all buttons and apply the debounce interval
/// @return Debounced button states, with true for a pressed button
/// ***************************************************************************
keyboard_state_t keyboard_process();

#endif // KEYBOARD_H
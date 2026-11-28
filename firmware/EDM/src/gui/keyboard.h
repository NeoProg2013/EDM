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

void keyboard_init();
keyboard_state_t keyboard_process();

#endif // KEYBOARD_H
#ifndef GUI_DATA_H
#define GUI_DATA_H
#include "core.h"
#include "commands.h"

struct gui_input_t {
    bool erosion_status     { };
    bool pump_status        { };
    bool motion_state       { };
    uint16_t arc_counter    { };
    uint16_t tension_g      { };
    uint16_t feeder_us      { };
    uint16_t brake_us       { };
    uint16_t t1             { };
    uint16_t t0             { };
    float x                 { };    // mm
    float y                 { };    // mm
};

struct gui_output_t {
    cmd_t cmd               { };
};

#endif // GUI_DATA_H

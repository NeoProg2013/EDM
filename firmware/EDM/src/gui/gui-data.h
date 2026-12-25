#ifndef GUI_DATA_H
#define GUI_DATA_H
#include "core.h"
#include "commands.h"

struct gui_input_t {
    enum state_t : uint8_t {
        STATE_IDLE,
        STATE_RUN,
        STATE_PAUSE,
        STATE_HALTED,
    };

    state_t state           { STATE_IDLE };
    bool pump_status        { };
    bool wire_supply_status { };
    bool wire_takeup_status { };
    bool motion_state       { };
    uint16_t arc_counter    { };
    uint16_t tension_g      { };
    uint16_t t1             { };
    uint16_t t0             { };
     int16_t x              { }; // mm
     int16_t y              { }; // mm
};

struct gui_output_t {
    cmd_t cmd               { };
};

#endif // GUI_DATA_H

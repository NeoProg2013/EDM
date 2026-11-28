#ifndef GUI_DATA_H
#define GUI_DATA_H
#include "core.h"

struct gui_input_t {
    bool erosion_status     { };
    bool motion_state       { };
    uint16_t freq_hz        { };
    uint16_t arc_counter    { };
    uint16_t tension_g      { };
    uint16_t feeder_us      { };
    uint16_t brake_us       { };
    uint16_t t1             { };
    uint16_t t0             { };
     int32_t x              { };
     int32_t y              { };
};

struct gui_output_t {
    enum {
        CMD_NONE,
        CMD_TOOGLE_EROSION,
        CMD_INC_T0,
        CMD_DEC_T0,
        CMD_INC_T1,
        CMD_DEC_T1,
        CMD_MOVE_UP,
        CMD_MOVE_DOWN,
        CMD_MOVE_LEFT,
        CMD_MOVE_RIGHT
    };
    uint8_t  cmd            { };
};

#endif // GUI_DATA_H
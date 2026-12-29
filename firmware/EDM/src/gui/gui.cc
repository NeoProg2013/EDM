#include "gui.h"
#include "ILI9225.h"
#include "keyboard.h"

#define MAIN_MENU_ITEM_EDM_STATUS        (0)

enum {
    EDM_PARAMETERS_ITEM_PUMP         = 0,
    EDM_PARAMETERS_ITEM_WIRE_SUPPLY  = 1,
    EDM_PARAMETERS_ITEM_WIRE_TAKEUP  = 2,
    EDM_PARAMETERS_ITEM_X            = 3,
    EDM_PARAMETERS_ITEM_Y            = 4,
    EDM_PARAMETERS_ITEM_T1           = 5,
    EDM_PARAMETERS_ITEM_T0           = 6,

    EDM_PARAMETERS_ITEM_BEGIN        = EDM_PARAMETERS_ITEM_PUMP,
    EDM_PARAMETERS_ITEM_END          = EDM_PARAMETERS_ITEM_T0
};


// UI pages
enum ui_page_t {
    PAGE_EDM_STATUS,
    PAGE_MENU,
};
static ui_page_t g_page = PAGE_EDM_STATUS;
static int8_t g_menu_item_idx = 0;
static bool g_need_page_init = true;



/// ***************************************************************************
/// @brief  Draw part of the EDM status page
/// @param  data: current machine values to display
/// ***************************************************************************
static void draw_page_edm_status(const gui_input_t& data) {
    static uint32_t s_call_counter = 0;
    static char itoa_buffer[16];

    ++s_call_counter;

    // Draw static text
    if (s_call_counter == 1) {
        if (g_need_page_init) {
            ili9225_draw_string(5, 6, ILI9225_COLOR_GREEN, "STATUS");
            ili9225_draw_hline(0, 20, 176, ILI9225_COLOR_WHITE);

            int y = 30;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "     STATE:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "      PUMP:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "  W SUPPLY:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "  W TAKEUP:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "         X:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "         Y:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "        T1:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "        T0:"); y += 13;
            y += 13;
            y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, "   Arc cnt:"); y += 13;
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE, " Tens. (g):"); y += 13;

            g_menu_item_idx = EDM_PARAMETERS_ITEM_PUMP;
        }
        return;
    }

    int y = 30;

    // Machine state
    if (s_call_counter == 2) {
        static gui_input_t::state_t s_last_state = gui_input_t::STATE_IDLE;
        if (g_need_page_init || s_last_state != data.state) {
            if (data.state == gui_input_t::STATE_HALTED) {
                ili9225_draw_string(90, y, ILI9225_COLOR_RED, "HALTED", 6);
            } else if (data.state == gui_input_t::STATE_PAUSE) {
                ili9225_draw_string(90, y, ILI9225_COLOR_YELLOW, "PAUSE", 6);
            } else if (data.state == gui_input_t::STATE_RUN) {
                ili9225_draw_string(90, y, ILI9225_COLOR_GREEN, "RUN", 6);
            } else {
                ili9225_draw_string(90, y, ILI9225_COLOR_WHITE, "IDLE", 6);
            }
            s_last_state = data.state;
        }
        return;
    }
    y += 13;

    // PUMP
    if (s_call_counter == 3) {
        static int8_t s_last_menu_idx = 0;
        if (g_need_page_init || s_last_menu_idx != g_menu_item_idx) {
            ili9225_draw_string(5, y, (g_menu_item_idx == EDM_PARAMETERS_ITEM_PUMP) ? ILI9225_COLOR_CYAN : ILI9225_COLOR_WHITE, 
                                      (g_menu_item_idx == EDM_PARAMETERS_ITEM_PUMP) ? "->    PUMP:" : "      PUMP:");
            s_last_menu_idx = g_menu_item_idx;
        }

        static bool s_last_v = false;
        if (g_need_page_init || s_last_v != data.pump_status) {
            ili9225_draw_string(90, y, data.pump_status ? ILI9225_COLOR_GREEN : ILI9225_COLOR_RED, data.pump_status ? "ON" : "OFF", 3);
            s_last_v = data.pump_status;
        }
        return;
    }
    y += 13;

    // Wire supply
    if (s_call_counter == 4) {
        static int8_t s_last_menu_idx = 0;
        if (g_need_page_init || s_last_menu_idx != g_menu_item_idx) {
            ili9225_draw_string(5, y, (g_menu_item_idx == EDM_PARAMETERS_ITEM_WIRE_SUPPLY) ? ILI9225_COLOR_CYAN : ILI9225_COLOR_WHITE, 
                                      (g_menu_item_idx == EDM_PARAMETERS_ITEM_WIRE_SUPPLY) ? "->W SUPPLY:" : "  W SUPPLY:");
            s_last_menu_idx = g_menu_item_idx;
        }

        static bool s_last_v = false;
        if (g_need_page_init || s_last_v != data.wire_supply_status) {
            ili9225_draw_string(90, y, data.wire_supply_status ? ILI9225_COLOR_GREEN : ILI9225_COLOR_RED, data.wire_supply_status ? "ON" : "OFF", 3);
            s_last_v = data.wire_supply_status;
        }
        return;
    }
    y += 13;

    // Wire take-up
    if (s_call_counter == 5) {
        static int8_t s_last_menu_idx = 0;
        if (g_need_page_init || s_last_menu_idx != g_menu_item_idx) {
            ili9225_draw_string(5, y, (g_menu_item_idx == EDM_PARAMETERS_ITEM_WIRE_TAKEUP) ? ILI9225_COLOR_CYAN : ILI9225_COLOR_WHITE, 
                                      (g_menu_item_idx == EDM_PARAMETERS_ITEM_WIRE_TAKEUP) ? "->W TAKEUP:" : "  W TAKEUP:");
            s_last_menu_idx = g_menu_item_idx;
        }

        static bool s_last_v = false;
        if (g_need_page_init || s_last_v != data.wire_takeup_status) {
            ili9225_draw_string(90, y, data.wire_takeup_status ? ILI9225_COLOR_GREEN : ILI9225_COLOR_RED, data.wire_takeup_status ? "ON" : "OFF", 3);
            s_last_v = data.wire_takeup_status;
        }
        return;
    }
    y += 13;

    // X
    if (s_call_counter == 6) {
        static int8_t s_last_menu_idx = 0;
        if (g_need_page_init || s_last_menu_idx != g_menu_item_idx) {
            ili9225_draw_string(5, y, (g_menu_item_idx == EDM_PARAMETERS_ITEM_X) ? ILI9225_COLOR_CYAN : ILI9225_COLOR_WHITE, 
                                      (g_menu_item_idx == EDM_PARAMETERS_ITEM_X) ? "->       X:" : "         X:");
            s_last_menu_idx = g_menu_item_idx;
        }
        
        static int32_t s_last_v = 0;
        if (g_need_page_init || s_last_v != data.x) {
            ili9225_draw_string(90, y, ILI9225_COLOR_YELLOW, itoa(data.x, itoa_buffer, 10), 10);
            s_last_v = data.x;
        }
        return;
    }
    y += 13;

    // Y
    if (s_call_counter == 7) {
        static int8_t s_last_menu_idx = 0;
        if (g_need_page_init || s_last_menu_idx != g_menu_item_idx) {
            ili9225_draw_string(5, y, (g_menu_item_idx == EDM_PARAMETERS_ITEM_Y) ? ILI9225_COLOR_CYAN : ILI9225_COLOR_WHITE, 
                                      (g_menu_item_idx == EDM_PARAMETERS_ITEM_Y) ? "->       Y:" : "         Y:");
            s_last_menu_idx = g_menu_item_idx;
        }

        static int32_t s_last_v = 0;
        if (g_need_page_init || s_last_v != data.y) {
            ili9225_draw_string(90, y, ILI9225_COLOR_YELLOW, itoa(data.y, itoa_buffer, 10), 10);
            s_last_v = data.y;
        }
        return;
    }
    y += 13;

    // T1
    if (s_call_counter == 8) {
        static int8_t s_last_menu_idx = 0;
        if (g_need_page_init || s_last_menu_idx != g_menu_item_idx) {
            ili9225_draw_string(5, y, (g_menu_item_idx == EDM_PARAMETERS_ITEM_T1) ? ILI9225_COLOR_CYAN : ILI9225_COLOR_WHITE, 
                                      (g_menu_item_idx == EDM_PARAMETERS_ITEM_T1) ? "->      T1:" : "        T1:");
            s_last_menu_idx = g_menu_item_idx;
        }
    
        static uint16_t s_last_v = 0;
        if (g_need_page_init || s_last_v != data.t1) {
            ili9225_draw_string(90, y, ILI9225_COLOR_YELLOW, itoa(data.t1, itoa_buffer, 10), 5);
            s_last_v = data.t1;
        }
        return;
    }
    y += 13;

    // T0
    if (s_call_counter == 9) {
        static int8_t s_last_menu_idx = 0;
        if (g_need_page_init || s_last_menu_idx != g_menu_item_idx) {
            ili9225_draw_string(5, y, (g_menu_item_idx == EDM_PARAMETERS_ITEM_T0) ? ILI9225_COLOR_CYAN : ILI9225_COLOR_WHITE, 
                                      (g_menu_item_idx == EDM_PARAMETERS_ITEM_T0) ? "->      T0:" : "        T0:");
            s_last_menu_idx = g_menu_item_idx;
        }
        
        static uint16_t s_last_v = 0;
        if (g_need_page_init || s_last_v != data.t0) {
            ili9225_draw_string(90, y, ILI9225_COLOR_YELLOW, itoa(data.t0, itoa_buffer, 10), 5);
            s_last_v = data.t0;
        }
        return;
    }
    y += 13;

    //
    // DEBUG
    y += 13;
    y += 13;

    // Arc counter
    if (s_call_counter == 10) {
        static uint16_t s_last_v = 0;
        if (g_need_page_init || s_last_v != data.arc_counter) {
            ili9225_draw_string(90, y, ILI9225_COLOR_YELLOW, itoa(data.arc_counter, itoa_buffer, 10), 5);
            s_last_v = data.arc_counter;
        }
        return;
    }
    y += 13;

    // Tension (g)
    if (s_call_counter == 11) {
        static uint16_t s_last_v = 0;
        if (g_need_page_init || s_last_v != data.tension_g) {
            ili9225_draw_string(90, y, ILI9225_COLOR_YELLOW, itoa(data.tension_g, itoa_buffer, 10), 5);
            s_last_v = data.tension_g;
        }

        g_need_page_init = false;
        return;
    }
    y += 13;

    s_call_counter = 0;
}

/// ***************************************************************************
/// @brief  Draw part of the main menu and show the current selection
/// ***************************************************************************
static void draw_page_menu() {
    static uint32_t s_call_counter = 0;
    ++s_call_counter;

    // Header
    if (s_call_counter == 1) {
        ili9225_draw_string(5, 6, ILI9225_COLOR_GREEN, "MAIN MENU", 5);
        ili9225_draw_hline(0, 20, 176, ILI9225_COLOR_WHITE);
        return;
    }
    int y = 40;

    if (s_call_counter == 2) {
        if (g_menu_item_idx == MAIN_MENU_ITEM_EDM_STATUS) {
            ili9225_draw_string(5, y, ILI9225_COLOR_YELLOW, "-> EDM STATUS");
        } else {
            ili9225_draw_string(5, y, ILI9225_COLOR_WHITE,  "   EDM STATUS");
        }
        return;
    }
    y += 13;

    s_call_counter = 0;
}

/// ***************************************************************************
/// @brief  Clear the display and select a page for the next draw
/// @param  new_page: page to select
/// ***************************************************************************
static void switch_page(ui_page_t new_page) {
    ili9225_clear();
    g_page = new_page;
    g_menu_item_idx = 0;
    g_need_page_init = true;
}



/// ***************************************************************************
/// @brief  Initialize the keyboard and display and set the default text style
/// ***************************************************************************
void gui_init() {
    keyboard_init();

    ili9225_init();
    ili9225_clear();
    ili9225_set_font(ili9225_font_terminal6x8);
    ili9225_set_bg_color(ILI9225_COLOR_BLACK);
}

/// ***************************************************************************
/// @brief  Draw one display update or process keyboard input
/// @param  input: current machine values for the status page
/// @return GUI command, or CMD_NONE if no action was requested
/// ***************************************************************************
gui_output_t gui_process(const gui_input_t& input) {
    gui_output_t output = {};

    //
    // Display update
    static uint32_t s_last_update_time_ms = HAL_GetTick();
    if (HAL_GetTick() - s_last_update_time_ms > 50) {
        s_last_update_time_ms = HAL_GetTick();

        if (g_page == ui_page_t::PAGE_EDM_STATUS) {
            draw_page_edm_status(input);
        } else if (g_page == ui_page_t::PAGE_MENU) {
            draw_page_menu();
        }
        return output;
    }
    

    //
    // Keyboard
    static bool is_buttons_release = false;
    keyboard_state_t keyboard_state = keyboard_process();

    //
    // GUI process
    if (g_page == ui_page_t::PAGE_EDM_STATUS) {
        if (is_buttons_release) {
            if (keyboard_state.btn_start_stop) {
                output.cmd.id = cmd_t::CMD_PAUSE_TOGGLE;
            } 
            else if (keyboard_state.btn_center) {
                switch_page(ui_page_t::PAGE_MENU);
            } 
            else if (keyboard_state.btn_down) {
                g_menu_item_idx++;
                if (g_menu_item_idx > EDM_PARAMETERS_ITEM_END) {
                    g_menu_item_idx = EDM_PARAMETERS_ITEM_BEGIN;
                }
            } 
            else if (keyboard_state.btn_up) {
                g_menu_item_idx--;
                if (g_menu_item_idx < EDM_PARAMETERS_ITEM_BEGIN) {
                    g_menu_item_idx = EDM_PARAMETERS_ITEM_END;
                }
            }
            else if (keyboard_state.btn_left || keyboard_state.btn_right) {
                switch (g_menu_item_idx) {
                case EDM_PARAMETERS_ITEM_PUMP:
                    output.cmd.id = (keyboard_state.btn_left) ? cmd_t::CMD_PUMP_OFF : cmd_t::CMD_PUMP_ON;
                    break;
                case EDM_PARAMETERS_ITEM_WIRE_SUPPLY:
                    output.cmd.id = (keyboard_state.btn_left) ? cmd_t::CMD_WIRE_SUPPLY_OFF : cmd_t::CMD_WIRE_SUPPLY_ON;
                    break;
                case EDM_PARAMETERS_ITEM_WIRE_TAKEUP:
                    output.cmd.id = (keyboard_state.btn_left) ? cmd_t::CMD_WIRE_TAKEUP_OFF : cmd_t::CMD_WIRE_TAKEUP_ON;
                    break;
                case EDM_PARAMETERS_ITEM_T0: 
                    output.cmd.id   = cmd_t::CMD_T0_ADJUST;
                    output.cmd.data = cmd_t::adjust_t{ .delta = (keyboard_state.btn_left) ? -10 : +10 };
                    break;
                case EDM_PARAMETERS_ITEM_T1: 
                    output.cmd.id   = cmd_t::CMD_T1_ADJUST;
                    output.cmd.data = cmd_t::adjust_t{ .delta = (keyboard_state.btn_left) ? -1 : +1 };
                    break;
                }
            }
        }

        // Hold supported
        if (keyboard_state.btn_left || keyboard_state.btn_right) {
            switch (g_menu_item_idx) {
            case EDM_PARAMETERS_ITEM_X:
                output.cmd.id   = cmd_t::CMD_MOVE;
                output.cmd.data = cmd_t::xy_t{ .x = (keyboard_state.btn_left) ? -10.0f : +10.0f, .is_relative = true };
                break;
            case EDM_PARAMETERS_ITEM_Y:
                output.cmd.id   = cmd_t::CMD_MOVE;
                output.cmd.data = cmd_t::xy_t{ .y = (keyboard_state.btn_left) ? -10.0f : +10.0f, .is_relative = true };
                break;
            }
        }
    } else if (g_page == ui_page_t::PAGE_MENU) {
        if (is_buttons_release) {
            if (keyboard_state.btn_down) {
                g_menu_item_idx++;
                if (g_menu_item_idx > 1) {
                    g_menu_item_idx = 0;
                }
            } else if (keyboard_state.btn_up) {
                g_menu_item_idx--;
                if (g_menu_item_idx < 0) {
                    g_menu_item_idx = 1;
                }
            } else if (keyboard_state.btn_center) {
                if (g_menu_item_idx == MAIN_MENU_ITEM_EDM_STATUS) {
                    switch_page(ui_page_t::PAGE_EDM_STATUS);
                }
            }
        }
    }

    // All buttons released?
    is_buttons_release = (!keyboard_state.btn_start_stop && !keyboard_state.btn_left && !keyboard_state.btn_down && 
                          !keyboard_state.btn_center && !keyboard_state.btn_right && !keyboard_state.btn_up);

    return output;
}

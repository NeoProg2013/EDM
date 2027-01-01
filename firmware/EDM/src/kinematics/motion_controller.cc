#include "core.h"
#include "motion_controller.h"

/// ***************************************************************************
/// @brief  Create motion controller object with internal axis and pin mapping
/// ***************************************************************************
motion_controller_t::motion_controller_t() :
    m_x_axis({GPIOA, GPIO_PIN_8}, {GPIOA, GPIO_PIN_12}, {GPIOA, GPIO_PIN_11}, {GPIOE, GPIO_PIN_2 }, {GPIOE, GPIO_PIN_3}, {GPIOE, GPIO_PIN_5}, {GPIOE, GPIO_PIN_4}),
    m_y_axis({GPIOA, GPIO_PIN_8}, {GPIOA, GPIO_PIN_10}, {GPIOA, GPIO_PIN_9 }, {GPIOC, GPIO_PIN_13}, {GPIOE, GPIO_PIN_6}, {GPIOC, GPIO_PIN_1}, {GPIOC, GPIO_PIN_0}) {
        
}

/// ***************************************************************************
/// @brief  Initialize both axes: endstop pins and stepper drivers
/// ***************************************************************************
void motion_controller_t::init() {
    m_x_axis.init();
    m_y_axis.init();
}

/// ***************************************************************************
/// @brief  Service the axes, advance the active move and check the endstops
/// @return CMD_EMERGENCY_STOP while any endstop is open, CMD_NONE otherwise
/// @note   If multiple inputs are open, report the first in X-, X+, Y-, Y+ order.
///         Cancel the move if an axis must step toward an open endstop
/// @thread main
/// ***************************************************************************
cmd_t motion_controller_t::process() {
    m_x_axis.process();
    m_y_axis.process();

    if (!process_move()) {
        abort();
    }

    // Process axis limits
    const char* endstop_error = nullptr;
    if (m_x_axis.is_min_limited()) {
        endstop_error = "Error:Endstop X- triggered. Machine halted. Send M999\n";
    } else if (m_x_axis.is_max_limited()) {
        endstop_error = "Error:Endstop X+ triggered. Machine halted. Send M999\n";
    } else if (m_y_axis.is_min_limited()) {
        endstop_error = "Error:Endstop Y- triggered. Machine halted. Send M999\n";
    } else if (m_y_axis.is_max_limited()) {
        endstop_error = "Error:Endstop Y+ triggered. Machine halted. Send M999\n";
    }
    if (endstop_error) {
        m_last_error = endstop_error;
        return { .id = cmd_t::CMD_EMERGENCY_STOP };
    }
    
    return {};
}

/// ***************************************************************************
/// @brief  Start linear motion to target point. Call only when not busy
/// @param  x_mm: target X coordinate in mm
/// @param  y_mm: target Y coordinate in mm
/// @note   process() cancels the move if an axis must step toward an open endstop
/// ***************************************************************************
void motion_controller_t::start_move(float x_mm, float y_mm) {
    m_target_x_mm = x_mm;
    m_target_y_mm = y_mm;

    int32_t x = mm_to_steps(x_mm);
    int32_t y = mm_to_steps(y_mm);
    m_x_axis.set_target_steps(x);
    m_y_axis.set_target_steps(y);

    // Motion already done?
    if (m_x_axis.is_target_reached() && m_y_axis.is_target_reached()) {
        return;
    }

    // Bresenham's line algorithm
    m_dx  = abs(x - m_x_axis.get_current_steps());
    m_dy  = abs(y - m_y_axis.get_current_steps());
    m_err = 0;

    m_is_busy = true;
}

/// ***************************************************************************
/// @brief  Set current position of all axes. Call only when not busy
/// @param  x_mm: new X position in mm
/// @param  y_mm: new Y position in mm
/// ***************************************************************************
void motion_controller_t::set_position(float x_mm, float y_mm) {
    m_target_x_mm = x_mm;
    m_target_y_mm = y_mm;
    m_x_axis.set_current_steps(mm_to_steps(x_mm));
    m_y_axis.set_current_steps(mm_to_steps(y_mm));
}

/// ***************************************************************************
/// @brief  Stop active motion at current position
/// ***************************************************************************
void motion_controller_t::abort() {
    m_x_axis.set_target_steps(m_x_axis.get_current_steps());
    m_y_axis.set_target_steps(m_y_axis.get_current_steps());
    m_target_x_mm = get_x_mm();
    m_target_y_mm = get_y_mm();
    m_is_busy = false;
}

/// ***************************************************************************
/// @brief  Get the last endstop error without clearing it
/// @return Complete error line in static storage, or nullptr if no error was recorded
/// @thread main
/// ***************************************************************************
const char* motion_controller_t::get_last_error() const {
    return m_last_error;
}



//
// protected API

/// ***************************************************************************
/// @brief  Advance the active move by one Bresenham step when both axes are ready
/// @return False if an axis must step toward an open endstop, true otherwise
/// @thread main
/// ***************************************************************************
bool motion_controller_t::process_move() {
    // No active motion?
    if (!m_is_busy) {
        return true;
    }

    // Current motion done?
    if (m_x_axis.is_target_reached() && m_y_axis.is_target_reached()) {
        m_is_busy = false;
        return true;
    }

    // Motion steps locked?
    if (m_is_locked) {
        return true;
    }

    // We ready do next motion step?
    if (!m_x_axis.is_ready() || !m_y_axis.is_ready()) {
        return true;
    }

    // Bresenham's line algorithm
    if (m_dx >= m_dy) {
        // Main axis = X
        // Every controller tick we try to advance X once.
        // Y is advanced only when accumulated error says so.
        if (!m_x_axis.is_target_reached()) {
            if (!m_x_axis.step()) {
                return false;
            }
            m_err += m_dy;
        }
        if (m_err >= m_dx && !m_y_axis.is_target_reached()) {
            if (!m_y_axis.step()) {
                return false;
            }
            m_err -= m_dx;
        }
    } else {
        // Main axis = Y
        // Every controller tick we try to advance Y once.
        // X is advanced only when accumulated error says so.
        if (!m_y_axis.is_target_reached()) {
            if (!m_y_axis.step()) {
                return false;
            }
            m_err += m_dx;
        }
        if (m_err >= m_dy && !m_x_axis.is_target_reached()) {
            if (!m_x_axis.step()) {
                return false;
            }
            m_err -= m_dy;
        }
    }

    return true;
}

#include "core.h"
#include "motion_controller.h"

/// ***************************************************************************
/// @brief  Create motion controller object with internal axis and pin mapping
/// ***************************************************************************
motion_controller_t::motion_controller_t() :
    m_x_driver(GPIOA, GPIO_PIN_8, GPIOA, GPIO_PIN_12, GPIOA, GPIO_PIN_11),
    m_y_driver(GPIOA, GPIO_PIN_8, GPIOA, GPIO_PIN_10, GPIOA, GPIO_PIN_9),
    m_x_axis(&m_x_driver),
    m_y_axis(&m_y_driver) {
        
}

/// ***************************************************************************
/// @brief  Initialize motion controller and all internal axes/drivers
/// ***************************************************************************
void motion_controller_t::init() {
    m_x_axis.init();
    m_y_axis.init();
}

/// ***************************************************************************
/// @brief  Process active motion and underlying axis drivers
/// ***************************************************************************
void motion_controller_t::process() {
    m_x_axis.process();
    m_y_axis.process();

    // No active motion?
    if (!m_is_busy) {
        return;
    }

    // Current motion done?
    if (m_x_axis.is_target_reached() && m_y_axis.is_target_reached()) {
        m_is_busy = false;
        return;
    }

    // Motion steps locked?
    if (m_is_locked) {
        return;
    }

    // We ready do next motion step?
    if (!m_x_axis.is_ready() || !m_y_axis.is_ready()) {
        return;
    }

    // Bresenham's line algorithm
    if (m_dx >= m_dy) {
        // Main axis = X
        // Every controller tick we try to advance X once.
        // Y is advanced only when accumulated error says so.
        if (!m_x_axis.is_target_reached()) {
            m_x_axis.step();
            m_err += m_dy;
        }
        if (m_err >= m_dx && !m_y_axis.is_target_reached()) {
            m_err -= m_dx;
            m_y_axis.step();
        }
    } else {
        // Main axis = Y
        // Every controller tick we try to advance Y once.
        // X is advanced only when accumulated error says so.
        if (!m_y_axis.is_target_reached()) {
            m_y_axis.step();
            m_err += m_dx;
        }
        if (m_err >= m_dy && !m_x_axis.is_target_reached()) {
            m_x_axis.step();
            m_err -= m_dy;
        }
    }
}

/// ***************************************************************************
/// @brief  Start linear motion to target point. Call only when not busy
/// @param  x_mm: target X coordinate in mm
/// @param  y_mm: target Y coordinate in mm
/// ***************************************************************************
void motion_controller_t::start_move(float x_mm, float y_mm) {
    m_target_x_mm = x_mm;
    m_target_y_mm = y_mm;

    int32_t x = mm_to_steps(x_mm);
    int32_t y = mm_to_steps(y_mm);
    m_x_axis.set_target(x);
    m_y_axis.set_target(y);

    // Motion already done?
    if (m_x_axis.is_target_reached() && m_y_axis.is_target_reached()) {
        return;
    }

    // Bresenham's line algorithm
    m_dx = abs(x - m_x_axis.get_position());
    m_dy = abs(y - m_y_axis.get_position());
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
    m_x_axis.set_position(mm_to_steps(x_mm));
    m_y_axis.set_position(mm_to_steps(y_mm));
}

/// ***************************************************************************
/// @brief  Stop active motion at current position
/// ***************************************************************************
void motion_controller_t::abort() {
    m_x_axis.set_target(m_x_axis.get_position());
    m_y_axis.set_target(m_y_axis.get_position());
    m_target_x_mm = get_x_mm();
    m_target_y_mm = get_y_mm();
    m_is_busy = false;
}


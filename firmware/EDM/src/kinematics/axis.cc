#include "axis.h"

/// ***************************************************************************
/// @brief  Bind the stepper driver pins and the two endstops to the axis
/// @param  en: active-low enable pin of the stepper driver
/// @param  dir: DIR pin of the stepper driver
/// @param  step: STEP pin of the stepper driver
/// @param  min_sig: input pin of the negative endstop
/// @param  min_gnd: open-drain return pin of the negative endstop
/// @param  max_sig: input pin of the positive endstop
/// @param  max_gnd: open-drain return pin of the positive endstop
/// ***************************************************************************
axis_t::axis_t(io_t en, io_t dir, io_t step, io_t min_sig, io_t min_gnd, io_t max_sig, io_t max_gnd) 
    : m_driver(en.port, en.pin, dir.port, dir.pin, step.port, step.pin),
      m_min_endstop(min_sig, min_gnd), 
      m_max_endstop(max_sig, max_gnd) {
        
}

/// ***************************************************************************
/// @brief  Initialize the endstop pins and stepper driver, enable the driver and reset the axis state
/// ***************************************************************************
void axis_t::init() {
    m_min_endstop.init();
    m_max_endstop.init();

    m_driver.init();
    m_driver.set_power_state(true);

    m_current_steps  = 0;
    m_target_steps   = 0;
    m_is_min_limited = false;
    m_is_max_limited = false;
}

/// ***************************************************************************
/// @brief  Service the current STEP pulse and sample both endstops
/// @thread main
/// ***************************************************************************
void axis_t::process() {
    m_driver.process();
    m_is_min_limited = m_min_endstop.is_open();
    m_is_max_limited = m_max_endstop.is_open();
}

/// ***************************************************************************
/// @brief  Set target axis position in steps
/// @param  v: target position in steps
/// ***************************************************************************
void axis_t::set_target_steps(int32_t v) {
    m_target_steps = v;
}

/// ***************************************************************************
/// @brief  Set current and target axis position without motion
/// @param  v: new position in steps
/// ***************************************************************************
void axis_t::set_current_steps(int32_t v) {
    m_current_steps = v;
    m_target_steps  = v;
}

/// ***************************************************************************
/// @brief  Start one step toward the target position
/// @return False if the endstop in the step direction is open and no step starts, true otherwise
/// @note   Call only when is_ready() returns true
/// @thread main
/// ***************************************************************************
bool axis_t::step() {
    ASSERT(is_ready());

    if (is_target_reached()) {
        return true;
    }

    // Do not step toward an open endstop
    const bool is_forward = m_target_steps > m_current_steps;
    if (is_forward ? is_max_limited() : is_min_limited()) {
        return false;
    }

    if (is_forward) {
        m_driver.set_direction(true);
        m_current_steps++;
    } else {
        m_driver.set_direction(false);
        m_current_steps--;
    }

    m_driver.step();
    return true;
}

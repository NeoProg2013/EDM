#pragma once
#include "core.h"
#include "endstop.h"
#include "stepper_driver.h"

class axis_t {
private:
    stepper_driver_t m_driver;
    int32_t m_current_steps             { };
    int32_t m_target_steps              { };

    const endstop_t m_min_endstop;
    const endstop_t m_max_endstop;
    bool            m_is_min_limited    { };
    bool            m_is_max_limited    { };

public:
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
    axis_t(io_t en, io_t dir, io_t step, io_t min_sig, io_t min_gnd, io_t max_sig, io_t max_gnd);

    /// ***************************************************************************
    /// @brief  Initialize the endstop pins and stepper driver, enable the driver and reset the axis state
    /// ***************************************************************************
    void init();

    /// ***************************************************************************
    /// @brief  Service the current STEP pulse and sample both endstops
    /// @thread main
    /// ***************************************************************************
    void process();

    /// ***************************************************************************
    /// @brief  Start one step toward the target position
    /// @return False if the endstop in the step direction is open and no step starts, true otherwise
    /// @note   Call only when is_ready() returns true
    /// @thread main
    /// ***************************************************************************
    bool step();

    /// ***************************************************************************
    /// @brief  Check the endstop samples from the most recent process() call
    /// @return True if the negative (is_min_limited) or positive (is_max_limited) endstop was open
    /// @thread main
    /// ***************************************************************************
    bool is_min_limited() const { return m_is_min_limited; }
    bool is_max_limited() const { return m_is_max_limited; }

    /// ***************************************************************************
    /// @brief  Set the STEP high and low times: 50 us + 50 us (fast) or 2000 us + 2000 us (slow)
    /// ***************************************************************************
    void set_fast_mode() { m_driver.set_timings(50, 50); }
    void set_slow_mode() { m_driver.set_timings(2000, 2000); }

    /// ***************************************************************************
    /// @brief  Set target axis position in steps
    /// @param  v: target position in steps
    /// ***************************************************************************
    void set_target_steps(int32_t v);

    /// ***************************************************************************
    /// @brief  Set current and target axis position without motion
    /// @param  v: new position in steps
    /// ***************************************************************************
    void set_current_steps(int32_t v);

    /// ***************************************************************************
    /// @brief  Get the current or target axis position
    /// @return Position in steps
    /// ***************************************************************************
    int32_t get_current_steps() const { return m_current_steps; }
    int32_t get_target_steps() const  { return m_target_steps;  }

    /// ***************************************************************************
    /// @brief  Check whether axis is ready for the next step
    /// @return true if no step pulse is currently active
    /// ***************************************************************************
    bool is_ready() const { return m_driver.is_step_done(); }

    /// ***************************************************************************
    /// @brief  Check whether the axis has reached its target position
    /// @return true if current position matches the target position
    /// ***************************************************************************
    bool is_target_reached() const { return m_current_steps == m_target_steps; }
};

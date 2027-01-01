#pragma once
#include "core.h"
#include "axis.h"
#include "commands.h"
#include "edm-debug.h"


class motion_controller_t {
protected:
    static constexpr float STEPS_PER_MM = 3200.0f;

    axis_t m_x_axis;
    axis_t m_y_axis;

    bool m_is_locked         { };
    bool m_is_busy           { };

    const char* m_last_error { }; // Last fault, nullptr before the first fault

    // Last commanded position (mm), not rounded to steps
    float m_target_x_mm      { };
    float m_target_y_mm      { };

    // Bresenham
    int32_t m_dx             { };
    int32_t m_dy             { };
    int32_t m_err            { };

public:
    /// ***************************************************************************
    /// @brief  Create motion controller object with internal axis and pin mapping
    /// ***************************************************************************
    motion_controller_t();

    /// ***************************************************************************
    /// @brief  Initialize both axes: endstop pins and stepper drivers
    /// ***************************************************************************
    void init();

    /// ***************************************************************************
    /// @brief  Service the axes, advance the active move and check the endstops
    /// @return CMD_EMERGENCY_STOP while any endstop is open, CMD_NONE otherwise
    /// @note   If multiple inputs are open, report the first in X-, X+, Y-, Y+ order.
    ///         Cancel the move if an axis must step toward an open endstop
    /// @thread main
    /// ***************************************************************************
    cmd_t process();

    /// ***************************************************************************
    /// @brief  Select fast STEP timing for both axes
    /// ***************************************************************************
    void set_fast_mode() { 
        m_x_axis.set_fast_mode();
        m_y_axis.set_fast_mode();
    }

    /// ***************************************************************************
    /// @brief  Select slow STEP timing for both axes
    /// ***************************************************************************
    void set_slow_mode() { 
        m_x_axis.set_slow_mode();
        m_y_axis.set_slow_mode();
    }

    /// ***************************************************************************
    /// @brief  Start linear motion to target point. Call only when not busy
    /// @param  x_mm: target X coordinate in mm
    /// @param  y_mm: target Y coordinate in mm
    /// @note   process() cancels the move if an axis must step toward an open endstop
    /// ***************************************************************************
    void start_move(float x_mm, float y_mm);

    /// ***************************************************************************
    /// @brief  Set current position of all axes. Call only when not busy
    /// @param  x_mm: new X position in mm
    /// @param  y_mm: new Y position in mm
    /// ***************************************************************************
    void set_position(float x_mm, float y_mm);

    /// ***************************************************************************
    /// @brief  Stop active motion at current position
    /// ***************************************************************************
    void abort();

    /// ***************************************************************************
    /// @brief  Prevent the controller from issuing new steps without canceling the move
    /// ***************************************************************************
    void lock() { 
        if (!m_is_locked) {
            debug_log("motion lock\r\n");
        }
        m_is_locked = true;
    }

    /// ***************************************************************************
    /// @brief  Allow the controller to issue steps again
    /// ***************************************************************************
    void unlock() {
        if (m_is_locked) {
            debug_log("motion unlock\r\n");
        }
        m_is_locked = false;
    }

    /// ***************************************************************************
    /// @brief  Check the motion lock
    /// @return True if the controller cannot issue new steps because it is locked
    /// ***************************************************************************
    bool is_locked() const { return m_is_locked; }

    /// ***************************************************************************
    /// @brief  Check whether controller is executing active motion
    /// @return true if active motion is in progress
    /// ***************************************************************************
    bool is_busy() const { return m_is_busy; }

    /// ***************************************************************************
    /// @brief  Get last commanded position in mm (base for relative moves)
    /// @return Last commanded coordinate for the selected axis in mm
    /// ***************************************************************************
    float get_target_x_mm() const { return m_target_x_mm; }
    float get_target_y_mm() const { return m_target_y_mm; }

    /// ***************************************************************************
    /// @brief  Get actual position in mm
    /// @return Current coordinate for the selected axis in mm
    /// ***************************************************************************
    float get_x_mm() const { return steps_to_mm(m_x_axis.get_current_steps()); }
    float get_y_mm() const { return steps_to_mm(m_y_axis.get_current_steps()); }

    /// ***************************************************************************
    /// @brief  Get actual position in steps
    /// @return Current coordinate for the selected axis in steps
    /// ***************************************************************************
    int32_t get_x_steps() const { return m_x_axis.get_current_steps(); }
    int32_t get_y_steps() const { return m_y_axis.get_current_steps(); }

    /// ***************************************************************************
    /// @brief  Get the last endstop error without clearing it
    /// @return Complete error line in static storage, or nullptr if no error was recorded
    /// @thread main
    /// ***************************************************************************
    const char* get_last_error() const;

protected:
    /// ***************************************************************************
    /// @brief  Advance the active move by one Bresenham step when both axes are ready
    /// @return False if an axis must step toward an open endstop, true otherwise
    /// @thread main
    /// ***************************************************************************
    bool process_move();

    /// ***************************************************************************
    /// @brief  Convert mm to steps (rounded to the nearest step)
    /// @param  mm: coordinate in mm that converts to an int32_t step count
    /// @return Coordinate in steps, rounded to the nearest step
    /// ***************************************************************************
    static int32_t mm_to_steps(float mm) { return lroundf(mm * STEPS_PER_MM); }

    /// ***************************************************************************
    /// @brief  Convert steps to mm
    /// @param  steps: coordinate in steps
    /// @return Coordinate in mm
    /// ***************************************************************************
    static float steps_to_mm(int32_t steps) { return scast<float>(steps) / STEPS_PER_MM; }
};

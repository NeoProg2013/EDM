#ifndef COMMANDS_H
#define COMMANDS_H
#include "core.h"

struct cmd_t {
    enum id_t : uint8_t {
        CMD_NONE,
        CMD_EROSION_START,
        CMD_EROSION_STOP,
        CMD_PAUSE_TOGGLE,
        CMD_PUMP_ON,
        CMD_PUMP_OFF,
        CMD_WIRE_SUPPLY_ON,
        CMD_WIRE_SUPPLY_OFF,
        CMD_WIRE_TAKEUP_ON,
        CMD_WIRE_TAKEUP_OFF,
        CMD_T0_ADJUST,
        CMD_T1_ADJUST,
        CMD_MOVE,
        CMD_SET_POSITION,
        CMD_EMERGENCY_STOP,
        CMD_PAUSE,
        CMD_PROGRAM_END,
    };

    struct adjust_t {
        int32_t delta { }; // CMD_T0_ADJUST, CMD_T1_ADJUST
    };

    struct xy_t {
        std::optional<float> x { }; // CMD_MOVE, CMD_SET_POSITION (mm), empty if axis is not present
        std::optional<float> y { }; // CMD_MOVE, CMD_SET_POSITION (mm), empty if axis is not present
        bool is_relative       { }; // CMD_MOVE only: offset from current position
    };

    id_t id                    { };
    std::variant<std::monostate, adjust_t, xy_t> data;

    /// ***************************************************************************
    /// @brief  Get command payload. Wrong payload type is a programmer error
    /// @tparam T: expected payload type
    /// @return Reference to the payload, valid while it remains in this command
    /// ***************************************************************************
    template<typename T>
    const T& get() const {
        const T* payload = std::get_if<T>(&data);
        ASSERT(payload != nullptr);
        return *payload;
    }
};

#endif // COMMANDS_H

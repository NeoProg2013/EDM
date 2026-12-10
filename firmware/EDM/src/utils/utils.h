#ifndef UTILS_H
#define UTILS_H

#include "core.h"

namespace utils {
    /// ***************************************************************************
    /// @brief  Parse signed 32-bit integer from the line head
    /// @param  line: remaining input line, advanced on success
    /// @return parsed value or empty optional on failure
    /// ***************************************************************************
    extern std::optional<int32_t> parse_int32(std::string_view& line);

    /// ***************************************************************************
    /// @brief  Parse unsigned 32-bit integer from the line head
    /// @param  line: remaining input line, advanced on success
    /// @return parsed value or empty optional on failure
    /// ***************************************************************************
    extern std::optional<uint32_t> parse_uint32(std::string_view& line);

    /// ***************************************************************************
    /// @brief  Parse floating-point value from the line head
    /// @param  line: remaining input line, advanced on success
    /// @return parsed value or empty optional on failure
    /// ***************************************************************************
    extern std::optional<float> parse_float(std::string_view& line);

    /// ***************************************************************************
    /// @brief  Skip leading whitespace characters in the input view
    /// @param  line: remaining input line to trim in place
    /// ***************************************************************************
    extern void skip_spaces(std::string_view& line);
}


#endif // UTILS_H

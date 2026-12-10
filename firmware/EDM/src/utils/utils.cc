#include "utils.h"


/// ***************************************************************************
/// @brief  Parse signed 32-bit integer from the line head
/// @param  line: remaining input line, advanced on success
/// @return parsed value or empty optional on failure
/// ***************************************************************************
std::optional<int32_t> utils::parse_int32(std::string_view& v) {
    std::string_view tail = v;
    bool is_negative = false;
    if (!tail.empty()) {
        if (tail.front() == '-') {
            is_negative = true;
            tail.remove_prefix(1);
        }
        else if (tail.front() == '+') {
            tail.remove_prefix(1);
        }
    }

    std::optional<uint32_t> value = parse_uint32(tail);
    if (!value.has_value()) {
        return std::nullopt;
    }

    v = tail;
    int32_t result = static_cast<int32_t>(value.value());
    return is_negative ? -result : result;
}

/// ***************************************************************************
/// @brief  Parse unsigned 32-bit integer from the line head
/// @param  line: remaining input line, advanced on success
/// @return parsed value or empty optional on failure
/// ***************************************************************************
std::optional<uint32_t> utils::parse_uint32(std::string_view& v) {
    if (v.empty() || !isdigit(v.front())) {
        return std::nullopt;
    }

    uint32_t result = 0;
    while (!v.empty() && isdigit(v.front())) {
        // Convert ASCII to digit
        uint32_t digit = static_cast<uint32_t>(v.front() - '0');

        // Append digit place to result
        result = result * 10U + digit;

        v.remove_prefix(1);
    }

    return result;
}

/// ***************************************************************************
/// @brief  Parse floating-point value from the line head
/// @param  line: remaining input line, advanced on success
/// @return parsed value or empty optional on failure
/// ***************************************************************************
std::optional<float> utils::parse_float(std::string_view& line) {
    if (line.empty()) {
        return std::nullopt;
    }

    uint32_t token_length = 0;

    // Skip sign
    if (line[token_length] == '+' || line[token_length] == '-') {
        ++token_length;
        if (token_length >= line.size()) {
            return std::nullopt;
        }
    }

    // Search end of number
    bool has_digit = false;
    bool has_dot = false;

    while (token_length < line.size()) {
        char ch = line[token_length];
        if (isdigit(ch)) {
            has_digit = true;
            ++token_length;
            continue;
        }

        if (ch == '.' && !has_dot) {
            has_dot = true;
            ++token_length;
            continue;
        }

        break;
    }

    if (!has_digit) {
        return std::nullopt;
    }

    // Copy token to local buffer
    char buffer[32] { };
    if (token_length >= std::size(buffer)) {
        return std::nullopt;
    }
    memcpy(buffer, line.data(), token_length);

    // Convert string to float
    char* end_ptr = nullptr;
    float value = strtof(buffer, &end_ptr);
    if (end_ptr == buffer) {
        return std::nullopt;
    }

    // Remove parsed token
    line.remove_prefix(token_length);
    
    return value;
}


/// ***************************************************************************
/// @brief  Skip leading whitespace characters in the input view
/// @param  line: remaining input line to trim in place
/// ***************************************************************************
void utils::skip_spaces(std::string_view& line) {
    while (!line.empty() && isspace(line.front()) != 0) {
        line.remove_prefix(1);
    }
}
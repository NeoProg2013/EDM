#include "reprap.h"
#include "usart2.h"
#include "utils.h"

namespace {
    struct params_t {
        std::optional<float> x { };
        std::optional<float> y { };
        std::optional<float> f { };
        std::optional<int32_t> n { };
    };
}

// One line in flight: the host (Printrun) sends the next line only after "ok"
static char     g_line[96]         = {};
static uint32_t g_line_size        = 0;
static bool     g_is_line_overflow = false;

static char     g_reply[256]       = {};
static uint32_t g_reply_size       = 0;

static cmd_t    g_pending_cmd      = {};        // command waiting for the queue
static bool     g_is_wait_idle     = false;     // M400: "ok" when queue is empty and motion is done
static bool     g_is_relative      = false;     // G90 / G91
static int32_t  g_last_line        = 0;         // last accepted line number

static void send_reply();


/// ***************************************************************************
/// @brief  Append formatted text to the reply buffer
/// @param  format: printf-like format string
/// ***************************************************************************
__attribute__((format(printf, 1, 2)))
static void reply(const char* format, ...) {
    va_list args;
    va_start(args, format);
    int32_t length = vsnprintf(&g_reply[g_reply_size], std::size(g_reply) - g_reply_size, format, args);
    va_end(args);

    // Reply buffer is sized for the longest reply: overflow is a programmer error
    ASSERT(length >= 0 && static_cast<uint32_t>(length) < std::size(g_reply) - g_reply_size);
    g_reply_size += length;

    send_reply();
}

/// ***************************************************************************
/// @brief  Send reply buffer if USART2 TX is free
/// ***************************************************************************
static void send_reply() {
    if (g_reply_size == 0) {
        return;
    }
    if (usart2_is_tx_busy()) {
        return;
    }
    if (usart2_write(reinterpret_cast<const uint8_t*>(g_reply), g_reply_size)) {
        usart2_start_tx();
        g_reply_size = 0;
    }
}

/// ***************************************************************************
/// @brief  Report line error and ask the host to resend the next line
/// @param  error: error description
/// ***************************************************************************
static void request_resend(const char* error) {
    reply("Error:%s, Last Line: %ld\nResend: %ld\nok\n", error, g_last_line, g_last_line + 1);
}

/// ***************************************************************************
/// @brief  Report an unsupported or malformed G-code command
/// @param  line: command without line number, checksum or comment
/// ***************************************************************************
static void reply_unknown(std::string_view line) {
    reply("echo:Unknown command: \"%.*s\"\nok\n", static_cast<int>(line.size()), line.data());
}

/// ***************************************************************************
/// @brief  Format value in mm with 2 decimals without float printf
/// @param  buffer: output buffer
/// @param  size: output buffer size
/// @param  mm: value in mm
/// ***************************************************************************
static void format_mm(char* buffer, uint32_t size, float mm) {
    int32_t hundredths = static_cast<int32_t>(lroundf(mm * 100.0f));
    uint32_t abs_hundredths = static_cast<uint32_t>(hundredths < 0 ? -hundredths : hundredths);
    snprintf(buffer, size, "%s%lu.%02lu", hundredths < 0 ? "-" : "", abs_hundredths / 100, abs_hundredths % 100);
}

/// ***************************************************************************
/// @brief  Set command waiting for the queue
/// @param  id: command id
/// @param  data: command payload
/// ***************************************************************************
static void set_pending(cmd_t::id_t id, const cmd_t::move_t& data) {
    g_pending_cmd.id   = id;
    g_pending_cmd.data = data;
}
static void set_pending(cmd_t::id_t id) {
    g_pending_cmd.id   = id;
    g_pending_cmd.data = std::monostate { };
}

/// ***************************************************************************
/// @brief  Parse allowed G-code parameters
/// @param  tail: remaining line after the command code
/// @param  allowed: allowed parameter letters
/// @param  params: parsed parameters
/// @return false on an unexpected, duplicate or malformed parameter
/// ***************************************************************************
static bool parse_params(std::string_view tail, std::string_view allowed, params_t& params) {
    while (true) {
        utils::skip_spaces(tail);
        if (tail.empty()) {
            return true;
        }

        char word = static_cast<char>(toupper(static_cast<unsigned char>(tail.front())));
        tail.remove_prefix(1);
        if (allowed.find(word) == std::string_view::npos) {
            return false;
        }

        if (word == 'N') {
            std::optional<int32_t> value = utils::parse_int32(tail);
            if (!value.has_value() || params.n.has_value()) {
                return false;
            }
            params.n = value.value();
            continue;
        }

        std::optional<float> value = utils::parse_float(tail);
        if (!value.has_value()) {
            return false;
        }

        std::optional<float>* param = nullptr;
        if (word == 'X') {
            param = &params.x;
        }
        else if (word == 'Y') {
            param = &params.y;
        }
        else if (word == 'F') {
            param = &params.f;
        }
        else {
            ASSERT(false);
            return false;
        }

        if (param->has_value()) {
            return false;
        }
        *param = value.value();
    }
}

/// ***************************************************************************
/// @brief  Validate parameters and handle a G-code command other than M110
/// @param  letter: command letter
/// @param  number: command number
/// @param  tail: remaining line after the command code
/// @param  input: machine state
/// @return false on an unsupported command or invalid parameters
/// ***************************************************************************
static bool process_cmd(char letter, uint32_t number, std::string_view tail, const reprap_input_t& input) {
    utils::skip_spaces(tail);
    if (letter == 'G' && (number == 0 || number == 1)) {
        params_t params;
        if (!parse_params(tail, "XYF", params)) {
            return false;
        }
        set_pending(cmd_t::CMD_MOVE, cmd_t::move_t { .x = params.x, .y = params.y, .is_relative = g_is_relative });
    }
    else if (letter == 'G' && number == 92) {
        params_t params;
        if (!parse_params(tail, "XY", params)) {
            return false;
        }
        if (!params.x.has_value() && !params.y.has_value()) {
            return false;
        }
        set_pending(cmd_t::CMD_SET_POSITION, cmd_t::move_t { .x = params.x, .y = params.y });
    }
    else if (!tail.empty()) { // Remaining commands take no parameters
        return false;
    }
    else if (letter == 'G' && number == 28) {
        reply("ok\n");
    }
    else if (letter == 'G' && number == 90) {
        g_is_relative = false;
        reply("ok\n");
    }
    else if (letter == 'G' && number == 91) {
        g_is_relative = true;
        reply("ok\n");
    }
    else if (letter == 'M' && number == 0) {
        set_pending(cmd_t::CMD_PAUSE);
    }
    else if (letter == 'M' && (number == 2 || number == 30)) {
        set_pending(cmd_t::CMD_PROGRAM_END);
    }
    else if (letter == 'M' && number == 3) {
        set_pending(cmd_t::CMD_EROSION_START);
    }
    else if (letter == 'M' && number == 5) {
        set_pending(cmd_t::CMD_EROSION_STOP);
    }
    else if (letter == 'M' && (number == 7 || number == 8)) {
        set_pending(cmd_t::CMD_PUMP_ON);
    }
    else if (letter == 'M' && number == 9) {
        set_pending(cmd_t::CMD_PUMP_OFF);
    }
    else if (letter == 'M' && number == 105) {
        reply("ok T:0.0 /0.0\n");
    }
    else if (letter == 'M' && number == 112) {
        set_pending(cmd_t::CMD_EMERGENCY_STOP);
    }
    else if (letter == 'M' && number == 114) {
        char x_text[16];
        char y_text[16];
        format_mm(x_text, std::size(x_text), input.x_mm);
        format_mm(y_text, std::size(y_text), input.y_mm);
        reply("X:%s Y:%s Z:0.00 E:0.00 Count X:%ld Y:%ld Z:0\nok\n", x_text, y_text, input.x_steps, input.y_steps);
    }
    else if (letter == 'M' && number == 115) {
        reply("FIRMWARE_NAME:EDM PROTOCOL_VERSION:1.0 MACHINE_TYPE:WireEDM EXTRUDER_COUNT:0\nok\n");
    }
    else if (letter == 'M' && number == 400) {
        g_is_wait_idle = true;
    }
    else {
        return false;
    }
    return true;
}

/// ***************************************************************************
/// @brief  Handle one received line: line number, checksum, comment, command
/// @param  line: received line without line ending
/// @param  input: machine state
/// ***************************************************************************
static void process_line(std::string_view line, const reprap_input_t& input) {
    // Remove comments
    if (line.find(';') != std::string_view::npos) {
        line = line.substr(0, line.find(';'));
    }
    utils::skip_spaces(line);

    // "N<number> <command>*<checksum>"
    std::optional<int32_t> line_number { };
    if (!line.empty() && toupper(line.front()) == 'N') {
        // Parse line number
        std::string_view tail = line.substr(1);
        if (line_number = utils::parse_int32(tail); !line_number.has_value()) {
            request_resend("Line number format");
            return;
        }
        if (line.find('*') == std::string_view::npos) {
            request_resend("No Checksum with line number");
            return;
        }

        // Calc checksum
        uint32_t checksum_pos = static_cast<uint32_t>(line.find('*'));
        uint8_t checksum = 0;
        for (uint32_t i = 0; i < checksum_pos; ++i) {
            checksum ^= static_cast<uint8_t>(line[i]);
        }

        // Check checksum value
        std::string_view checksum_text = line.substr(checksum_pos + 1);
        std::optional<uint32_t> host_checksum = utils::parse_uint32(checksum_text);
        if (!host_checksum.has_value() || host_checksum.value() != checksum) {
            request_resend("checksum mismatch");
            return;
        }

        // Cut gcode command
        uint32_t command_pos = static_cast<uint32_t>(tail.data() - line.data());
        line = line.substr(command_pos, checksum_pos - command_pos);
    }
    else if (line.find('*') != std::string_view::npos) {
        request_resend("No Line Number with checksum");
        return;
    }

    // Read the command code first to recognize M110, which bypasses sequence checking.
    std::string_view tail = line;
    utils::skip_spaces(tail);
    char letter = '\0';
    std::optional<uint32_t> number;
    if (!tail.empty()) {
        letter = static_cast<char>(toupper(static_cast<unsigned char>(tail.front())));
        tail.remove_prefix(1);
        number = utils::parse_uint32(tail);
    }

    // M110: set line number (from N parameter or from line prefix)
    if (letter == 'M' && number.value_or(0) == 110) {
        params_t params;
        if (!parse_params(tail, "N", params)) {
            reply_unknown(line);
            return;
        }
        g_last_line = params.n.value_or(line_number.value_or(0));
        reply("ok\n");
        return;
    }

    // Accept an in-sequence line even if the command itself is invalid.
    if (line_number.has_value()) {
        if (line_number.value() != g_last_line + 1) {
            request_resend("Line Number is not Last Line Number+1");
            return;
        }
        g_last_line = line_number.value();
    }

    if (number.has_value()) {
        if (process_cmd(letter, number.value(), tail, input)) {
            return;
        }
    }
    reply_unknown(line);
}



/// ***************************************************************************
/// @brief  Initialize RepRap host protocol and send "start" to the host
/// ***************************************************************************
void reprap_init() {
    usart2_init();
    
    reply("start\n");
}

/// ***************************************************************************
/// @brief  Process host link: send replies, receive and handle one line
/// @param  input: machine state for M114/M400
/// @return command waiting for the queue (CMD_NONE if nothing). The same
///         command is returned until reprap_ack() is called
/// ***************************************************************************
cmd_t reprap_process(const reprap_input_t& input) {
    // Try send pending reply
    send_reply();
    if (g_reply_size != 0) {
        return {}; // Wait send reply success
    }

    // Wa have any panding command?
    if (g_pending_cmd.id != cmd_t::CMD_NONE) {
        return g_pending_cmd;
    }

    // Wait IDLE state request?
    if (g_is_wait_idle) {
        if (input.is_idle) {
            g_is_wait_idle = false;
            reply("ok\n");
        }
        return {};
    }

    // Receive one line
    uint8_t c = 0;
    while (usart2_read(&c, 1) != 0) {
        // End of line?
        if (c == '\n' || c == '\r') {
            if (g_line_size == 0) {
                continue; // Empty line? WTF!?
            }

            if (g_is_line_overflow) {
                request_resend("Line too long");
            } else {
                process_line(std::string_view(g_line, g_line_size), input);
            }
            g_line_size = 0;
            g_is_line_overflow = false;

            return g_pending_cmd;
        }

        // Put char to line buffer
        if (g_line_size < std::size(g_line)) {
            g_line[g_line_size++] = static_cast<char>(c);
        } else {
            g_is_line_overflow = true;
        }
    }
    return {};
}

/// ***************************************************************************
/// @brief  Confirm that the returned command is accepted and send "ok"
/// ***************************************************************************
void reprap_ack() {
    ASSERT(g_pending_cmd.id != cmd_t::CMD_NONE);

    set_pending(cmd_t::CMD_NONE);
    reply("ok\n");
}

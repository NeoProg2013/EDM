#include "reprap.h"
#include "core.h"
#include "edm-debug.h"
#include "usart2.h"
#include "utils.h"

// One line in flight: the host (Printrun) sends the next line only after "ok"
static char     g_line[96]         = {};
static uint32_t g_line_size        = 0;
static bool     g_is_line_overflow = false;

static char     g_reply[256]       = {};
static uint32_t g_reply_size       = 0;

static cmd_t    g_pending_cmd      = {};        // command waiting for the queue
static bool     g_is_wait_idle     = false;     // M400: "ok" when queue is empty and motion is done
static const char* g_last_error    { };         // Last host emergency stop error line, points to static text or is null
static bool     g_is_relative_mode = false;     // G90 / G91
static int32_t  g_last_line        = 0;         // last accepted line number

using cmd_code_t = std::pair<char, uint32_t>;

struct params_t {
    std::optional<float>    x { }; // X coordinate or relative offset in mm
    std::optional<float>    y { }; // Y coordinate or relative offset in mm
    std::optional<float>    f { }; // Feed rate in mm/min (parsed but ignored)
    std::optional<int32_t>  n { }; // Line number for M110
    std::optional<uint32_t> p { }; // Logical digital output number for M64/M65
};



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
/// @brief  Append formatted text to the reply buffer
/// @param  format: printf-like format string
/// @param  ...: values that match the format specifiers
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
/// @brief  Report line error and ask the host to resend the next line
/// @param  error: error description
/// ***************************************************************************
static void request_resend(const char* error) {
    reply("Error:%s, Last Line: %ld\nResend: %ld\nok\n", error, g_last_line, g_last_line + 1);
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
static void set_pending(cmd_t::id_t id, const cmd_t::xy_t& data) {
    g_pending_cmd.id   = id;
    g_pending_cmd.data = data;
}

/// ***************************************************************************
/// @brief  Set a command without a payload to wait for the queue
/// @param  id: command ID
/// ***************************************************************************
static void set_pending(cmd_t::id_t id) {
    g_pending_cmd.id   = id;
    g_pending_cmd.data = std::monostate { };
}

/// ***************************************************************************
/// @brief  Save the error and make an emergency stop command available to the main loop
/// @param  message: non-null error line with a trailing newline and static storage duration
/// @thread main
/// ***************************************************************************
static void request_halt(const char* message) {
    g_last_error = message;
    set_pending(cmd_t::CMD_EMERGENCY_STOP);
}

/// ***************************************************************************
/// @brief  Parse numeric G-code words; ignore unrecognized letters and use the
///         last value for repeated parameters
/// @param  v: remaining line after the command code
/// @param  params: parsed parameters
/// @return false if a word has no valid numeric value
/// ***************************************************************************
static bool parse_params(std::string_view v, params_t& params) {
    while (true) {
        utils::skip_spaces(v);
        if (v.empty()) {
            return true;
        }

        // Parse & remove param name
        char param_name = toupper(v.front());
        v.remove_prefix(1);

        // Parse integer params value
        if (param_name == 'N') {
            std::optional<int32_t> value = utils::parse_int32(v);
            if (!value.has_value()) {
                return false;
            }
            params.n = value.value();
            continue;
        }
        else if (param_name == 'P') {
            std::optional<int32_t> value = utils::parse_int32(v);
            if (!value.has_value()) {
                return false;
            }
            params.p = value.value();
            continue;
        }

        // Parse float params value
        std::optional<float> value = utils::parse_float(v);
        if (!value.has_value()) {
            return false;
        }
        if (param_name == 'X') {
            params.x = value.value();
        } else if (param_name == 'Y') {
            params.y = value.value();
        } else if (param_name == 'F') {
            params.f = value.value();
        }
    }
}

/// ***************************************************************************
/// @brief  Dispatch a G-code command other than M110
/// @param  code: command letter and number
/// @param  v: line after the command code
/// @param  input: machine state
/// @return false on an unsupported command or invalid parameters
/// ***************************************************************************
static bool process_cmd(cmd_code_t code, std::string_view v, const reprap_input_t& input) {
    if (input.is_halted) {
        if (code != cmd_code_t { 'M', 999 } && // Clear the host halt without restarting the stopped program.
            code != cmd_code_t { 'M', 105 } && // Return a dummy temperature reading for host compatibility.
            code != cmd_code_t { 'M', 114 } && // Report the actual XY position in millimeters and in steps.
            code != cmd_code_t { 'M', 115 }) { // Report firmware and protocol information.

            reply("Error:halted. Send M999\nok\n");
            return true;
        }
    }

    // G0/G1 [X<mm>] [Y<mm>] [F<feed>] - Move in XY using G90/G91 mode; F is ignored.
    if (code == cmd_code_t { 'G', 0 } || code == cmd_code_t { 'G', 1 }) {
        debug_log(code.second == 0 ? "recv G0 cmd\r\n" : "recv G1 cmd\r\n");
        params_t params;
        if (!parse_params(v, params)) {
            return false;
        }
        set_pending(cmd_t::CMD_MOVE, cmd_t::xy_t { .x = params.x, .y = params.y, .is_relative = g_is_relative_mode });
    }
    // G92 [X<mm>] [Y<mm>] - Set coordinates without moving; specify at least one axis.
    else if (code == cmd_code_t { 'G', 92 }) {
        debug_log("recv G92 cmd\r\n");
        params_t params;
        if (!parse_params(v, params)) {
            return false;
        }
        if (!params.x.has_value() && !params.y.has_value()) {
            return false;
        }
        set_pending(cmd_t::CMD_SET_POSITION, cmd_t::xy_t { .x = params.x, .y = params.y });
    }
    // G28 - Acknowledge the homing request without moving.
    else if (code == cmd_code_t { 'G', 28 }) {
        debug_log("recv G28 cmd\r\n");
        reply("ok\n");
    }
    // G21 - Use millimeters for coordinates (the only supported unit).
    else if (code == cmd_code_t { 'G', 21 }) {
        debug_log("recv G21 cmd\r\n");
        reply("ok\n");
    }
    // M18/M84 - Disable stepper motors. Acknowledged without changing the shared driver enable.
    else if (code == cmd_code_t { 'M', 18 } || code == cmd_code_t { 'M', 84 }) {
        debug_log(code.second == 18 ? "recv M18 cmd\r\n" : "recv M84 cmd\r\n");
        reply("ok\n");
    }
    // M106 - Turn on the fan. Acknowledged without changing any output.
    else if (code == cmd_code_t { 'M', 106 }) {
        debug_log("recv M106 cmd\r\n");
        reply("ok\n");
    }
    // M107 - Turn off the fan. Acknowledged without changing any output.
    else if (code == cmd_code_t { 'M', 107 }) {
        debug_log("recv M107 cmd\r\n");
        reply("ok\n");
    }
    // M117 - Show a message on the display. The message is currently ignored.
    else if (code == cmd_code_t { 'M', 117 }) {
        debug_log("recv M117 cmd\r\n");
        reply("ok\n");
    }
    // G90 - Interpret subsequent move coordinates as absolute positions.
    else if (code == cmd_code_t { 'G', 90 }) {
        debug_log("recv G90 cmd\r\n");
        g_is_relative_mode = false;
        reply("ok\n");
    }
    // G91 - Interpret subsequent move coordinates as relative offsets.
    else if (code == cmd_code_t { 'G', 91 }) {
        debug_log("recv G91 cmd\r\n");
        g_is_relative_mode = true;
        reply("ok\n");
    }
    // M0 - Stop erosion and pause program execution.
    else if (code == cmd_code_t { 'M', 0 }) {
        debug_log("recv M0 cmd\r\n");
        set_pending(cmd_t::CMD_PAUSE);
    }
    // M2/M30 - End the program by stopping erosion and turning off the coolant pump.
    else if (code == cmd_code_t { 'M', 2 } || code == cmd_code_t { 'M', 30 }) {
        debug_log(code.second == 2 ? "recv M2 cmd\r\n" : "recv M30 cmd\r\n");
        set_pending(cmd_t::CMD_PROGRAM_END);
    }
    // M3 - Start the wire feed and pulse generator.
    else if (code == cmd_code_t { 'M', 3 }) {
        debug_log("recv M3 cmd\r\n");
        set_pending(cmd_t::CMD_EROSION_START);
    }
    // M5 - Stop the wire feed and pulse generator.
    else if (code == cmd_code_t { 'M', 5 }) {
        debug_log("recv M5 cmd\r\n");
        set_pending(cmd_t::CMD_EROSION_STOP);
    }
    // M7/M8 - Turn on the pump.
    else if (code == cmd_code_t { 'M', 7 } || code == cmd_code_t { 'M', 8 }) {
        debug_log(code.second == 7 ? "recv M7 cmd\r\n" : "recv M8 cmd\r\n");
        set_pending(cmd_t::CMD_PUMP_ON);
    }
    // M9 - Turn off the pump.
    else if (code == cmd_code_t { 'M', 9 }) {
        debug_log("recv M9 cmd\r\n");
        set_pending(cmd_t::CMD_PUMP_OFF);
    }
    // M64/M65 - Turn wire supply (P0) or take-up (P1) on/off.
    else if (code == cmd_code_t { 'M', 64 } || code == cmd_code_t { 'M', 65 }) {
        params_t params;
        if (!parse_params(v, params) || !params.p.has_value()) {
            return false;
        }

        if (params.p.value() == 0) { // P0
            debug_log(code.second == 64 ? "recv M64 P0 cmd\r\n" : "recv M65 P0 cmd\r\n");
            set_pending(code.second == 64 ? cmd_t::CMD_WIRE_SUPPLY_ON : cmd_t::CMD_WIRE_SUPPLY_OFF);
        }
        else if (params.p.value() == 1) { // P1
            debug_log(code.second == 64 ? "recv M64 P1 cmd\r\n" : "recv M65 P1 cmd\r\n");
            set_pending(code.second == 64 ? cmd_t::CMD_WIRE_TAKEUP_ON : cmd_t::CMD_WIRE_TAKEUP_OFF);
        }
        else { // Unknown digital pin
            return false;
        }
    }
    // M105 - Return a dummy temperature reading for host compatibility.
    else if (code == cmd_code_t { 'M', 105 }) {
        debug_log("recv M105 cmd\r\n");
        reply("ok T:0.0 /0.0\n");
    }
    // M112 - Abort motion, clear the queue, stop erosion, and turn off the coolant pump.
    else if (code == cmd_code_t { 'M', 112 }) {
        debug_log("recv M112 cmd\r\n");
        request_halt("Error:Emergency stop (M112). Machine halted. Send M999\n");
    }
    // M114 - Report the actual XY position in millimeters and in steps.
    else if (code == cmd_code_t { 'M', 114 }) {
        debug_log("recv M114 cmd\r\n");
        char x_text[16];
        char y_text[16];
        format_mm(x_text, std::size(x_text), input.x_mm);
        format_mm(y_text, std::size(y_text), input.y_mm);
        reply("X:%s Y:%s Z:0.00 E:0.00 Count X:%ld Y:%ld Z:0\nok\n", x_text, y_text, input.x_steps, input.y_steps);
    }
    // M115 - Report firmware and protocol information.
    else if (code == cmd_code_t { 'M', 115 }) {
        debug_log("recv M115 cmd\r\n");
        reply("FIRMWARE_NAME:EDM PROTOCOL_VERSION:1.0 MACHINE_TYPE:WireEDM EXTRUDER_COUNT:0\nok\n");
    }
    // M400 - Acknowledge once the command queue is empty and motion has stopped.
    else if (code == cmd_code_t { 'M', 400 }) {
        debug_log("recv M400 cmd\r\n");
        g_is_wait_idle = true;
    }
    // M999 - Clear the host halt without restarting the stopped program.
    else if (code == cmd_code_t { 'M', 999 }) {
        debug_log("recv M999 cmd\r\n");
        set_pending(cmd_t::CMD_CLEAR_HALT);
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
    utils::skip_spaces(line);

    // Acknowledge whitespace-only and comment-only lines.
    if (line.empty() || line.starts_with(';')) {
        reply("ok\n");
        return;
    }

    // Erase commeent from line
    line = line.substr(0, line.find(';'));

    // Line formats: "<command>" or "N<number> <command>*<checksum>"
    const char prefix = line.empty() ? '\0' : toupper(line.front());
    if (prefix != 'N' && line.contains('*')) {
        request_resend("No Line Number with checksum");
        return;
    } 
    else if (prefix == 'N' && !line.contains('*')) {
        request_resend("No Checksum with line number");
        return;
    }

    std::optional<int32_t> line_number;
    if (prefix == 'N') {
        // Parse line number
        std::string_view tail = line.substr(1); // Skip 'N'
        if (line_number = utils::parse_int32(tail); !line_number.has_value()) {
            request_resend("Line number format");
            return;
        }

        // Calc checksum
        uint32_t checksum_pos = line.find('*');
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

        // Cut gcode command: line = <command>
        uint32_t command_pos = tail.data() - line.data();
        line = line.substr(command_pos, checksum_pos - command_pos);
    }

    utils::skip_spaces(line);

    // Parse the command code. Split cmd prefix and code, because G1X10Y5 or G01 is valid commands
    cmd_code_t code = {};
    if (!line.empty()) {
        std::string_view number_text = line.substr(1);
        if (std::optional<uint32_t> parsed = utils::parse_uint32(number_text); parsed.has_value()) {
            code = cmd_code_t{ toupper(line.front()), parsed.value() };
            line = number_text;
        }
    }

    // M110 [N<number>] - Set the last line number from the parameter, line prefix, or 0.
    if (code == cmd_code_t{ 'M', 110 }) {
        debug_log("recv M110 cmd\r\n");
        params_t params;
        if (parse_params(line, params)) {
            g_last_line = params.n.value_or(line_number.value_or(0));
            reply("ok\n");
            return;
        }

        request_halt("Error:Invalid M110 parameters. Machine halted. Send M999\n");
        return;
    }

    // Accept an in-sequence line even if the command itself is invalid
    // Line number is not mandatory
    if (line_number.has_value()) {
        if (line_number.value() != g_last_line + 1) {
            request_resend("Line Number is not Last Line Number+1");
            return;
        }
        g_last_line = line_number.value();
    }

    // Process parsed command
    utils::skip_spaces(line);
    if (!process_cmd(code, line, input)) {
        request_halt("Error:Unknown or malformed command. Machine halted. Send M999\n");
        return;
    }
}



/// ***************************************************************************
/// @brief  Initialize RepRap host protocol and send "start" to the host
/// ***************************************************************************
void reprap_init() {
    usart2_init();
    reply("start\n");
}

/// ***************************************************************************
/// @brief  Get the last error that caused a host emergency stop
/// @return Complete error line with static storage duration, or nullptr if no such error occurred
/// ***************************************************************************
const char* reprap_get_last_error() {
    return g_last_error;
}

/// ***************************************************************************
/// @brief  Add a machine halt message to the host reply without waiting for TX
/// @param  message: non-null error line with a trailing newline; must fit in the reply buffer
/// @thread main
/// ***************************************************************************
void reprap_report_halt(const char* message) {
    reply("%s", message);
}

/// ***************************************************************************
/// @brief  Process host link: send replies, receive and handle one line
/// @param  input: machine state for halt checks, M114 and M400
/// @return command waiting for the queue (CMD_NONE if nothing). The same
///         command is returned until reprap_ack() is called
/// ***************************************************************************
cmd_t reprap_process(const reprap_input_t& input) {
    // Try send pending reply
    send_reply();
    if (g_reply_size != 0) {
        return {}; // Wait send reply success
    }

    // Wa have any pending command?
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

# Instructions for AI Agents

These rules apply to `firmware/EDM/` in the EDM repository.

<!-- BEGIN SHARED RULES: EDM -->

## Editing AGENTS.md

Before changing a rule in `AGENTS.md`, ask the user whether it belongs in the shared section or the project-specific section. Wait for the answer. If the user already specified the section, do not ask again. Apply shared rule changes to all repositories named in the shared section marker.

## Approach to Changes and Algorithms

If any requirement, constraint, expected behavior, or acceptance criterion remains unclear after checking the available context, ask the user a specific clarifying question. Do not guess. Wait for the answer before making decisions or changes that depend on it. Use the interactive question tool when available and there are clear options; ask in the conversation otherwise.

Understand the affected execution path before editing. Find all callers of a shared method and trace the input, state changes, ownership transfers, and output. Fix the root cause at the common point rather than patching one visible symptom while leaving other callers broken.

Reuse existing utilities, queues, and protocol helpers. Keep the first implementation minimal. Avoid speculative abstractions, unrelated refactoring, and repository-wide formatting. Preserve the user's uncommitted changes. Do not add dependencies or frameworks without the user's approval. Reread edited files after modifying them.

Break the task into small subtasks and discuss the plan in the conversation by default. Save a plan file only at the user's explicit request and only in a location allowed by the active mode. Save a repository design note in `design/<task-name>.md` before implementation only if the user explicitly requests it and the active mode permits repository edits. Do not offer to save either file by default. Include a checklist with the expected result and dependencies of each subtask.

In every plan, distinguish findings from inferences, assumptions, and proposals. Cite the source for each finding that affects the plan: `file:line`, a document section (including a datasheet or reference manual), a command result, or a user message. Use absolute paths for file references in explanations and plans. Mark unverified assumptions; verify them or ask the user before relying on them.

For a multi-step refactor or migration, agree on small, reviewable steps with the user. Before each step, reread the affected code and account for changes since the previous review. Keep refactoring separate from behavior changes unless the user asks to combine them. Implement only the agreed step, summarize what changed and what remains, and wait for approval before continuing.

- Favor simple algorithms fast enough for the actual workload. Choose containers and algorithms based on access patterns, size bounds, and iterator stability. Prefer a standard algorithm when it expresses the intent clearly without changing behavior or cost.
- Do not introduce dynamic allocation in first-party firmware. Use fixed-capacity storage, `std::array`, and `ring_buffer_t` as appropriate. Reuse preallocated buffers, keep large or input-sized buffers off the stack, and check for hidden allocations in strings, container nodes, callable wrappers, and ownership abstractions.
- Prefer simple conditions and guard clauses with early returns. Reduce deep nesting and complexity, especially in loops. Split large functions at meaningful boundaries, keep class responsibilities cohesive, and avoid classes with no separate responsibility.

## Code Style and C++

### Naming and Formatting

- Use `snake_case` for first-party functions and variables, `_t` for class names, `m_` for member fields, `s_` for function-local statics, and `g_` for file-scope globals. Keep external API names and third-party conventions (HAL/CMSIS, FatFs, SEGGER RTT). Do not rename existing public APIs or globals such as `motion_controller` solely for style.
- Use four spaces, not tabs, and put opening braces on the declaration or control-statement line. Follow nearby vertical alignment for assignments, declarations, wrapped arguments, and aggregate initializers. Keep function signatures on one line unless the parameter list is unusually long.
- Use `#pragma once` or a conventional include guard in new first-party headers. Do not change an existing header solely to standardize its guard. Put class declarations in `.h` and out-of-line implementations in `.cc`.
- Write pointer declarations as `T* ptr`. Use the `rcast` and `scast` helpers from `core.h` instead of `reinterpret_cast` and `static_cast` where applicable.
- Prefer explicit local types. Use `auto` for iterators, lambda objects, structured bindings, or when a long explicit type would obscure the intent.
- Pass a value directly instead of introducing a one-use local that adds no meaning, conversion, or lifetime constraint.
- Separate logical stages inside a function with blank lines. Preserve section comments and add short comments to explain large blocks. Do not reformat an entire file for a local change.

### Standard-Library Includes Must Go Through `core.h`

First-party C++ code gets its standard-library headers through `src/core.h`. Include a non-standard local or third-party library directly in a `.cc` file if only that file uses it; this exception does not apply to standard headers or `.h` files.

1. Check whether the facility's defining header is already included in `src/core.h`.
2. If it is missing, add it to the C/C++ header section of `src/core.h`. Add only headers needed by the change.
3. Include `"core.h"` in the first-party C++ file that needs the facility, not the individual standard header.
4. Do not rely on a third-party header or another standard header to expose the declaration indirectly.

For example, if new code needs `std::accumulate`, add `<numeric>` to `src/core.h` if it is absent.

### Language and Lifetime

- Use the C++ standard configured for the project. Do not use features from a newer standard.
- Use `const` and `constexpr` when they express the actual contract. Make getters and checkers `const` where possible. Use `consteval` only when every call must run at compile time.
- Make buffer ownership and lifetime explicit, including for pointers into DMA or USART buffers. Do not retain a pointer beyond the lifetime or validity of the data it refers to.
- Avoid unnecessary copies. Check move semantics and RVO/NRVO; do not use `std::move` on a returned local when it prevents NRVO.

### Memory Access and Alignment

Before accessing a byte buffer through `T*`, verify that the full object fits (and validate trailing data separately), that the final address meets `alignof(T)`, and that a live object can legally be accessed through `T`. A cast does not start an object's lifetime. Misaligned typed access is undefined behavior in C++; on Cortex-M4 some instructions, including `LDRD` and `LDM`, fault on misaligned addresses.

- Use `char`, `unsigned char`, or `std::byte` to inspect object representation. Use `uint8_t` for this only when it aliases `unsigned char`.
- `packed` does not make a buffer safe to access as a structure. Check layout and alignment; do not take a packed field's address or bind a reference directly to it. Bit-field order depends on the ABI.
- `alignas(T)` aligns storage but does not create a `T`. Use `static_assert` with `offsetof` and `alignof(T)` to verify fixed layout offsets. Also check base alignment and runtime offsets.
- If direct access cannot be justified, decode fields from bytes or use `std::memcpy` into an existing trivially copyable object when the bytes are a valid representation and the layout matches. For writes, serialize fields or copy a valid object representation when it matches the required layout.
- Do not use `std::assume_aligned` or `__builtin_assume_aligned` as checks. They are promises to the compiler.
- Convert the byte order of wire fields explicitly.

### Data Flow and Encapsulation

Keep dependencies one-way and free of cycles. Lower-level code must not know higher-level state, directly or through lambdas or templates. Pass only the data or context it needs as explicit parameters. For example, `drivers/periph` does not depend on `reprap`, `gui`, or `main`; `reprap` hands a `cmd_t` to `main` instead of calling the motion controller.

### Class Layout and Method Documentation

For new classes, place data sections before method sections. Preserve the right access for each section. Put static fields in data sections, and put nested types next to their associated data. If a method signature needs a nested type earlier, use a minimal forward declaration with the same access as the definition.

- Comment every added or changed first-party data member, including static fields and fields in nested records. Explain its purpose and, where relevant, its units (e.g. µs, timer ticks, steps, mm), byte order, ownership, lifetime, and validity.
- Group related fields, separate groups with short section comments, and align default initializers within each group. Use explicit brace initialization, including `{ }` where appropriate, without changing initialization semantics.
- Do not reorganize existing classes or reformat unrelated fields to follow these rules. Preserve Doxygen and section comments for retained code. Update comments where behavior, signature, or contract changes; remove only comments that belong solely to removed code.

Document new production functions with a banner-style Doxygen block at both the declaration in `.h` and the definition in `.cc` when separate. For inline and source-only functions, put one block before the definition. One block may describe a group of functions.

- Use `@brief` for the purpose and contract, `@param` for every parameter (including units, range, nullability, ownership, and lifetime as applicable), and `@return` for the meaning of a returned value. Omit `@return` for `void`, constructors, and destructors.
- Use `@note` for non-obvious caller constraints. Keep declaration and definition comments consistent when a contract changes.
- Use `@thread main` or `@thread isr` when execution context matters, including for ISR entry points and code shared with an ISR. Document all allowed contexts and the serialization needed. `volatile` alone does not make a shared update atomic or replace a critical section.

```cpp
class axis_t {
private:
    // Target position in steps
    int32_t m_target { };

public:
    /// ***************************************************************************
    /// @brief Set the axis target without issuing a step
    /// @param target: target position in steps
    /// @thread main
    /// ***************************************************************************
    void set_target(int32_t target);
};
```

### Documentation Language

Write documentation and comments in Russian or English, following the language already used in the file. Use ASD-STE100 Simplified Technical English when writing in English.

- Use simple, direct words. Name the action and its result. Do not leave placeholder comments.
- A comment above a block describes what that block does or verifies. If a later action matters, say that it happens later and name the function or step.
- Do not put a period at the end of a prose comment, including Doxygen descriptions. Preserve punctuation inside comments and literal examples.

## Running Builds and Tests

Do not write new unit tests unless the user explicitly asks for them.

Do not run builds, tests, linters, static analysis, benchmarks, or the application without explicit approval in the current task. Approval for one command does not extend to other commands or later tasks. Project-specific commands tell you what to run after approval; they do not grant approval.

Read-only Git commands, including `git status`, `git diff`, `git diff --check`, `git log`, and `git show`, do not need approval. When verification is needed, propose the exact commands, explain what each checks, and wait for approval. Report build and test results separately, including any skipped or unavailable checks. Documentation-only changes do not require compiling C++ or running unit tests.

## Reviewing Changes

**Plan review (on request).** Do not offer a plan review by default. If explicitly requested, review the plan before implementation. Report findings (or that there were none), changes to the plan, and open questions. Wait for explicit approval of the reviewed plan.

**Post-edit review (required where applicable).** After behavior changes, multi-step refactors or migrations, or changes to agent rules, review the changes before reporting completion. Report findings, how confirmed findings were addressed, and any open issues.

Review the diff against the task and acceptance criteria, together with its callers and affected execution paths. Verify findings before acting on them.

Review from the perspective of a principal embedded developer. Prioritize:

1. Machine safety (spark generator, emergency stop, shared PA8 enable, and HardFault shutdown) and correctness, including undefined behavior.
2. Main-loop/ISR races, peripheral and DMA contracts, and RepRap protocol regressions.
3. Timing, blocking in the main loop, ISR duration, and RAM/flash costs.
4. Style and simplification within the task's scope.

Do not recommend optimizations mechanically. Explain the bottleneck, workload, resource trade-off, and correctness implications. Mark suggestions that need measurement as hypotheses. Do not remove necessary synchronization for a speculative speedup.

For each finding, give `file:line`, severity, the triggering condition or risk, and the smallest appropriate fix.

<!-- END SHARED RULES -->

## EDM Controller Firmware

The target is an STM32F407VE wire EDM controller with a local display and keyboard. The former companion firmware remains in `../UI/`, but this controller no longer uses the serial telemetry link. USART2 carries a RepRap/Printrun G-code host link (`src/reprap/`).

### Build and development

- Run commands from `firmware/EDM/`. With explicit approval, build with `pio run -e stm32_f407_jlink`.
- `platformio.ini` is the source of truth: `ststm32`, `black_f407ve`, STM32Cube HAL, ARM GCC 14.2.1, `gnu++23`, and `HSE_VALUE=8000000U`. The VS Code C/C++ configuration is not the build configuration.
- Header search paths are explicit `-I` flags in `platformio.ini`; add new source directories there. `libdeps_dir = lib`, but there are no external libraries: all drivers live under `src/`.
- `src/syscalls.c` provides newlib stubs (`_write`, `_kill`, ...). `-Wl,--no-warn-rwx-segments` silences the RWX LOAD segment warning.
- Never interact directly with the hardware: no upload, debug sessions, J-Link or RTT client, or COM-port access. If requested, give the user the commands to run themselves instead.
- `main()` calls `debug_init()` after clock setup. It initializes SEGGER RTT and sets up channel 1 for J-Scope. `debug_log()` and `debug_logf()` write to channel 0 only from the main context. `ReadMe.md` shows how to start the text RTT client.
- `test/` contains only the PlatformIO placeholder. A successful build does not verify pin assignments, timing, or behavior on the machine.
- Follow the existing hand-written HAL initialization and the cooperative `*_init()` / `*_start()` / `*_stop()` / `*_process()` patterns. Vector handlers need C linkage: core handlers are in `src/isr.cc`, TIM8 handlers are in `src/pulse-generator/pulse-generator.cc`.
- `gcode.md` is an outdated design note (TIM1 PWM X axis, `G1` only). `docs/gcode-sd.md` is a draft plan for running G-code from SD and is not implemented; it proposes Petit FatFs, while `src/drivers/sdcard/` contains full FatFs.

### Firmware code style

- Use C++23 (`gnu++23`). Do not use C++26 facilities such as `std::inplace_vector`.
- Place new drivers under `src/drivers/` and keep motion code with the existing kinematics or driver component it belongs to.
- Write integer types explicitly (`uint16_t`, `uint32_t`, `int32_t`), not `size_t`. Byte buffers are `uint8_t*`.
- Give the array size in the declaration (`uint8_t buf[512]`) and read it back with `std::size()`, not with a separate `#define`.
- Don't add `#define`s for fixed peripheral settings (for example, the 115200 baud rate is written directly in `usart2_init()`).
- `std::optional`: check with `has_value()` and read with `value()` / `value_or()`; don't use `*opt` or implicit bool.
- `std::variant`: read through `cmd_t::get<T>()` (`std::get_if` + `ASSERT`). Do not use `std::get` or `std::visit`.
- Enums: one value per line; command ids use the `CMD_` prefix.
- Command dispatch is an `if` / `else if` chain, not a `switch`, and ends with `else { ASSERT(false); ... }`.
- Don't put calls with side effects inside `&&`; use nested `if`s instead.
- `else` / `else if` go on a new line after the closing `}`.

### Errors, input, and timing

- Do not introduce exceptions. Follow the existing runtime and I/O error contracts (`bool` or `std::optional`); use `std::expected` when a new API needs to return an error reason. `ASSERT(cond)` (`core.h`) is only for programmer errors: it triggers `__builtin_trap()` → HardFault.
- Treat USART2 and SD input as untrusted. Check lengths and bounds before pointer arithmetic, reads, writes, or casts. Reject malformed or truncated input without reading past the available bytes.
- Use explicit units in names, such as `_ms`, `_us`, `_mm`, and `_steps`. Do not mix `HAL_GetTick()` milliseconds, `HAL_GetTickUs()` microseconds, and peripheral timer ticks. Reuse the same timestamp within a processing step when it needs a common time reference.
- Keep main-loop and ISR work bounded. Justify new blocking work or `HAL_Delay()` in the main loop; do not add blocking I/O, waits, RTT logging, or `printf` to an ISR. Keep queues bounded and prefer counters or bounded diagnostics to per-event logging.
- The only RTT exception in an ISR is `debug_scope_write()` for J-Scope. Only the two TIM8 handlers at the same preemption priority write to channel 1. They send one non-blocking packet per event and drop the full packet if the buffer is full. Do not write to that channel from other contexts.

### Source map

| Path | Responsibility |
|---|---|
| `src/main.cpp` | Entry point, clock setup, subsystem startup, main loop, `g_cmd_queue`, `execute_cmd()`, pause, motion lock |
| `src/commands.h` | `cmd_t`: command id + `std::variant` payload (`adjust_t`, `xy_t` with optional X/Y in mm), `get<T>()` |
| `src/core.{h,cpp}` | Shared includes (HAL and standard library), casts, `constrain()`, `ASSERT()`, `HAL_GetTickUs()` derived from SysTick, board header pin table |
| `src/isr.cc` | HardFault handler (safe shutdown) and SysTick (`HAL_IncTick`) handler |
| `src/syscalls.c` | newlib syscall stubs |
| `src/utils/ring-buffer.h` | Header-only `ring_buffer_t<T, N>` (`push`, all-or-nothing `push(items, count)`, `pop`, `clear`) |
| `src/pulse-generator/pulse-generator.*` | TIM2 spark PWM and T1/T0 settings, TIM8 feedback capture on PC6 and its ISRs, short-circuit shutdown, erosion flag |
| `src/feed-controller/` | Wire feeder/brake PWM, HX711 tension control via `tension_*` |
| `src/periphery/` | TIM1 PWM: coolant pump, wire supply and wire take-up DC motors |
| `src/kinematics/` | `motion_controller_t` (API in mm, `STEPS_PER_MM` inside; one active move, Bresenham in steps, lock, `set_position`, `abort`; no queue) and `axis_t` (position/target in steps) |
| `src/drivers/stepper_driver.*` | Non-blocking GPIO STEP/DIR/EN driver; 50 µs high / 50 µs low via `HAL_GetTickUs()` |
| `src/drivers/HX711/` | Bit-banged load-cell ADC driver; `read()` disables interrupts during the transfer |
| `src/drivers/ILI9225/`, `src/drivers/periph/spi1.*` | 176×220 LCD driver with a 6×8 font; blocking SPI1 TX-only transport (42 MHz) |
| `src/drivers/periph/spi2.*`, `src/drivers/sdcard/` | SPI2 and an SPI-mode SD card driver for read-only FatFs; compiled but not called from `main()` |
| `src/drivers/periph/usart2.*` | USART2 host link: circular DMA RX, single-buffer DMA TX |
| `src/gui/` | Status and menu pages, keyboard polling and debounce (`keyboard.*`), GUI input/output structs (`gui-data.h`; `gui_output_t::cmd` is a `cmd_t`) |
| `src/reprap/` | RepRap/Printrun host protocol over USART2 (`reprap.*`: line assembly, `N`/checksum/`Resend`, G/M command parsing and dispatch, local replies, one pending command for the queue) |
| `src/debug/` | SEGGER RTT sources and `edm-debug.*` for RTT initialization, text logs, and J-Scope samples |

### Clocks and pins

`system_clock_init()` configures an 8 MHz HSE and PLL M/N/P/Q = 8/336/2/7. SYSCLK/HCLK = 168 MHz, PCLK1 = 42 MHz, PCLK2 = 84 MHz. The APB prescalers are not 1, so TIM2/3/4/5 are clocked at 84 MHz and TIM1/8 at 168 MHz. PWM counters use 1 µs ticks (`PSC = 83` on APB1 timers, `PSC = 167` on TIM1). TIM8 capture uses `PSC = 2` (56 MHz, about 17.86 ns per tick). SPI1 (APB2) runs at 84/2 = 42 MHz. SPI2 (APB1) starts at 42/128 ≈ 328 kHz and switches to 42/4 = 10.5 MHz after SD initialization. USART2 (APB1, 42 MHz) runs at 115200 8N1. DMA1 serves USART2 (Stream5/6, channel 4). TIM5 is the free-running 1 MHz time base for J-Scope.

| Function | Current pin assignment |
|---|---|
| Spark gate | PA1 = TIM2_CH2 PWM (AF1); PA0 = gate-reference GPIO driven low |
| Feedback | PC6 = TIM8_CH1/TI1 (AF3); capture channel 2 also reads TI1 internally |
| Wire supply motor | J2 pin 37: PE9 = TIM1_CH1 PWM (AF1), 200 Hz (`PWM_PERIOD_US` = 5000), active high, `WIRE_SUPPLY_PWM_PULSE_US` = 250 µs when on (light pretension on the fresh wire spool); J2 pin 38: PE10 = optocoupler input return (GPIO low) |
| Wire take-up motor | J2 pin 39: PE11 = TIM1_CH2 PWM (AF1), 200 Hz, active high, `WIRE_TAKEUP_PWM_PULSE_US` = 250 µs when on (winds used wire); J2 pin 40: PE12 = optocoupler input return (GPIO low) |
| Pump | J2 pin 41: PE13 = TIM1_CH3 PWM (AF1), 200 Hz, active high, `PUMP_PWM_PULSE_US` = 250 µs when on; J2 pin 42: PE14 = optocoupler input return (GPIO low) |
| X axis | PA8 EN, PA12 DIR, PA11 STEP (GPIO) |
| Y axis | PA8 EN, PA10 DIR, PA9 STEP (GPIO) |
| Wire feeder | PA8 EN, PD12 = TIM4_CH1 STEP |
| Wire brake | PA8 EN, PC9 = TIM3_CH4 STEP |
| HX711 | PB11 VCC, PB12 GND, PB13 DOUT, PB14 SCK |
| ILI9225 | PA4 CS, PA5 SPI1 SCK, PA7 SPI1 MOSI, PA6 RS, PC4 backlight, PC5 reset |
| SD card (SPI2) | PC0 CS (GPIO), PB10 SCK, PC3 MOSI, PC2 MISO (AF5) |
| Host link (USART2) | PD5 TX, PD6 RX (AF7, RX pull-up); DMA1 Stream6 TX, Stream5 RX, channel 4 |
| Keyboard | PE0 start/stop, PE1 left, PB7 down, PB9 up, PB8 right, PB6 center; active low with pull-ups |
| Reserved | PA3 (listed in `core.h`, not configured) |

The keyboard row follows `src/gui/keyboard.cc`. Check the wiring before changing it.

**PA8 is the shared active-low enable for X, Y, the wire feeder, and the wire brake.** `tension_init()` and each `stepper_driver_t::init()` drive it high, then `tension_start()` and `axis_t::init()` drive it low. During normal operation nothing deasserts PA8: `tension_stop()` only stops the wire STEP outputs. Only the HardFault handler drives it high. Check the board wiring before changing the map or assuming any driver can be disabled independently.

### Runtime and timing

- Startup: `HAL_Init()`, `system_clock_init()`, `periphery_init()` (pump off), `usart2_init()`, `tension_init()` + `tension_start()`, `pulse_generator_init()` (including feedback; PWM not started), `gui_init()` (LCD reset and init with about 1.1 s of `HAL_Delay()`), then `motion_controller.init()`, then `reprap_init()` (sends `start`). Wire feed runs from boot; erosion and spark PWM are off.
- Main loop order: `reprap_process()` (host emergency stop and M999 executed directly, other host commands pushed to the queue, `reprap_ack()` on success); `pulse_generator_process()` (short circuit → `erosion_stop()` + pause); motion lock; `motion_controller.process()` (endstop → emergency stop + halt report); build `gui_input_t` and call `gui_process()`; filter and execute the GUI command; `process_cmd_queue()` if not paused and motion is idle; `tension_process()`.
- `erosion_start()` = `motion_controller.set_slow_mode()` (XY step 2000 µs high + 2000 µs low) + `tension_start()` + pump on + wire supply/take-up motors on + `pulse_generator_start()`; `erosion_stop()` = `set_fast_mode()` (50 µs + 50 µs) + `tension_stop()` + pump off + wire supply/take-up motors off + `pulse_generator_stop()`. The erosion state is `pulse_generator_is_active()`. Stopping does not touch active motion, the queue or PA8.
- **Feedback gates motion:** `pulse_generator_is_erosion_active()` returns `true` if the erosion flag is set by a capture that meets a spark threshold or if the TIM8 overflow counter is nonzero.
- XY steps are generated in software. Each axis needs at least 50 µs high + 50 µs low per step, and the rate is further limited by how often the main loop runs. Bresenham advances the major axis once per call when both axes are ready. A locked controller still accepts `start_move()` (sets targets and `is_busy()`), but issues no steps. Blocking work in the loop delays steps: full-screen LCD clears on page switches (inside `gui_process()`), HX711 reads with interrupts disabled, and any future SD access.
- Tension: HX711 offset 175000 is subtracted in the driver, then the sign is flipped and negative values are clamped to 0. 20 readings are averaged, including while stopped. While enabled, brake period = 10,000 + (1,200,000 − average) / 255 µs, clamped to 9,000–13,000 µs and changed only when |error| > 100. The feeder is fixed at 10,000 µs (the adjustment is commented out). The brake starts at 11,111 µs. ARR is loaded with the period, so the real period is one tick longer. Displayed tension = |average| / 1700 g.

#### Command queue

- `static ring_buffer_t<cmd_t, 64> g_cmd_queue` in `main.cpp`. GUI commands are executed directly; host commands go through the queue except `CMD_EMERGENCY_STOP`.
- `execute_cmd(const cmd_t&)` returns `true` when the command is done and `false` when it can't run now. `CMD_MOVE` / `CMD_SET_POSITION` return `false` while motion is busy. They resolve missing axes and relative offsets from `motion_controller.get_target_*_mm()` (last commanded position, not rounded to steps) at execution time. An unknown id triggers `ASSERT(false)`.
- `CMD_PAUSE` (M0): `erosion_stop()` + pause; the START/STOP button resumes and always starts erosion. `CMD_PROGRAM_END` (M2/M30): `erosion_stop()`.
- `process_cmd_queue()` pops one command and executes it; a `false` result drops the command (it is called only when motion is idle). `g_is_queue_motion` is set but not read yet.
- `CMD_PAUSE_TOGGLE` (the only command from the START/STOP button): if paused → `erosion_start()` and unpause; else if the generator is active → `erosion_stop()` and pause; otherwise nothing. The keyboard cannot start erosion from idle: only M3 from the host or resuming from pause starts it.
- GUI filter: if `pulse_generator_is_active()` returns `true`, only `CMD_PAUSE_TOGGLE` goes through.
- Motion lock: lock if `pulse_generator_is_erosion_active()` returns `true`; otherwise unlock. Pause does not lock motion: it only stops `process_cmd_queue()`, so an active move continues.
- `CMD_EMERGENCY_STOP`: `erosion_stop()` (also pump and wire motors off), clear the queue, `motion_controller.abort()`, unpause.
- Units: commands, `motion_controller_t` API and the GUI use mm. Only `motion_controller_t` converts to steps (`STEPS_PER_MM = 1.0f`, `lroundf`); `axis_t` and Bresenham work in steps.

#### USART2 host link

- RX: 512-byte circular DMA; `usart2_read()` copies whatever is between the software tail and `NDTR`. Overflow is not detected: if the loop doesn't read for more than ~44 ms at 115200 (LCD page clear, HX711), the old data gets overwritten.
- TX: 512-byte buffer. `usart2_write()` appends all or nothing and returns `false` while DMA is sending; overflow hangs in `while(1)`. `usart2_start_tx()` starts DMA; `usart2_is_tx_busy()` releases the buffer once the transfer is done.
- Only `src/reprap/` reads and writes USART2 (raw echo was confirmed on hardware before the protocol replaced it).

#### RepRap host protocol

- One line in flight: Printrun sends the next line only after `ok`. `reprap_process()` sends the buffered reply first (256 bytes, `vsnprintf`); while a reply, a pending command or M400 is waiting, it does not read RX. Otherwise it reads bytes into a 96-byte line buffer and handles one line per call.
- Line handling: `;` comments are removed. `N<n> ...*<cs>`: checksum = XOR of bytes before `*`; `N` must be last + 1 and is accepted before dispatch, even if the command is unknown or malformed. Errors (format, missing checksum, mismatch, wrong number, checksum without `N`, line > 96 bytes) reply `Error:<msg>, Last Line: <n>`, `Resend: <n+1>`, `ok`. Lines without `N` are not checked. A valid M110 bypasses the sequence check (not the checksum check) and sets the last line from its `N` parameter, the line prefix (`N-1 M110*cs`), or 0.
- Queued (`ok` only after `g_cmd_queue.push()` succeeds, via `reprap_ack()`): `G0/G1` → `CMD_MOVE` (relative per G90/G91 at parse time, `F` ignored, no axes = no-op), `G92` → `CMD_SET_POSITION`, `M0` → `CMD_PAUSE`, `M2/M30` → `CMD_PROGRAM_END`, `M3/M5` → erosion start/stop, `M7/M8/M9` → pump, `M64/M65 P0` → wire supply on/off, `M64/M65 P1` → wire take-up on/off (another or missing `P` latches `HALTED`). A full queue (e.g. while paused) withholds `ok`, which stalls the host.
- Local replies: `G28` and `G90/G91` → `ok`; `M105` → `ok T:0.0 /0.0`; `M114` → `X:.. Y:.. Z:0.00 E:0.00 Count X:<steps> Y:<steps> Z:0` + `ok` (actual position); `M115` → firmware info + `ok`; `M400` → `ok` once the queue is empty and motion is idle.
- `G21`, `M18`, `M84`, `M106`, `M107` and `M117` receive `ok` without changing machine state. `G20` (inches) is unsupported.
- `M112`, unsupported commands and malformed commands latch `HALTED` and return `CMD_EMERGENCY_STOP` to `main()` without going through the queue. The host gets `Error:...` and then `ok` after the stop. This cannot overtake a command whose `ok` is withheld: the protocol still does not read RX while waiting.
- While halted, transport checks and resend behavior are unchanged. Only `M105`, `M110`, `M114`, `M115` and `M999` are processed; `M112` and other commands receive `Error:halted. Send M999` + `ok` without being queued. Only `M999` or restarting the controller clears the halt. `M999` does not resume the discarded program; stop the host stream before clearing the halt.
- Endstops: while any endstop is open, `motion_controller.process()` returns `CMD_EMERGENCY_STOP`. If not already halted, `main()` executes it and sends an unsolicited `Error:Endstop <X-|X+|Y-|Y+> triggered. Machine halted. Send M999` line to the host.
- Comment-only and whitespace-only lines receive `ok`; empty lines are ignored without a reply. `start` is sent once at init.
- Parameters: `G0/G1` accept optional `X`, `Y`, `F`; `G92` requires `X` or `Y`; `M110` accepts an optional signed `N`. For these commands, unrecognized numeric words are ignored and the last occurrence of a repeated word wins. Other commands ignore the entire parameter tail. `parse_int32`, `parse_uint32`, `parse_float` and `skip_spaces` are in `src/utils/utils.*`.
- mm values are formatted from integer hundredths (no float `printf`).

#### HardFault

- `HardFault_Handler`: `__disable_irq()`, `pulse_generator_hardfault_shutdown()` (TIM2/TIM8 off, PA1 → GPIO low), `tension_hardfault_shutdown()` (TIM3/TIM4 off, PA8 high = all steppers disabled), `periphery_hardfault_shutdown()` (PE9/PE11/PE13 → GPIO low, TIM1 main output disabled and counter stopped), then `while (true)`. If the fault comes from a stack overflow, the shutdown itself can fault again.

#### GUI and keyboard

- `gui_process()`: if more than 50 ms have passed since the last draw, it renders one batch item and returns `CMD_NONE` without polling keys; otherwise it polls the keyboard (50 ms debounce) and handles input. A full status refresh takes about 12 batches (~0.6 s).
- Pages: STATUS (default) and MENU (one item, "EDM STATUS"; the index cycles 0–1 although only item 0 exists).
- STATUS: start/stop → `CMD_PAUSE_TOGGLE`, center → MENU, up/down select Pump/X/Y/T1/T0. These actions require all buttons to be released first. Left/right are level-triggered and emit a command on every non-draw call while held: `CMD_T0_ADJUST` ±10 µs and `CMD_T1_ADJUST` ±1 µs per call (they reach their limits almost immediately), X/Y emit a relative `CMD_MOVE` of ±10 mm (ignored while motion is busy), and Pump emits `CMD_PUMP_ON/OFF`.
- `State` shows `HALTED` (host halt), `PAUSE` (paused), `RUN` (generator active), or `IDLE`, in that priority order. The host halt does not disable local keyboard controls.
- `gui_input_t::arc_counter` ("Arc cnt") and `motion_state` are not used by the GUI; `arc_counter` is not populated, so "Arc cnt" always shows 0.
- X/Y are shown in whole mm (`gui_input_t::x/y` are `int16_t`, rounded with `lroundf` in `main()`).
- Displayed values are cached in function-local statics. Returning from MENU redraws labels, the pump state and `State`, but X/Y/T1/T0/debug values reappear only after they change.

#### Spark PWM and feedback

- TIM2 PWM mode 1 drives PA1. Generator `t1` is commanded ON time and `t0` is commanded OFF time; defaults are 4 µs and 300 µs. These are not the measured durations on PC6. `pulse_generator_start()` starts TIM8 capture, calls `pulse_generator_update()`, then starts PWM. `pulse_generator_stop()` stops feedback and PWM. Both do nothing if the generator is already in the requested state.
- `pulse_generator_set_t0()` clamps to 200–500 µs and `pulse_generator_set_t1()` clamps to 1–10 µs; both call `pulse_generator_update()`. The update writes `ARR = t1 + t0` and `CCR2 = t1` on TIM2 (ARR preload enabled). The hardware period is `ARR + 1` ticks, one tick longer than the sum used for the reported frequency `1e6 / (t1 + t0)`.
- TIM8 is **not** synchronized to TIM2. It runs in slave reset mode on the falling edge of its own `TI1FP1` input, with `ARR = 55999` (overflow after 1 ms without a falling edge) and URS set so slave resets do not raise UIF. CH1 (direct, falling, filter 4) captures the falling-to-falling period into `CCR1`, which the code does not use. CH2 (indirect, rising) captures the low duration into `CCR2`.
- Only the CC2 and update interrupts are enabled (priority 1). `TIM8_CC_IRQHandler` reads `CCR2`, converts the low time to `low_ns`, updates the erosion flag, resets the short-circuit counter, and clears overcapture flags without counting them. `TIM8_UP_TIM13_IRQHandler` increments the short-circuit counter.
- RTT channel 1 (`JScope_t4u2`) sends 6-byte little-endian samples via a 4 KiB buffer in skip mode: a 32-bit TIM5 timestamp in µs, followed by a 16-bit low time in ns limited to 1–65535. A zero value marks a TIM8 overflow, not a measured pulse or a confirmed short circuit. The timestamp wraps about 71.6 min after `debug_init()` and at the same interval thereafter. Restart J-Scope sampling if the graph jumps at wrap.
- "Short circuit" means the counter reached 2000: about 2 s of 1 ms TIM8 overflows without a CC2 capture that resets the counter. `pulse_generator_process()` then stops the generator and returns `false`; `main()` calls `erosion_stop()` and sets pause. HX711 interrupt masking can delay CC2 handling.
- The CC2 handler sets the erosion flag on a capture that meets a spark threshold. It clears the flag when a capture does not meet the threshold and more than 500 ms have passed since the last spark.

#### SD card (not wired)

- `diskio.cc` initializes SD v1/v2/MMC cards in SPI mode (CMD0/8/ACMD41/58/16) and reads single or multiple blocks (CMD17/18/12). It implements only `disk_status`, `disk_initialize`, `disk_read` and `disk_ioctl(CTRL_SYNC)`. An `#error` enforces read-only FatFs, 512-byte sectors and 32-bit LBA.
- `ffconf.h`: read-only, `FF_FS_MINIMIZE 1`, LFN with a static buffer, exFAT enabled, code page 437, no RTC, one volume, not reentrant.
- All SD access is blocking with `HAL_GetTick()` timeouts (up to 500 ms for ready, 1 s for init) and would stall XY stepping if called from the main loop.

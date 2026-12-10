# EDM controller firmware

These notes apply to `firmware/EDM/` in the EDM repository. The target is an STM32F407VE wire EDM controller with a local display and keyboard. The former companion firmware remains in `../UI/`, but this controller no longer uses the serial telemetry link.

## Build and development

- Before editing any files, show the proposed diff in chat and wait for explicit user approval. If the proposed changes differ from the approved diff, show the revised diff and wait for approval again.
- Run commands from `firmware/EDM/`. Build with `pio run -e stm32_f407_jlink`.
- `platformio.ini` is the source of truth: `ststm32`, `black_f407ve`, STM32Cube HAL, ARM GCC 14.2.1, `gnu++23`, and `HSE_VALUE=8000000U`. The G-code parser uses `std::expected`, so do not lower the C++ standard. The VS Code C/C++ configuration is not the build configuration.
- Header search paths are explicit `-I` flags in `platformio.ini`; add new source directories there. `-Isrc/telemetry` points to a directory that no longer exists. `libdeps_dir = lib`, but there are no external libraries: all drivers live under `src/`.
- Upload and debug use J-Link. `pio run -e stm32_f407_jlink -t upload` writes to hardware; use it only when flashing is requested.
- SEGGER RTT is compiled from `src/debug/` and `core.h` includes `SEGGER_RTT.h`, but `SEGGER_RTT_Init()` is commented out in `main()`. `ReadMe.md` shows how to start the RTT client.
- `test/` contains only the PlatformIO placeholder. A successful build does not verify pin assignments, timing, or behavior on the machine.
- Follow the existing hand-written HAL initialization and the cooperative `*_init()` / `*_start()` / `*_stop()` / `*_process()` patterns. Vector handlers need C linkage: core handlers are in `src/isr.cc`, TIM8 handlers are in `src/pulse-generator/feedback.cc`.
- Code style is described in `.clinerules`: include guards, snake_case classes with a `_t` suffix, `m_` members, `.h`/`.cc` pairs, banner-style Doxygen comments.
- `gcode.md` is an outdated design note (TIM1 PWM X axis, `G1` only). `docs/gcode-sd.md` is a draft plan for running G-code from SD and is not implemented; it proposes Petit FatFs, while `src/drivers/sdcard/` contains full FatFs.

## Source map

| Path | Responsibility |
|---|---|
| `src/main.cpp` | Entry point, clock setup, subsystem startup, main loop, GUI command dispatch |
| `src/core.{h,cpp}` | Shared includes (HAL, `<expected>`, RTT), `constrain()`, `HAL_GetTickUs()` derived from SysTick. The pin-map comment is partly stale (file names, keyboard pins) |
| `src/isr.cc` | HardFault and SysTick (`HAL_IncTick`) handlers |
| `src/pulse-generator/pulse-generator.*` | TIM2 spark PWM, T1/T0 settings, short-circuit shutdown, erosion flag |
| `src/pulse-generator/feedback.*` | TIM8 capture on PC6, its ISRs, spark and short-circuit detection, debug ring buffer |
| `src/feed-controller/` | Wire feeder/brake PWM, HX711 tension control via `tension_*` |
| `src/periphery/` | Coolant pump PWM (TIM5) |
| `src/kinematics/` | `motion_controller_t` (64-entry queue, Bresenham, lock) and `axis_t` (position/target in steps) |
| `src/drivers/stepper_driver.*` | Non-blocking GPIO STEP/DIR/EN driver; 50 µs high / 50 µs low via `HAL_GetTickUs()` |
| `src/drivers/HX711/` | Bit-banged load-cell ADC driver; `read()` disables interrupts during the transfer |
| `src/drivers/ILI9225/`, `src/drivers/periph/spi1.*` | 176×220 LCD driver with a 6×8 font; blocking SPI1 TX-only transport (42 MHz) |
| `src/drivers/periph/spi2.*`, `src/drivers/sdcard/` | SPI2 and an SPI-mode SD card driver for read-only FatFs; compiled but not called from `main()` |
| `src/gui/` | Status and menu pages, keyboard polling and debounce (`keyboard.*`), GUI input/output structs (`gui-data.h`) |
| `src/gcode-parser/` | Standalone G/M line parser with optional X/Y coordinates; not wired to `main()` |
| `src/debug/` | SEGGER RTT sources |

## Clocks and pins

`system_clock_init()` configures an 8 MHz HSE and PLL M/N/P/Q = 8/336/2/7. SYSCLK/HCLK = 168 MHz, PCLK1 = 42 MHz, PCLK2 = 84 MHz. The APB prescalers are not 1, so TIM2/3/4/5 are clocked at 84 MHz and TIM1/8 at 168 MHz. All configured PWM and capture counters use 1 µs ticks (`PSC = 83` on APB1 timers, `PSC = 167` on TIM8). SPI1 (APB2) runs at 84/2 = 42 MHz. SPI2 (APB1) starts at 42/128 ≈ 328 kHz and switches to 42/4 = 10.5 MHz after SD initialization. TIM1 and DMA1 are clock-enabled but unused.

| Function | Current pin assignment |
|---|---|
| Spark gate | PA1 = TIM2_CH2 PWM (AF1); PA0 = gate-reference GPIO driven low |
| Feedback | PC6 = TIM8_CH1/TI1 (AF3); capture channel 2 also reads TI1 internally |
| Pump | PA2 = TIM5_CH3 PWM (AF2), 1 kHz, active high |
| X axis | PA8 EN, PA12 DIR, PA11 STEP (GPIO) |
| Y axis | PA8 EN, PA10 DIR, PA9 STEP (GPIO) |
| Wire feeder | PA8 EN, PD12 = TIM4_CH1 STEP |
| Wire brake | PA8 EN, PC9 = TIM3_CH4 STEP |
| HX711 | PB11 VCC, PB12 GND, PB13 DOUT, PB14 SCK |
| ILI9225 | PA4 CS, PA5 SPI1 SCK, PA7 SPI1 MOSI, PA6 RS, PC4 backlight, PC5 reset |
| SD card (SPI2) | PC0 CS (GPIO), PB10 SCK, PC3 MOSI, PC2 MISO (AF5) |
| Keyboard | PE0 start/stop, PE1 left, PB7 down, PB9 up, PB8 right, PB6 center; active low with pull-ups |
| Reserved | PA3 (listed in `core.h`, not configured) |

The keyboard row follows `src/gui/keyboard.cc`; the comment in `core.h` lists a different mapping for PE0/PE1 and PB7–PB9. Check the wiring before changing either.

**PA8 is the shared active-low enable for X, Y, the wire feeder, and the wire brake.** `tension_init()` and each `stepper_driver_t::init()` drive it high, then `tension_start()` and `axis_t::init()` drive it low. After startup nothing deasserts PA8: `tension_stop()` only stops the wire STEP outputs. Check the board wiring before changing the map or assuming any driver can be disabled independently.

## Runtime and timing

- Startup: `HAL_Init()`, `system_clock_init()`, `periphery_init()` (pump off), `tension_init()` + `tension_start()`, `pulse_generator_init()` (including feedback; PWM not started), `gui_init()` (LCD reset and init with about 1.1 s of `HAL_Delay()`), then `motion_controller.init()`. Wire feed runs from boot; erosion and spark PWM are off.
- Main loop order: build `gui_input_t` and call `gui_process()`; dispatch the returned command; queue a manual X/Y jog if motion is idle; `pulse_generator_process()` (a `false` result clears `g_is_enabled`); lock/unlock motion from the erosion flag while the generator is active; `tension_process()`; `motion_controller.process()`; then apply start/stop transitions of `g_is_enabled`.
- Start calls `tension_start()`, `pulse_generator_start()` and unlocks motion. Stop calls `tension_stop()`, `pulse_generator_stop()` and locks motion. Stop does not clear queued or active moves, cancel a step pulse in progress, turn off the pump, or deassert PA8. The pump is controlled only from the GUI.
- **Feedback does not currently gate motion:** `g_is_erosion_active` is never set to `true`, so `pulse_generator_is_erosion_active()` always returns `false` and motion is unlocked whenever the generator runs.
- XY steps are generated in software. Each axis needs at least 50 µs high + 50 µs low per step, and the rate is further limited by how often the main loop runs. Bresenham advances the major axis once per call when both axes are ready. A locked controller still dequeues and starts moves (sets targets and `is_busy()`), but issues no steps. Blocking work in the loop delays steps: full-screen LCD clears on page switches (inside `gui_process()`), HX711 reads with interrupts disabled, and any future SD access.
- Tension: HX711 offset 175000 is subtracted in the driver, then the sign is flipped and negative values are clamped to 0. 20 readings are averaged, including while stopped. While enabled, brake period = 10,000 + (1,200,000 − average) / 255 µs, clamped to 9,000–13,000 µs and changed only when |error| > 100. The feeder is fixed at 10,000 µs (the adjustment is commented out). The brake starts at 11,111 µs. ARR is loaded with the period, so the real period is one tick longer. Displayed tension = |average| / 1700 g.

### GUI and keyboard

- `gui_process()`: if more than 50 ms have passed since the last draw, it renders one batch item and returns `CMD_NONE` without polling keys; otherwise it polls the keyboard (50 ms debounce) and handles input. A full status refresh takes about 12 batches (~0.6 s).
- Pages: STATUS (default) and MENU (one item, "EDM STATUS"; the index cycles 0–1 although only item 0 exists).
- STATUS: start/stop → `CMD_TOOGLE_EROSION`, center → MENU, up/down select Pump/X/Y/T1/T0. These actions require all buttons to be released first. Left/right are level-triggered and emit a command on every non-draw call while held: T0 ±10 µs and T1 ±1 µs per call (they reach their limits almost immediately), X/Y queue ±500-step relative moves whenever motion is idle, and Pump switches on/off.
- `gui_input_t::arc_counter` ("Arc cnt") and `motion_state` are not populated or used; "Arc cnt" always shows 0.
- Displayed values are cached in function-local statics. Returning from MENU redraws labels and the pump state, but EDM/X/Y/T1/T0/debug values reappear only after they change.

### Spark PWM and feedback

- TIM2 PWM mode 1 drives PA1. Generator `t1` is commanded ON time and `t0` is commanded OFF time; defaults are 1 µs and 300 µs. These are not the measured durations on PC6. `pulse_generator_start()` calls `feedback_start()`, then `pulse_generator_update()`, then starts PWM; `pulse_generator_stop()` stops feedback and PWM.
- `pulse_generator_set_t0()` clamps to 200–500 µs and `pulse_generator_set_t1()` clamps to 1–10 µs; both call `pulse_generator_update()`. The update writes `ARR = t1 + t0` and `CCR2 = t1` on TIM2 (ARR preload enabled). The hardware period is `ARR + 1` ticks, one tick longer than the sum used for the reported frequency `1e6 / (t1 + t0)`.
- TIM8 is **not** synchronized to TIM2. It runs in slave reset mode on the falling edge of its own `TI1FP1` input, with `ARR = 999` (overflow after 1 ms without a falling edge) and URS set so slave resets do not raise UIF. CH1 (direct, falling, filter 4) captures the falling-to-falling period into `CCR1`, which the code does not use. CH2 (indirect, rising) captures the low duration into `CCR2`.
- Only the CC2 and update interrupts are enabled (priority 1). `TIM8_CC_IRQHandler` reads `CCR2`, sets spark-active = `low_us < 1`, resets the short-circuit counter, clears overcapture flags without counting them, and writes `low_us` into a 16K-entry `uint32_t` debug ring buffer (64 KiB of RAM). `TIM8_UP_TIM13_IRQHandler` increments the short-circuit counter.
- "Short circuit" means the counter reached 1000: about 1 s of consecutive 1 ms TIM8 overflows with no rising-edge capture, i.e. no feedback edges at all. `pulse_generator_process()` then stops the generator and returns `false`, and `main()` stops erosion. `feedback_start()` clears the counter, the flags and stale captures. HX711 interrupt masking can delay CC2 handling.
- `pulse_generator_process()` tracks the time of the last spark-active poll and clears the erosion flag after 100 ms without a spark; since the flag is never set, this has no effect yet.

### SD card (not wired)

- `diskio.cc` initializes SD v1/v2/MMC cards in SPI mode (CMD0/8/ACMD41/58/16) and reads single or multiple blocks (CMD17/18/12). It implements only `disk_status`, `disk_initialize`, `disk_read` and `disk_ioctl(CTRL_SYNC)`. An `#error` enforces read-only FatFs, 512-byte sectors and 32-bit LBA.
- `ffconf.h`: read-only, `FF_FS_MINIMIZE 1`, LFN with a static buffer, exFAT enabled, code page 437, no RTC, one volume, not reentrant.
- All SD access is blocking with `HAL_GetTick()` timeouts (up to 500 ms for ready, 1 s for init) and would stall XY stepping if called from the main loop.

### G-code parser

- `gcode_parser_t::parse_line(std::string_view)` returns `std::expected<gcode_cmd_t, bool>`. It supports `G0/G1/G28/G90/G91/G92` with optional `X`/`Y` floats and `M0/M2/M3/M5/M7/M8/M9/M30` without arguments. Comments, line numbers, `F` and any other words are errors. `G0/G1/G92` require X or Y; `G28/G90/G91` reject axes. Not called anywhere.

# EDM controller firmware

These notes apply to `firmware/EDM/` in the EDM repository. The target is an STM32F407VE wire EDM controller. The companion UI firmware is in `../UI/`; consult it before changing the serial protocol.

## Build and development

- Before editing any files, show the proposed diff in chat and wait for explicit user approval. If the proposed changes differ from the approved diff, show the revised diff and wait for approval again.
- Run commands from `firmware/EDM/`. Build with `pio run -e stm32_f407_jlink`.
- `platformio.ini` is the source of truth: `ststm32`, `black_f407ve`, STM32Cube HAL, ARM GCC 14.2.1, `gnu++23`, and `HSE_VALUE=8000000U`. The G-code parser uses `std::expected`, so do not lower the C++ standard. The VS Code C/C++ configuration is not the build configuration.
- Upload and debug use J-Link. `pio run -e stm32_f407_jlink -t upload` writes to hardware; use it only when flashing is requested.
- `test/` contains only the PlatformIO placeholder. A successful build does not verify pin assignments, timing, or behavior on the machine.
- Follow the existing hand-written HAL initialization and cooperative `*_process()` patterns. Put vector handlers in `src/isr.cc` with C linkage.

## Source map

| Path | Responsibility |
|---|---|
| `src/main.cpp` | Entry point, clock setup, subsystem startup and main loop |
| `src/core.{h,cpp}` | Shared HAL includes/helpers and `HAL_GetTickUs()` derived from SysTick |
| `src/isr.cc` | HardFault, SysTick (`HAL_IncTick`), USART2 and DMA1 Stream 6 handlers |
| `src/pulse-generator/` | Spark PWM, TIM8 input capture, erosion detection |
| `src/feed-controller/` | Wire feeder/brake PWM, HX711 tension control via `tension_*` |
| `src/drivers/stepper_driver.*` | Polled GPIO STEP/DIR/EN driver |
| `src/kinematics/` | XY axes, positions in steps, 64-entry move queue, Bresenham stepping |
| `src/gcode-parser/` | Standalone G/M line parser with optional X/Y coordinates; not wired to `main()` |
| `src/telemetry/` | Binary serial link, TX DMA and byte-at-a-time RX interrupts |
| `lib/HX711/` | Bit-banged load-cell ADC driver; `read()` masks interrupts during transfer |

## Clocks and pins

`system_clock_init()` configures an 8 MHz HSE and PLL M/N/P/Q = 8/336/2/7. SYSCLK/HCLK = 168 MHz, PCLK1 = 42 MHz, PCLK2 = 84 MHz. The APB prescalers are not 1, so TIM2/3/4 are clocked at 84 MHz and TIM1/8 at 168 MHz. The configured PWM and capture counters use 1 µs ticks (`PSC = 83` on APB1, `PSC = 167` on TIM8). TIM1 is clock-enabled but does not generate XY steps in the current code.

| Function | Current pin assignment |
|---|---|
| Spark gate | PA1 = TIM2_CH2 PWM; PA0 = gate-reference GPIO driven low |
| Feedback | PC6 = TIM8_CH1/TI1; capture channel 2 also reads TI1 internally |
| X axis | PA8 EN, PA12 DIR, PA11 STEP (GPIO) |
| Y axis | PA8 EN, PA10 DIR, PA9 STEP (GPIO) |
| Wire feeder | PD11 EN, PD12 = TIM4_CH1 STEP |
| Wire brake | PA8 EN, PC9 = TIM3_CH4 STEP |
| HX711 | PB11 VCC, PB12 GND, PB13 DOUT, PB14 SCK |
| Controller UART | PA2 TX, PA3 RX, USART2 |

**PA8 is shared by X, Y, and the wire brake in the firmware.** These active-low enables are not independent. Check the board wiring before changing the map or assuming one subsystem can disable its driver without affecting the others.

## Runtime and timing

- Startup: `HAL_Init()`, `system_clock_init()`, telemetry initialization (arms RX), tension initialization and start, pulse-generator initialization (also initializes feedback), then motion initialization.
- Main loop: `pulse_generator_process()` updates the erosion state; that state gates new XY steps via `motion_controller.lock()` / `unlock()`. Then the loop processes tension, motion, and changes to `g_is_enabled`. The motion lock does not cancel a pulse already in progress or power down the drivers.
- The telemetry TX, received-command handling, and connection-loss shutdown block in `main.cpp` is currently commented out. There is no active RX path setting `g_is_enabled`, which starts `false`; spark PWM is not started by the normal boot path, but tension is started explicitly.
- XY software step timing depends on how often the main loop calls `process()`, not on a timer PWM channel. Keep blocking work out of this loop and account for HX711 interrupt masking when adding real-time work.
- Before enabling jog commands, verify relative moves: `start_new_motion()` tests `motion.ABSOLUTE` (the zero-valued enum constant) instead of comparing `motion.type`, so it currently treats even absolute commands as relative.
- Tension control averages 20 readings, uses an offset of 175000 and a scale of 1700 bins/g, and adjusts brake period with a proportional rule around a 1,200,000-bin target. The feeder adjustment is commented out.

### Spark PWM and feedback

- TIM2 PWM mode 1 drives PA1. Generator `t1` is commanded ON time and `t0` is commanded OFF time; defaults are 1 µs and 300 µs. These are not the measured durations on PC6. `pulse_generator_start()` enables feedback before starting PWM.
- The current code writes `ARR = t1 + t0` and `CCR2 = t1` on TIM2. The hardware period is `ARR + 1` ticks, so the actual period is one tick longer than the sum used for the reported frequency. Also review `pulse_generator_set_t1_us(t1, t0)` before wiring it to commands: it currently uses `std::min` (not lower-bound clamping), and zero values can lead to division by zero in the update function.
- TIM8 is **not** synchronized to TIM2. It runs in slave reset mode on the falling edge of its own `TI1FP1` input. A fall captures the falling-to-falling interval into TIM8 `CCR1` and resets `CNT`; the next rise captures the low duration into TIM8 `CCR2`. `CCR2` retains its previous value until another capture. `CCR1` and `CCR2` are not an atomic pair.
- `feedback_read()` returns `{CNT, CCR2}` without checking capture freshness. `pulse_generator_process()` flags active erosion when `CNT > 1000` or `CCR2 < 1`, increments its counter on each matching poll (not each pulse), and clears the state after more than 100 ms without a matching poll. TIM8 wraps after 65.536 ms without a reset; `CNT` alone is not a latched missing-signal detector. Check start-up validity, stale captures and wraparound before relying on feedback for a fault decision.

## Telemetry wire format

USART2 runs at 9600 baud, 8N1, with TX on DMA1 Stream 6 / Channel 4. When called, `telemetry_process()` attempts TX at 50 ms intervals if DMA is ready and checks RX progress roughly every 500 ms. It is not currently called by `main()`.

Both directions use `0xAA` at the start and `0xDD` at the end. All 16-bit fields are big-endian. The checksum is the 16-bit sum of payload bytes, excluding both markers and the checksum itself.

| Direction | Total | Layout (zero-based byte indices) |
|---|---:|---|
| EDM → UI | 24 bytes | `0` start; `1` EDM status; `2` step state; `3–4` frequency; `5–6` arc counter; `7–8` tension; `9–10` feeder period; `11–12` brake period; `13–14` T1; `15–16` T0; `17–18` X; `19–20` Y; `21–22` checksum; `23` stop |
| UI → EDM | 10 bytes | `0` start; `1` command; `2` EDM status; `3–4` T0; `5–6` T1; `7–8` checksum; `9` stop |

EDM X/Y positions are `int32_t` internally and the wire fields are signed 16-bit. On both sides the buffers and checksum lengths depend on `sizeof` of the message structs even though encoding/decoding is explicit. If the protocol changes, check offsets, sizes and checksums on both sides (`src/telemetry/` and `../UI/src/telemetry.*`), plus the consumers. Do not assume the serial monitor rate in `platformio.ini` is the device link rate.

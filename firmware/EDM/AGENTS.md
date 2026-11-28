# EDM controller firmware

These notes apply to `firmware/EDM/` in the EDM repository. The target is an STM32F407VE wire EDM controller with a local display and keyboard. The former companion firmware remains in `../UI/`, but this controller no longer uses the serial telemetry link.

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
| `src/isr.cc` | HardFault and SysTick (`HAL_IncTick`) handlers |
| `src/pulse-generator/` | Spark PWM, TIM8 input capture, erosion detection |
| `src/feed-controller/` | Wire feeder/brake PWM, HX711 tension control via `tension_*` |
| `src/drivers/stepper_driver.*` | Polled GPIO STEP/DIR/EN driver |
| `src/drivers/ILI9225/`, `src/drivers/periph/spi1.*` | LCD driver and blocking SPI1 transport (21 MHz) |
| `src/gui/` | Local status, movement and menu pages; keyboard polling and debounce; GUI inputs and commands |
| `src/kinematics/` | XY axes, positions in steps, 64-entry move queue, Bresenham stepping |
| `src/gcode-parser/` | Standalone G/M line parser with optional X/Y coordinates; not wired to `main()` |
| `lib/HX711/` | Bit-banged load-cell ADC driver; `read()` masks interrupts during transfer |

## Clocks and pins

`system_clock_init()` configures an 8 MHz HSE and PLL M/N/P/Q = 8/336/2/7. SYSCLK/HCLK = 168 MHz, PCLK1 = 42 MHz, PCLK2 = 84 MHz. The APB prescalers are not 1, so TIM2/3/4 are clocked at 84 MHz and TIM1/8 at 168 MHz. The configured PWM and capture counters use 1 µs ticks (`PSC = 83` on APB1, `PSC = 167` on TIM8). TIM1 is clock-enabled but does not generate XY steps in the current code.

| Function | Current pin assignment |
|---|---|
| Spark gate | PA1 = TIM2_CH2 PWM; PA0 = gate-reference GPIO driven low |
| Feedback | PC6 = TIM8_CH1/TI1; capture channel 2 also reads TI1 internally |
| X axis | PA8 EN, PA12 DIR, PA11 STEP (GPIO) |
| Y axis | PA8 EN, PA10 DIR, PA9 STEP (GPIO) |
| Wire feeder | PA8 EN, PD12 = TIM4_CH1 STEP |
| Wire brake | PA8 EN, PC9 = TIM3_CH4 STEP |
| HX711 | PB11 VCC, PB12 GND, PB13 DOUT, PB14 SCK |
| ILI9225 | PA4 CS, PA5 SPI1 SCK, PA7 SPI1 MOSI, PA6 RS, PC4 backlight, PC5 reset |
| Keyboard | PE1 start/stop, PE0 left, PB9 down, PB8 up, PB7 right, PB6 center; active low with pull-ups |

**PA8 is the shared active-low enable for X, Y, the wire feeder, and the wire brake.** `tension_stop()` stops both wire STEP outputs without deasserting PA8. Check the board wiring before changing the map or assuming any driver can be disabled independently.

## Runtime and timing

- Startup: `HAL_Init()`, `system_clock_init()`, tension initialization and start, pulse-generator initialization (including feedback), `gui_init()`, then motion initialization. Wire feed starts at boot; spark PWM does not.
- Main loop: process spark feedback, tension, motion, and the GUI, then handle GUI commands and enable/disable transitions. Feedback gates new XY steps only while the generator is active. Stopping erosion stops the generator and wire PWM and locks motion until the next start. The lock does not cancel a pulse already in progress, clear queued moves, or power down drivers.
- `gui_process()` polls six buttons with a 50 ms debounce and renders each page in small batches. Status and menu actions require a new press after all buttons were released; the movement page uses held directions to request 1,000-step relative moves when motion is idle. `main()` samples start/stop and T0/T1 commands at roughly 500 ms intervals without queuing them, so a press event can be missed.
- XY software step timing depends on how often the main loop calls `process()`, not on a timer PWM channel. Account for blocking LCD transfers (especially page clears) and HX711 interrupt masking when changing the loop.
- Tension control averages 20 readings, uses an offset of 175000 and a scale of 1700 bins/g, and adjusts brake period with a proportional rule around a 1,200,000-bin target. The feeder adjustment is commented out.

### Spark PWM and feedback

- TIM2 PWM mode 1 drives PA1. Generator `t1` is commanded ON time and `t0` is commanded OFF time; defaults are 1 µs and 300 µs. These are not the measured durations on PC6. `pulse_generator_start()` enables feedback before starting PWM.
- `pulse_generator_set_t0()` clamps to 200–500 µs and `pulse_generator_set_t1()` clamps to 1–10 µs; both call `pulse_generator_update()`. The update writes `ARR = t1 + t0` and `CCR2 = t1` on TIM2. The hardware period is `ARR + 1` ticks, one tick longer than the sum used for the reported frequency.
- TIM8 is **not** synchronized to TIM2. It runs in slave reset mode on the falling edge of its own `TI1FP1` input. A fall captures the falling-to-falling interval into TIM8 `CCR1` and resets `CNT`; the next rise captures the low duration into TIM8 `CCR2`. `CCR2` retains its previous value until another capture. `CCR1` and `CCR2` are not an atomic pair.
- `feedback_read()` returns `{CNT, CCR2}` without checking capture freshness. `pulse_generator_process()` flags active erosion when `CNT > 1000` or `CCR2 < 1` and clears the state after more than 100 ms without a matching poll. TIM8 wraps after 65.536 ms without a reset; `CNT` alone is not a latched missing-signal detector. Check start-up validity, stale captures and wraparound before relying on feedback for a fault decision.

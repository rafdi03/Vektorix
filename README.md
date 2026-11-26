# Vektorix — Engineering Calculator

Vektorix is a desktop scientific/engineering calculator built with **C++20**, **Dear ImGui**, **ImPlot**, **ImPlot3D**, and **GLFW**. It targets hardware/firmware R&D workflows: power electronics, embedded systems, PCB design, RF, and control systems.

## Highlights

- **76 electrical/engineering calculators** grouped into 11 categories (Power, Ohm's Law, Battery & Energy, Embedded, Sensor & ADC, PCB Design, Thermal, Power Electronics, Control System, Radio & RF, Components).
- **Domain Coloring 4D** — complex function visualization with pan/zoom/hover.
- **3D Surface Plot** — ImPlot3D v0.5 with presets, animation, and robust z-limits.
- **Electrical tab** — dynamic, data-driven calculator UI: grouped dropdown selector, per-formula inputs, DC / AC 1-phase / AC 3-phase with power factor, formula display, engineering notation, Copy (plain / C / Python), history, and favorites (pinned).
- **Embedded tab** — binary/octal/hex/decimal converter, interactive bit-field visualizer, IEEE-754 Float32 → Hex, two's complement, UART Baud Rate register (BRR) with error %.
- **High precision** — `double` (64-bit) throughout, up to 10 significant digits.

## Screenshots

> _Add screenshots here: `docs/screenshots/electrical.png`, `domain_coloring.png`, `surface3d.png`._

## Build

Requirements: CMake 3.16+, a C++20 compiler (MinGW-w64 / MSVC), and an internet connection for FetchContent (GLFW, ImGui, ImPlot, ImPlot3D).

```bash
cmake -B build
cmake --build build
```

Binaries are produced in `build/`:
- `Vektorix.exe` — main application
- `VektorixCoreTests.exe` — core unit tests
- `VektorixValidationTests.exe` — validation tests

Run tests:
```bash
cd build
./VektorixCoreTests.exe
./VektorixValidationTests.exe
```

## Architecture

- `src/core/electrical.hpp` — `Vektorix::ElectricalCalc` namespace: pure math functions returning `CalcResult{value, unit, formula, note, ...}` plus a data-driven `CalculatorSpec` registry (`calculatorSpecs()`). New calculators only require appending an entry; `main.cpp` needs no changes.
- `src/core/calc_result.hpp` — shared `CalcResult` and `fmtNumber`.
- `src/core/rf_math.hpp` — RF helpers (`Vektorix::RFCalc`).
- `src/core/embedded_qalculate.hpp` — bitwise/unit-conversion engine and `EmbeddedCalc` (IEEE-754, two's complement, UART BRR).
- `src/main.cpp` — ImGui UI, tabs, rendering.
- `tests/core_tests.cpp` — core unit tests (76+ assertions).

## Example: IPC-2221 Trace Width

Input: 2 A, 10 °C rise, 1 oz copper, external layer → **0.781 mm** (30.8 mils). The implementation follows the standard IPC-2221 formula `A = (I/(k·ΔT^0.44))^(1/0.725)`, `W = A/(oz·1.378)`, with `k = 0.048` (external) / `0.024` (internal).

## Physics corrections noted during development

- **IPC-2221 trace width**: a draft estimate of ~47 mils was wrong; the standard formula gives ~30.8 mils (0.781 mm) for 2 A / 10 °C / 1 oz.
- **Steinhart-Hart NTC**: the initial coefficient set yielded 25.11 °C at 10 kΩ; replaced with a standard set yielding 24.9997 °C.
- **RC low-pass cutoff**: output in Hz (not kHz) to avoid misreading.
- **Microstrip inductance**: replaced an incorrect `0.2·(ln(2h/w)+0.5)` (0.24 nH/inch) with the physical `Z0·√Er_eff/11.8` model (~9.1 nH/inch, ~140 ps/inch).

## License

Personal/R&D tool. Add your preferred license here.
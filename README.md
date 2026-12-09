# Vektorix — Engineering Calculator

Vektorix is a desktop scientific/engineering calculator built with **C++20**, **Dear ImGui**, **ImPlot**, **ImPlot3D**, and **GLFW**. It targets hardware/firmware R&D workflows: power electronics, embedded systems, PCB design, RF, and control systems.

---

## Download & Install (Windows)

Ready-to-use Windows packages (standalone, zero dependencies, no CMD window) are available on [**GitHub Releases (v0.2.0)**](https://github.com/rafdi03/Vektorix/releases/latest):

- **Windows Installer (`Vektorix-Setup-0.2.0.zip` / `Vektorix-Setup-0.2.0.exe`):** Extract the ZIP, run `Vektorix-Setup-0.2.0.exe`, and click **Next → Install**. Installs per-user (no admin prompt required) with Desktop & Start Menu shortcuts and a standard Windows Uninstaller.
- **Portable Edition (`Vektorix-Portable-0.2.0.zip`):** Extract the ZIP anywhere and double-click `Vektorix.exe` to launch immediately with zero installation.

> **Windows SmartScreen note:** Since open-source builds are unsigned, Windows may display *"Windows protected your PC"* on the first launch. Click **More info → Run anyway** to proceed.

---

## Highlights

- **76 electrical/engineering calculators** grouped into 11 categories:
  - Power
  - Ohm's Law
  - Battery & Energy
  - Embedded
  - Sensor & ADC
  - PCB Design
  - Thermal
  - Power Electronics
  - Control System
  - Radio & RF
  - Components

- **Domain Coloring 4D**
  - Complex function visualization with pan, zoom, and hover inspection.

- **3D Surface Plot**
  - Built with ImPlot3D v0.5.
  - Presets, animation, and robust z-axis limits.

- **Electrical Tab**
  - Dynamic data-driven calculator UI.
  - Grouped dropdown selector.
  - Per-formula inputs.
  - DC / AC 1-Phase / AC 3-Phase calculations.
  - Power factor support.
  - Formula display.
  - Engineering notation formatting.
  - Copy as Plain Text / C++ / Python.
  - History and Favorites (Pinned).

- **Embedded Tab**
  - Binary / Octal / Decimal / Hex converter.
  - Interactive bit-field visualizer.
  - IEEE-754 Float32 ↔ Hex converter.
  - Two's complement calculator.
  - UART BRR calculator with baud-rate error (%).

- **High Precision**
  - Uses 64-bit `double` precision throughout.
  - Up to 10 significant digits.

---

## Screenshots

<p align="center">
  <img src="https://github.com/user-attachments/assets/6bfc5449-af97-4010-8dfb-f48807e447f2" width="45%" alt="Electrical Calculator">
  <img src="https://github.com/user-attachments/assets/8c91e756-c2ba-4fb5-b403-afbe90303499" width="45%" alt="Embedded Tools">
</p>

<p align="center">
  <img src="https://github.com/user-attachments/assets/b246562b-586c-4ef2-bd77-cffb20247f8e" width="45%" alt="3D Surface Plot">
  <img src="https://github.com/user-attachments/assets/55c243cc-3aa1-4fae-b990-2fa74cfa97b7" width="45%" alt="Domain Coloring">
</p>

---

## Build

### Requirements

- CMake 3.16+
- C++20 compiler (MSVC or MinGW-w64)
- Internet connection for FetchContent dependencies

Dependencies loaded automatically:

- GLFW
- Dear ImGui
- ImPlot
- ImPlot3D

### Build Commands

```bash
cmake -B build
cmake --build build
```

### Generated Binaries

Inside `build/`:

- `Vektorix.exe` — Main application
- `VektorixCoreTests.exe` — Core unit tests
- `VektorixValidationTests.exe` — Validation tests

### Run Tests

```bash
cd build

./VektorixCoreTests.exe
./VektorixValidationTests.exe
```

---

## Architecture

### Core Engine

#### `src/core/electrical.hpp`

Contains:

- `Vektorix::ElectricalCalc`
- Pure mathematical functions
- Returns:

```cpp
CalcResult{
    value,
    unit,
    formula,
    note
}
```

Includes a data-driven `CalculatorSpec` registry.

Adding a new calculator only requires registering a new specification. No UI modifications in `main.cpp` are needed.

#### `src/core/calc_result.hpp`

Shared result object and formatting utilities:

```cpp
CalcResult
fmtNumber()
```

#### `src/core/rf_math.hpp`

RF helper functions:

```cpp
Vektorix::RFCalc
```

#### `src/core/embedded_qalculate.hpp`

Embedded calculation engine:

- Unit conversions
- Bitwise calculations
- IEEE-754 conversion
- Two's complement
- UART BRR calculations

#### `src/main.cpp`

Responsible for:

- ImGui application
- Rendering
- Tabs
- Plot integration
- Application workflow

#### `tests/core_tests.cpp`

Contains 76+ validation assertions covering electrical and engineering calculators.

---

## Example Calculation

### IPC-2221 Trace Width

**Input**

- Current: 2 A
- Temperature Rise: 10 °C
- Copper Weight: 1 oz
- Layer: External

**Result**

```text
0.781 mm
30.8 mil
```

Formula:

```text
A = (I / (k · ΔT^0.44))^(1/0.725)

W = A / (oz · 1.378)
```

Where:

```text
k = 0.048  (external layer)
k = 0.024  (internal layer)
```

Based on the IPC-2221 standard.

---

## Physics Corrections During Development

### IPC-2221 Trace Width

A draft estimate of approximately:

```text
47 mil
```

was incorrect.

The IPC-2221 formula gives:

```text
30.8 mil
(0.781 mm)
```

for:

```text
2 A
10 °C rise
1 oz copper
```

---

### Steinhart-Hart NTC

An initial coefficient set produced:

```text
25.11 °C
```

at:

```text
10 kΩ
```

The coefficients were replaced with a standard set yielding:

```text
24.9997 °C
```

---

### RC Low-Pass Cutoff

Output values are displayed in:

```text
Hz
```

instead of kHz to avoid interpretation errors.

---

### Microstrip Inductance

An incorrect approximation:

```text
0.2 · (ln(2h/w) + 0.5)
```

produced approximately:

```text
0.24 nH/in
```

This was replaced with the physically consistent model:

```text
Z0 · √εeff / 11.8
```

yielding approximately:

```text
9.1 nH/in
140 ps/in
```

---

## License

Personal R&D tool.

Consider adding one of the following licenses:

- MIT License
- BSD 3-Clause
- Apache 2.0
- GPLv3

depending on intended distribution and contribution model.

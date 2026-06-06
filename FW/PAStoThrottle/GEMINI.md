# Gemini E-Bike PAS to Throttle Project

This file tracks the development progress, context, and goals for the Arduino Nano R4-based PAS-to-Throttle converter project.

## Project Overview

The goal is to create a responsive and intuitive e-bike controller that translates a simple PAS (Pedal Assist Sensor) signal into a smooth throttle output, mimicking the feel of a more expensive torque sensor.

### Hardware

*   **MCU:** Arduino Nano R4 (Renesas)
*   **Output:** 12-bit DAC on Pin A0 for throttle signal.
*   **Inputs:**
    *   14-magnet PAS sensor on Pin D2.
    *   Control buttons on Pins D3, D4, D5.
*   **Protection:** External pull-ups and TVS diodes on inputs.

### Core Logic

*   **Input Processing:** Reads pulses from the PAS sensor.
*   **Signal Smoothing:** A 100Hz time-based loop (10ms) populates a 100-sample moving average buffer, creating a 1-second rolling window to calculate cadence.
*   **Output Generation:** A ramped 12-bit analog signal (0-4095) is sent to the motor controller's throttle input.

### Features

*   **4 Assist Levels:** User-selectable levels of pedal assistance.
*   **Calibration Mode:** Activated by holding "Up" and "Down" buttons.
*   **Walk Mode:** Activated by holding the "OK" button.
*   **Telemetry:** Serial Plotter output for debugging and visualization.

## Development Goals

1.  **Code Refinement:** The initial codebase is in a single `src/main.cpp` file. We will look into refactoring this into a more modular, object-oriented structure (e.g., classes for `PAS`, `Throttle`, `UI`).
2.  **Advanced Signal Processing:** Explore alternatives to the simple moving average (SMA) filter to improve throttle responsiveness and achieve a more "torque-sensor-like" feel. Potential techniques include:
    *   Exponential Moving Average (EMA)
    *   Low-pass filters
    *   PID controller concepts for cadence tracking.
3.  **Feature Enhancement:** Add or refine features as needed.

This document will be updated as the project evolves.

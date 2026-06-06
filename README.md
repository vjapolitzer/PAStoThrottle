# PAS to Throttle Converter

An Arduino Nano R4-based controller that converts a cadence-based PAS (Pedal Assist Sensor) signal into a smooth throttle output, giving a more responsive, torque-sensor-like feel on an e-bike without replacing the sensor hardware.

## How it works

The PAS sensor produces pulses as you pedal — 14 per revolution on the supported sensor. The firmware measures pulse intervals to calculate cadence (RPM) in real time, applies asymmetric EMA smoothing to produce a natural acceleration/deceleration feel, and drives a 12-bit DAC output that feeds directly into the motor controller's throttle input.

## Features

- **7 assist levels** (0 = off, 1–6 = eco through overdrive) with RGB LED color coding
- **Cadence-to-throttle mapping** with configurable min/max RPM and power scale per level
- **Asymmetric EMA smoothing** — fast attack, slow decay for a natural pedal feel
- **Walk mode** — hold OK button for a low-speed assist output
- **Calibration mode** — trim the throttle floor (minDAC) live and save to EEPROM
- **Serial plotter telemetry** for tuning

## Hardware

| Component | Detail |
|-----------|--------|
| MCU | Arduino Nano R4 (Renesas RA4M1) |
| Throttle output | 12-bit DAC on pin A0 |
| PAS input | 14-magnet sensor on pin D2 (interrupt-driven) |
| Buttons | Up D4 / Down D3 / OK D5 |
| Protection | External pull-ups and TVS diodes on all inputs |

## Repository structure

```
PCB/   KiCad schematic and PCB layout
FW/    PlatformIO firmware (Arduino framework)
```

## Firmware

The firmware is a PlatformIO project targeting the `nano_r4` board. Open `FW/PAStoThrottle/` in VS Code with the PlatformIO extension, or build from the CLI:

```bash
cd FW/PAStoThrottle
pio run
pio run --target upload
```

### Button controls

| Action | Effect |
|--------|--------|
| Up / Down press | Change assist level |
| Hold OK (1 s) | Walk mode (active while held) |
| Hold Up + Down (2 s) | Enter calibration mode |
| In calibration: Up / Down | Adjust throttle floor ±10 DAC counts |
| In calibration: Hold OK (2 s) | Save to EEPROM and exit |

## PCB

The KiCad project lives in `PCB/PAStoThrottle/`. It uses the [arduino-kicad-library](https://github.com/Alarm-Siren/arduino-kicad-library) (included, CC-BY-SA-4.0) for the Nano R4 footprint and symbol. Fabrication outputs (gerbers, BOM, pick-and-place) are in `PCB/PAStoThrottle/production/`.

## License

MIT — see [LICENSE](LICENSE).

# Virtual Industrial Temperature Monitoring & Alarm Controller (ESP32)

A zero-cost virtual industrial temperature controller built in **Wokwi (ESP32 + Embedded C++)** with hysteresis alarm control, sensor-fault handling, debounced setpoint adjustment, flicker-free 16×2 I²C LCD display, an optional simulated PID thermal-plant mode, and a Python JSON/CSV telemetry logger.

## Features
- Non-blocking `millis()` sampling (2 s interval) and 50 ms falling-edge button debouncing
- Operator-adjustable setpoint (`20°C–60°C`, `1°C` step) on GPIO 25/26 with `INPUT_PULLUP`
- Dynamic `2°C` hysteresis band (`ON >= SP`, `OFF <= SP - 2°C`) to prevent relay/alarm chattering
- Separate sensor-fault state (`isnan()` validation + software fault-injection flag)
- Distinct visual and audible alarms: Red LED + 2 kHz (high temp), Yellow LED + 1 kHz (sensor fault)
- Flicker-free 16×2 I²C LCD formatting (fixed-width `snprintf` rows, no `lcd.clear()`)
- Optional Serial commands: `P` toggles simulated PID thermal-plant mode, `+`/`-` adjusts setpoint
- Structured JSON Serial telemetry parsed by `python_monitor.py` into CSV logs

## Pin Configuration (ESP32 DevKit)
| ESP32 GPIO | Component | Function |
| :--- | :--- | :--- |
| GPIO 15 | DHT22 DATA | Temperature & humidity sensor |
| GPIO 2 | Red LED (220 Ω) | High-temperature alarm |
| GPIO 4 | Piezo Buzzer | Audible alarm (2 kHz / 1 kHz) |
| GPIO 18 | Yellow LED (220 Ω) | Sensor fault indication |
| GPIO 21 | LCD SDA | I²C data |
| GPIO 22 | LCD SCL | I²C clock |
| GPIO 25 | Push button UP | Increase setpoint (`INPUT_PULLUP` → GND) |
| GPIO 26 | Push button DOWN | Decrease setpoint (`INPUT_PULLUP` → GND) |

## Limitations
- Virtual prototype running simulated DHT22 readings and a first-order thermal plant model (not a certified industrial controller or physical PT100/RS-485 device).
- Software `SIMULATE_SENSOR_FAULT` verifies the invalid-reading branch; it does not validate physical wire-break detection.

# Verification Test Cases

Record your **actual observed Wokwi results** in the last column before committing to GitHub.

| ID | Test Case | Expected Result | Observed Result |
| :--- | :--- | :--- | :--- |
| T1 | Startup at 24°C | LCD shows `T:24.0C`, `SP:35C`, `NORMAL`; LEDs & buzzer OFF | *Pending Wokwi run* |
| T2 | Press UP once | Setpoint changes immediately to `36C` | *Pending Wokwi run* |
| T3 | Press DOWN once | Setpoint changes immediately to `34C` | *Pending Wokwi run* |
| T4 | Repeated DOWN at 20°C | Clamps at `SP:20C` | *Pending Wokwi run* |
| T5 | Repeated UP at 60°C | Clamps at `SP:60C` | *Pending Wokwi run* |
| T6 | Set `SP:30C`, slide DHT22 to `30.0°C` | Red LED ON, 2 kHz buzzer, LCD `HI-ALARM` | *Pending Wokwi run* |
| T7 | Slide DHT22 to `29.0°C` | Alarm **stays ON** (hysteresis hold) | *Pending Wokwi run* |
| T8 | Slide DHT22 to `28.0°C` | Alarm turns **OFF**, LCD `NORMAL` | *Pending Wokwi run* |
| T9 | `SIMULATE_SENSOR_FAULT = true` | Yellow LED ON, 1 kHz buzzer, LCD `FAULT` | *Pending Wokwi run* |
| T10 | Send `P` in Serial Monitor | Switches to `PID` mode; `PV` approaches `SP` | *Pending Wokwi run* |

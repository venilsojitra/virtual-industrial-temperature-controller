# Planned Modbus Register Map (Level 2 Reference)

| Register | Type | Description | Scaling |
| :--- | :--- | :--- | :--- |
| 40001 | Holding | Process Temperature | `×10` (°C) |
| 40002 | Holding | Relative Humidity | `×10` (%RH) |
| 40003 | Holding | Temperature Setpoint | `×10` (°C) |
| 40004 | Holding | Alarm Status (`0` = Normal, `1` = High Temp) | Integer |
| 40005 | Holding | Sensor Fault Status (`0` = OK, `1` = Fault) | Integer |
| 40006 | Holding | Control Output (`0–100%` in PID mode) | `×10` (%) |

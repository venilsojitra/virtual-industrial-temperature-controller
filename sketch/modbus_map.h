// Status bitmasks
#ifndef STATUS_ALARM
#define STATUS_ALARM        (1U << 0)
#endif
#ifndef STATUS_SENSOR_FAULT
#define STATUS_SENSOR_FAULT (1U << 1)
#endif

// Input Register (IR) addresses
#ifndef IR_TEMPERATURE_X10
#define IR_TEMPERATURE_X10  0
#endif
#ifndef IR_SETPOINT_X10
#define IR_SETPOINT_X10     1
#endif
#ifndef IR_STATUS
#define IR_STATUS           2
#endif
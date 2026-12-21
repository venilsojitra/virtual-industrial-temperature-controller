#include <WiFi.h>
#include <ModbusIP_ESP8266.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <math.h>
#include <stdio.h>
#include "modbus_map.h"

// ---------------- Wi-Fi & Modbus TCP Config ----------------
constexpr bool ENABLE_MODBUS_TCP = false;
constexpr char WIFI_SSID[]       = "Wokwi-GUEST";
constexpr char WIFI_PASSWORD[]   = "";
constexpr unsigned long WIFI_RETRY_MS = 5000;

ModbusIP mb;

// ---------------- Pin Configuration ----------------
constexpr int DHT_PIN         = 15;
constexpr int RED_LED_PIN     = 2;
constexpr int BUZZER_PIN      = 4;
constexpr int YELLOW_LED_PIN  = 18;
constexpr int LCD_SDA_PIN     = 21;
constexpr int LCD_SCL_PIN     = 22;
constexpr int BUTTON_UP_PIN   = 25;
constexpr int BUTTON_DOWN_PIN = 26;

// ---------------- Sensor & LCD Config ----------------
#define DHT_TYPE DHT22
DHT dht(DHT_PIN, DHT_TYPE);

constexpr uint8_t LCD_ADDRESS = 0x27;
constexpr uint8_t LCD_COLS    = 16;
constexpr uint8_t LCD_ROWS    = 2;
LiquidCrystal_I2C lcd(LCD_ADDRESS, LCD_COLS, LCD_ROWS);

// ---------------- Timing & Control Constants ----------------
constexpr unsigned long SAMPLE_INTERVAL_MS = 2000;
constexpr unsigned long DEBOUNCE_MS        = 50;

constexpr float SETPOINT_STEP   = 1.0f;
constexpr float MIN_SETPOINT    = 20.0f;
constexpr float MAX_SETPOINT    = 60.0f;
constexpr float HYSTERESIS_BAND = 2.0f;

constexpr bool SIMULATE_SENSOR_FAULT = false;

// ---------------- Optional PID Simulation ----------------
bool pidMode       = false;
float kp           = 4.0f;
float ki           = 0.35f;
float kd           = 1.2f;
float pidIntegral  = 0.0f;
float pidPrevError = 0.0f;
float pidOutputPct = 0.0f;
float simPlantTemp = 28.0f;

// ---------------- State Variables ----------------
float setpoint     = 35.0f;
float lastTemp     = NAN;
float lastHumidity = NAN;
bool alarmActive   = false;
bool sensorFault   = false;

unsigned long lastSampleMs    = 0;
unsigned long lastWifiRetryMs = 0;

struct ButtonState {
  int pin;
  bool stableReading;
  bool lastRawReading;
  unsigned long lastChangeMs;
};

ButtonState btnUp   = { BUTTON_UP_PIN, HIGH, HIGH, 0 };
ButtonState btnDown = { BUTTON_DOWN_PIN, HIGH, HIGH, 0 };

// ---------------- Helper Functions ----------------
bool wasButtonPressed(ButtonState &btn) {
  bool raw = digitalRead(btn.pin);

  if (raw != btn.lastRawReading) {
    btn.lastChangeMs = millis();
    btn.lastRawReading = raw;
  }

  if ((millis() - btn.lastChangeMs) >= DEBOUNCE_MS) {
    if (raw != btn.stableReading) {
      btn.stableReading = raw;
      if (btn.stableReading == LOW) {
        return true;
      }
    }
  }
  return false;
}

void updateAlarmLogic(float temperature) {
  float alarmOffTemp = setpoint - HYSTERESIS_BAND;

  if (!alarmActive && temperature >= setpoint) {
    alarmActive = true;
  } else if (alarmActive && temperature <= alarmOffTemp) {
    alarmActive = false;
  }
}

void updateOutputs() {
  if (sensorFault) {
    digitalWrite(RED_LED_PIN, alarmActive ? HIGH : LOW);
    digitalWrite(YELLOW_LED_PIN, HIGH);
    tone(BUZZER_PIN, 1000);
  } else if (alarmActive) {
    digitalWrite(RED_LED_PIN, HIGH);
    digitalWrite(YELLOW_LED_PIN, LOW);
    tone(BUZZER_PIN, 2000);
  } else {
    digitalWrite(RED_LED_PIN, LOW);
    digitalWrite(YELLOW_LED_PIN, LOW);
    noTone(BUZZER_PIN);
  }
}

void updateModbusRegisters() {
  if (!ENABLE_MODBUS_TCP) return;

  uint16_t tempReg = 0;
  if (!sensorFault && !isnan(lastTemp)) {
    tempReg = static_cast<uint16_t>(lroundf(lastTemp * 10.0f));
  }

  uint16_t spReg = static_cast<uint16_t>(lroundf(setpoint * 10.0f));

  uint16_t statusReg = 0;
  if (alarmActive) statusReg |= STATUS_ALARM;
  if (sensorFault) statusReg |= STATUS_SENSOR_FAULT;

  mb.Ireg(IR_TEMPERATURE_X10, tempReg);
  mb.Ireg(IR_SETPOINT_X10, spReg);
  mb.Ireg(IR_STATUS, statusReg);
}

void updateLCD() {
  char line0[17];
  char line1[17];

  if (sensorFault) {
    snprintf(line0, sizeof(line0), "TEMP:--.-C H:--%%");
    snprintf(line1, sizeof(line1), "SP:%2.0fC  FAULT   ", setpoint);
  } else if (pidMode) {
    snprintf(line0, sizeof(line0), "PV:%4.1fC OUT:%3.0f%%", lastTemp, pidOutputPct);
    snprintf(line1, sizeof(line1), "SP:%2.0fC  PID-%-4s", setpoint, alarmActive ? "ALRM" : "OK");
  } else {
    snprintf(line0, sizeof(line0), "T:%4.1fC  H:%3.0f%% ", lastTemp, lastHumidity);
    snprintf(line1, sizeof(line1), "SP:%2.0fC  %-8s", setpoint, alarmActive ? "HI-ALARM" : "NORMAL");
  }

  lcd.setCursor(0, 0);
  lcd.print(line0);
  lcd.setCursor(0, 1);
  lcd.print(line1);
}

void logTelemetryJSON() {
  Serial.print("{\"temp\":");
  if (sensorFault || isnan(lastTemp)) Serial.print("null");
  else Serial.print(lastTemp, 1);

  Serial.print(",\"humidity\":");
  if (sensorFault || isnan(lastHumidity)) Serial.print("null");
  else Serial.print(lastHumidity, 0);

  Serial.print(",\"setpoint\":");
  Serial.print(setpoint, 1);

  Serial.print(",\"alarm\":");
  Serial.print(alarmActive ? "true" : "false");

  Serial.print(",\"fault\":");
  Serial.print(sensorFault ? "true" : "false");

  Serial.print(",\"mode\":\"");
  Serial.print(pidMode ? "PID" : "HYST");
  Serial.print("\",\"pid_out\":");
  Serial.print(pidOutputPct, 1);
  Serial.println("}");
}

void updateSimulatedPID(float dtSeconds) {
  float error = setpoint - simPlantTemp;
  pidIntegral += error * dtSeconds;
  if (pidIntegral > 100.0f) pidIntegral = 100.0f;
  if (pidIntegral < -100.0f) pidIntegral = -100.0f;

  float derivative = (error - pidPrevError) / dtSeconds;
  pidPrevError = error;

  float out = (kp * error) + (ki * pidIntegral) + (kd * derivative);
  if (out > 100.0f) out = 100.0f;
  if (out < 0.0f) out = 0.0f;
  pidOutputPct = out;

  constexpr float AMBIENT_TEMP = 24.0f;
  float heatGain = 0.08f * pidOutputPct;
  float cooling  = 0.12f * (simPlantTemp - AMBIENT_TEMP);
  simPlantTemp += (heatGain - cooling) * dtSeconds;
}

void sampleSensor() {
  float temperature = dht.readTemperature();
  float humidity    = dht.readHumidity();

  if (SIMULATE_SENSOR_FAULT) {
    temperature = NAN;
  }

  if (pidMode) {
    updateSimulatedPID(SAMPLE_INTERVAL_MS / 1000.0f);
    temperature = simPlantTemp;
  } else {
    pidOutputPct = 0.0f;
  }

  if (isnan(temperature) || isnan(humidity)) {
    sensorFault = true;
  } else {
    sensorFault  = false;
    lastTemp     = temperature;
    lastHumidity = humidity;
    updateAlarmLogic(temperature);
  }

  updateOutputs();
  updateModbusRegisters();
  updateLCD();
  logTelemetryJSON();
}

void handleSerialCommands() {
  while (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd == 'P' || cmd == 'p') {
      pidMode = !pidMode;
      pidIntegral = 0.0f;
      pidPrevError = 0.0f;
      if (!isnan(lastTemp)) simPlantTemp = lastTemp;
      updateModbusRegisters();
      updateLCD();
      logTelemetryJSON();
    } else if (cmd == '+') {
      if (setpoint < MAX_SETPOINT) {
        setpoint += SETPOINT_STEP;
        if (!sensorFault && !isnan(lastTemp)) updateAlarmLogic(lastTemp);
        updateOutputs();
        updateModbusRegisters();
        updateLCD();
        logTelemetryJSON();
      }
    } else if (cmd == '-') {
      if (setpoint > MIN_SETPOINT) {
        setpoint -= SETPOINT_STEP;
        if (!sensorFault && !isnan(lastTemp)) updateAlarmLogic(lastTemp);
        updateOutputs();
        updateModbusRegisters();
        updateLCD();
        logTelemetryJSON();
      }
    }
  }
}

void ensureWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  unsigned long now = millis();
  if (now - lastWifiRetryMs >= WIFI_RETRY_MS) {
    lastWifiRetryMs = now;
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(YELLOW_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);

  digitalWrite(RED_LED_PIN, LOW);
  digitalWrite(YELLOW_LED_PIN, LOW);
  noTone(BUZZER_PIN);

  dht.begin();

  Wire.begin(LCD_SDA_PIN, LCD_SCL_PIN);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("MULTISPAN DEMO  ");
  lcd.setCursor(0, 1);
  lcd.print("INITIALIZING... ");

  sampleSensor();
  lastSampleMs = millis();

  if (ENABLE_MODBUS_TCP) {
    mb.server();
    mb.addIreg(IR_TEMPERATURE_X10);
    mb.addIreg(IR_SETPOINT_X10);
    mb.addIreg(IR_STATUS);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    lastWifiRetryMs = millis();
  }
}

void loop() {
  unsigned long now = millis();

  handleSerialCommands();

  bool setpointChanged = false;
  if (wasButtonPressed(btnUp) && setpoint < MAX_SETPOINT) {
    setpoint += SETPOINT_STEP;
    setpointChanged = true;
  }
  if (wasButtonPressed(btnDown) && setpoint > MIN_SETPOINT) {
    setpoint -= SETPOINT_STEP;
    setpointChanged = true;
  }

  if (setpointChanged) {
    if (!sensorFault && !isnan(lastTemp)) {
      updateAlarmLogic(lastTemp);
    }
    updateOutputs();
    updateModbusRegisters();
    updateLCD();
    logTelemetryJSON();
  }

  if (now - lastSampleMs >= SAMPLE_INTERVAL_MS) {
    lastSampleMs = now;
    sampleSensor();
  }

  if (ENABLE_MODBUS_TCP) {
    ensureWiFi();
    mb.task();
  }
}
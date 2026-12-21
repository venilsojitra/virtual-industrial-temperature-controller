"""
Virtual Industrial Temperature Controller — Serial JSON Monitor & CSV Logger
Usage:
  python python_monitor.py --demo
  python python_monitor.py --port COM3 --baud 115200
"""
import argparse
import csv
import datetime as dt
import json
import random
import time

FIELDNAMES = ["timestamp", "temp", "humidity", "setpoint", "alarm", "fault", "mode", "pid_out"]

def append_log(writer, row):
    writer.writerow(row)
    print(
        f"[{row['timestamp']}] Mode={row['mode']} | T={row['temp']}C | "
        f"H={row['humidity']}% | SP={row['setpoint']}C | "
        f"Alarm={row['alarm']} | Fault={row['fault']} | PID={row['pid_out']}%"
    )

def run_demo(csv_path, samples=10):
    temp = 24.0
    sp = 35.0
    alarm = False
    with open(csv_path, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=FIELDNAMES)
        writer.writeheader()
        for i in range(samples):
            temp += random.uniform(1.2, 2.5) if i < 6 else random.uniform(-2.5, -1.0)
            if not alarm and temp >= sp:
                alarm = True
            elif alarm and temp <= sp - 2.0:
                alarm = False
            row = {
                "timestamp": dt.datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
                "temp": round(temp, 1),
                "humidity": 42.0,
                "setpoint": sp,
                "alarm": alarm,
                "fault": False,
                "mode": "HYST",
                "pid_out": 0.0,
            }
            append_log(writer, row)
            time.sleep(0.2)
    print(f"Demo log saved to {csv_path}")

def run_serial(port, baud, csv_path):
    import serial
    with serial.Serial(port, baud, timeout=2) as ser, open(csv_path, "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=FIELDNAMES, extrasaction="ignore")
        writer.writeheader()
        print(f"Listening on {port} @ {baud}... Press Ctrl+C to stop.")
        while True:
            line = ser.readline().decode(errors="ignore").strip()
            if not line.startswith("{"):
                continue
            try:
                data = json.loads(line)
                if "temp" not in data:
                    continue
                row = {
                    "timestamp": dt.datetime.now().strftime("%Y-%m-%d %H:%M:%S"),
                    "temp": data.get("temp"),
                    "humidity": data.get("humidity", ""),
                    "setpoint": data.get("setpoint", ""),
                    "alarm": data.get("alarm", False),
                    "fault": data.get("fault", False),
                    "mode": data.get("mode", ""),
                    "pid_out": data.get("pid_out", ""),
                }
                append_log(writer, row)
            except json.JSONDecodeError:
                pass

if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--demo", action="store_true", help="Run synthetic telemetry demo")
    parser.add_argument("--port", default="COM3", help="Serial port (e.g., COM3 or /dev/ttyUSB0)")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--out", default="temperature_log.csv")
    args = parser.parse_args()

    if args.demo:
        run_demo(args.out)
    else:
        run_serial(args.port, args.baud, args.out)
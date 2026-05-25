# Automatic Blinds

ESP32-driven stepper motor controller for window blinds, with a tiny HTTP API for open/close/percent control. Position is persisted in NVS so the blinds remember where they were after a power cycle.

## Hardware

- ESP32 dev board
- DRV8825 stepper driver (STEP/DIR)
- NEMA-17 (or similar) stepper attached to the blind tilt/lift mechanism

Pin assignments live at the top of [`blinds/blinds.ino`](blinds/blinds.ino):

| Signal | GPIO |
|--------|------|
| STEP   | 25   |
| DIR    | 14   |
| EN     | 27   |

`EN` is active-LOW on the DRV8825; the firmware disables the driver between moves so the motor stays cool and quiet at idle.

## Setup

1. Copy the secrets template and fill in your WiFi credentials:
   ```sh
   cp blinds/secrets.h.example blinds/secrets.h
   ```
2. Open `blinds/blinds.ino` in the Arduino IDE.
3. Install the `AccelStepper` library via Library Manager.
4. Select your ESP32 board and flash.
5. Watch the serial monitor at 115200 baud for the assigned IP.

## HTTP API

| Path                | Action                                  |
|---------------------|-----------------------------------------|
| `/`                 | Tiny HTML control page                  |
| `/open`             | Move to fully open (position 0)         |
| `/close`            | Move to fully closed                    |
| `/stop`             | Decelerate and stop                     |
| `/set?pct=NN`       | Move to NN% closed (0–100)              |
| `/status`           | JSON: `position`, `target`, `percent`, `moving` |
| `/calibrate`        | Zero the current position (call when physically open) |

## Calibration

Set `STEPS_FULL_TRAVEL` in `blinds.ino` to the step count between fully open and fully closed for your mechanism. Manually jog the blinds to the open position and hit `/calibrate` once to zero the counter.

# FloodSentinel

FloodSentinel is an ESP32-based flood monitoring prototype that combines an analog water sensor, TinyML-based edge classification, LoRa communication, and a browser dashboard for live monitoring and alerting.

## What This Repository Contains

- `TinyMLSenderFloodAlert.ino`
  Sender firmware for the sensor node. It reads the water sensor, runs TinyML inference, applies additional flood-confirmation logic, and transmits LoRa packets.
- `WebServerReciever.ino`
  Receiver firmware for the bridge node. It receives LoRa packets, converts them to JSON, and forwards them to browser clients over WebSocket.
- `index.html`
  Real-time dashboard UI for alerts, signal status, water level history, and logs.
- `train_and_export.py`
  Training and export script for the TinyML model.
- `flood_sustained_5000.csv`
  Dataset used to train the final model.
- `model.tflite`
  Exported TensorFlow Lite model.
- `model.h`
  Embedded model header used by the sender firmware.
- `TinyMLSenderFloodAlert.txt`
  Sensor behavior notes and collected scenario logs.
- `IOT Review-2.pptx`
  Presentation deck for the project.
- `TECHNICAL_AUDIT_AND_VIVA_REPORT.md`
  Full repository-grounded technical audit and viva preparation report.

## System Overview

The implemented runtime flow is:

1. The sender ESP32 samples a water sensor on GPIO 34.
2. The reading is normalized and passed into a TinyML classifier.
3. The sender combines model output with rule-based checks such as contact settling, rising-trend detection, and rapid-rise fallback logic.
4. Confirmed alerts and live data are sent over LoRa at 433 MHz.
5. The receiver ESP32 parses incoming packets and exposes them over WebSocket.
6. The browser dashboard displays live status, alert state, RSSI, estimated distance, and recent water-level history.

## Important Implementation Notes

- This repository currently implements raw LoRa point-to-point communication using `LoRa.h`.
- It does not contain a full LoRaWAN network stack.
- The dashboard file exists in the repo, but the receiver sketch does not currently serve `index.html` over HTTP.
- The sender sketch expects `model.h`, which is present in the current repository.

## Core Features Confirmed in Code

- ESP32 sender and receiver sketches
- Analog water sensor interfacing
- TinyML inference on the sender
- Hybrid ML plus heuristic flood confirmation
- LoRa alert and live data transmission
- WiFi and WebSocket bridge on the receiver
- Browser dashboard for monitoring and alerts

## Current Gaps

- No full LoRaWAN implementation
- No siren control logic
- No battery or solar telemetry in firmware
- No persistent backend or data storage
- No formal build instructions or wiring documentation yet

## Quick Start

### Sender Node

- Open `TinyMLSenderFloodAlert.ino` in the Arduino IDE or equivalent ESP32-compatible environment.
- Make sure the embedded model header is available as `model.h`.
- Install the required libraries used by the sketch.
- Flash the sketch to the sender ESP32 connected to the water sensor and LoRa module.

### Receiver Node

- Open `WebServerReciever.ino`.
- Update the WiFi credentials if needed.
- Install the required libraries used by the sketch.
- Flash the sketch to the receiver ESP32 connected to the LoRa module.

### Dashboard

- Open `index.html` in a browser or serve it with a simple static file server.
- Update the hardcoded WebSocket URL if the receiver IP changes.

## Documentation

The most complete repository-grounded documentation is in:

- `TECHNICAL_AUDIT_AND_VIVA_REPORT.md`

That report distinguishes between confirmed implementation, partial implementation, planned work, and unsupported claims from the presentation.

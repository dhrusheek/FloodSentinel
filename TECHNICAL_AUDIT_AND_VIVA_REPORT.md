# Comprehensive Technical Report and Viva Documentation for FloodSentinel Flood Monitoring System

## A. PROJECT DISCOVERY SUMMARY

### 1. Concise architecture overview

The repository implements a two-node ESP32 flood-monitoring prototype with a browser dashboard:

- Sensor node: an ESP32 reads one analog water sensor on GPIO 34, normalizes the reading, runs a TinyML classifier, applies additional rule-based flood validation, and transmits text packets over LoRa at 433 MHz.
- Receiver node: another ESP32 receives LoRa packets, estimates link distance from RSSI/SNR, converts packets to JSON, and forwards them to connected browser clients over WebSocket.
- Browser dashboard: `index.html` displays water level, model score, alert state, RSSI, estimated distance, and a rolling history/log view.
- Offline ML pipeline: `train_and_export.py` trains a tiny TensorFlow model from `flood_sustained_5000.csv`, exports `model.tflite`, and generates a C header array.
- Supporting evidence: `TinyMLSenderFloodAlert.txt` contains raw dataset-collection notes and serial-style scenario logs; `IOT Review-2.pptx` contains the viva slide deck.

The end-to-end implemented flow is:

1. Analog water sensor reading is sampled on the sender ESP32 every 500 ms.
2. The sender runs TinyML inference on the current normalized reading.
3. The sender combines ML output with contact-settling, rising-trend, and rapid-rise checks.
4. On confirmed alert, the sender transmits `ALERT ...` packets; in live mode it transmits `DATA ...` packets.
5. The receiver ESP32 parses LoRa packets and pushes JSON over WebSocket.
6. The browser dashboard updates UI state and shows logs and alerts.

Important truth-in-advertising finding: the code implements raw LoRa point-to-point messaging using `LoRa.h`, not a true LoRaWAN stack.

### 2. Repo structure summary

This repository is a flat root folder, not a multi-module repo. Detected artifacts:

| File | Role |
|---|---|
| `TinyMLSenderFloodAlert.ino` | Sender firmware for ESP32 sensor node |
| `WebServerReciever.ino` | Receiver firmware for ESP32 LoRa-to-WebSocket bridge |
| `train_and_export.py` | Model training and export pipeline |
| `flood_sustained_5000.csv` | Final training dataset used by the script |
| `model.tflite` | Exported TinyML model |
| `TinyMLSenderFloodAlert.h` | Generated model header content, but filename does not match sender include |
| `TinyMLSenderFloodAlert.txt` | Sensor behavior notes and raw scenario capture logs |
| `index.html` | Browser dashboard UI |
| `IOT Review-2.pptx` | Viva slide deck |

Not found:

- README
- schematic / circuit diagram source file
- BOM spreadsheet
- dependency lock file
- flashing instructions
- backend storage service
- automated test suite
- git metadata / commit history in the current folder

### 3. Key components detected

Confirmed from code and files:

- 2 ESP32-class Arduino sketches
- 1 analog water-level sensor input
- LoRa radio link at 433 MHz
- TinyML classifier with 3 output classes
- WiFi + Async WebSocket receiver
- Browser dashboard UI

Claimed in PPT but not directly confirmed in code:

- LoRaWAN network stack
- Hoya-branded sensor specifically
- rain gauge
- water flow sensor
- soil moisture sensor
- battery telemetry
- solar subsystem
- village siren
- node health telemetry
- true gateway infrastructure

## B. SLIDE COVERAGE MATRIX

| Slide / Topic | What the slide expects | Evidence found | Answer status | Where answered in report |
|---|---|---|---|---|
| Slide 1 - Title, objective, core technologies | Project identity, low-cost flood monitoring, IoT + ESP32 + LoRaWAN + dashboard | PPT text confirms project framing; repo confirms ESP32, LoRa radio, TinyML, dashboard; repo does not confirm LoRaWAN proper | Partial | Sections 1, 2, 5, 7, 14 |
| Slide 2 - Flooding problem in India | Motivation, target geography, limitations of existing systems | PPT only; no implementation files for this contextual claim | Full | Sections 1, 2, 9 |
| Slide 3 - Proposed IoT-based system | Sensor node, LoRa module, gateway, dashboard, automatic alerting | Sensor node, LoRa, receiver bridge, and dashboard are evidenced; Hoya branding and true gateway/server stack are not directly confirmed | Partial | Sections 3, 4, 5, 7, 8, 9 |
| Slide 4 - IoT system architecture | Three-layer architecture and optional sensors | Three-layer interpretation fits code; optional sensors are not implemented in repo | Partial | Sections 3, 4, 8, 9 |
| Slide 5 - IoT architecture diagram | Visual architecture diagram | Slide XML contains only the heading text; no actual embedded diagram was found in the PPT payload | Missing | Sections 3, 9, 12 |
| Slide 6 - Image-only slide | Likely implementation visual(s) | Two embedded images exist in the slide, but no extractable text or machine-readable labels describe them | Partial | Sections 3, 8, 9 |
| Slide 7 - Sensor node operation | Sensor workflow and packet contents including sensor ID, timestamp, battery, node health | Sensor workflow is mostly confirmed; packet format in code includes raw, pct, score, contact/status, and `t=millis`, but not sensor ID, battery, or node health | Partial | Sections 6, 7, 9 |
| Slide 8 - LoRaWAN communication | Long-range LoRaWAN analysis and comparison | Raw LoRa communication is confirmed; LoRaWAN-specific claims and 5-15 km field range are not validated by repo evidence | Partial | Sections 5, 7, 9, 12 |
| Slide 9 - Cost and deployment strategy | Hardware cost, solar/battery deployment, enclosure strategy | Cost table exists only in PPT; repo has no BOM or power-management implementation | Partial | Sections 2, 4, 8, 9, 12 |
| Slide 10 - Benefits, limitations, conclusion | Claimed strengths and project-level conclusion | Some benefits align with code; several are still conceptual due missing deployment and validation evidence | Partial | Sections 12, 14, 9 |
| Slide 11 - IoT design methodology | Requirements, process, info model, siren, TinyML random forest, battery mode | Core sensing/edge inference/LoRa/dashboard path exists; Random Forest, siren, battery monitoring, solar, and ack-driven escalation are not implemented | Partial | Sections 2, 7, 8, 9, 12, 13, 14 |

## C. FULL COMPREHENSIVE REPORT

## 1. Executive Overview

This project is a prototype flood monitoring and early warning system built around two ESP32-based nodes and a web dashboard. The sender node reads a water sensor, classifies the situation with a TinyML model, applies additional rule-based flood confirmation logic, and sends live or alert messages over LoRa. The receiver node bridges LoRa packets into a browser-facing WebSocket stream, while the dashboard visualizes alerts and live water-level behavior.

The strongest confirmed problem focus is early detection of dangerous water rise while reducing false alerts from noisy sensor contact events. The implementation is especially centered on solving one practical issue documented in `TinyMLSenderFloodAlert.txt`: the sensor jumps sharply when it first touches water, so the code introduces settling windows, trend confirmation, and sustained ML agreement before issuing an alert.

Main confirmed hardware/software components:

- ESP32 sender firmware
- ESP32 receiver firmware
- one analog water sensor
- LoRa radio communication at 433 MHz
- TensorFlow Lite tiny model exported into C header form
- WiFi + Async WebSocket receiver bridge
- HTML/CSS/JavaScript dashboard

High-level workflow summary:

- Sensor reading -> normalization -> TinyML classification
- Classification + heuristic gating -> `ALERT` or `DATA` packet
- LoRa packet -> receiver parse -> JSON -> WebSocket
- Web dashboard -> live status / logs / flood notification

## 2. Project Scope and Objectives

### Intended goals inferred from PPT and code

- Detect possible flood or rapid water rise using low-cost electronics
- Run edge inference on ESP32 instead of relying only on backend logic
- Transmit results over long-range radio rather than depending on cellular data
- Visualize the system state on a simple real-time dashboard
- Support warning/alert workflows and reduce false triggering

### Functional targets actually evidenced

Confirmed:

- Read one analog water sensor
- Run on-device TinyML inference with 3 classes
- Distinguish dry, rain-like rise, and flash-flood-like behavior
- Send LoRa alerts and live data packets
- Receive LoRa packets and expose them over WebSocket
- Display dashboard updates in a browser

Partial:

- Remote command path for `LIVE_ON` / `LIVE_OFF` exists in receiver and sender firmware, but the provided dashboard does not expose controls to send those messages
- Dashboard alert acknowledgement exists in the browser UI, but it only clears the local UI state; it does not send acknowledgement back to the nodes

Not evidenced:

- Siren actuation
- Battery management
- Solar charging
- Node health reporting
- Persistent storage
- Multi-sensor fusion beyond one analog water sensor

### Deliverables inferred from files and PPT

Repo-grounded deliverables:

- sender sketch
- receiver sketch
- training script
- dataset and notes
- exported model
- dashboard
- viva PPT

PPT-only deliverables not backed by repo evidence:

- gateway deployment strategy
- BOM/costing process
- siren escalation logic
- multi-sensor perception layer

## 3. Repository / Project Structure Overview

### Folder structure

The repository has a single flat working directory. There are no subfolders for firmware, docs, frontend, data, or models; all project artifacts sit in the root.

### Key files and what each does

`TinyMLSenderFloodAlert.ino`

- Defines LoRa pins and sensor pin
- Initializes LoRa and TinyML runtime
- Reads analog sensor data
- Performs normalization and inference
- Applies flood confirmation heuristics
- Sends alert and live LoRa messages
- Accepts encrypted or plaintext remote commands

`WebServerReciever.ino`

- Joins WiFi with hardcoded credentials
- Starts `AsyncWebServer` and `AsyncWebSocket`
- Initializes LoRa receiver
- Parses incoming packets
- Estimates distance from RSSI/SNR
- Forwards packet content to browser clients as JSON

`train_and_export.py`

- Reads `flood_sustained_5000.csv`
- Encodes labels
- standardizes one feature: `raw_value`
- trains a 3-layer dense neural network
- exports `model.tflite`
- generates a `model.h`-style C array

`flood_sustained_5000.csv`

- Final dataset with 5000 rows and 3 labels:
  - `flash_flood` = 2235 rows
  - `light_rain_accumulation` = 1629 rows
  - `normal_dry` = 1136 rows

`TinyMLSenderFloodAlert.txt`

- Contains sensor behavior notes
- Contains multiple manually captured scenario runs
- Documents why simple thresholding is unreliable
- Includes scenario names not present in the final training CSV

`index.html`

- Static UI dashboard
- Hardcoded `WS_URL = "ws://192.168.239.71/ws"`
- Displays water level, RSSI, distance, logs, and alerts
- Includes a local-only ACK/reset button

`TinyMLSenderFloodAlert.h`

- Contains the generated model byte array and `model_len = 2368`
- Content matches the role of `model.h`
- Filename mismatch is a build risk because the sketch includes `"model.h"`

`IOT Review-2.pptx`

- 11-slide viva deck
- Mixes implementation-backed points with aspirational architecture and deployment claims

### Architecture map of the system

Actual architecture evidenced by repo:

- Perception node:
  - ESP32
  - analog water sensor
  - TinyML + heuristic confirmation
  - LoRa transmitter

- Bridge node:
  - ESP32
  - LoRa receiver
  - WiFi client
  - WebSocket server

- Application/UI:
  - browser dashboard
  - WebSocket client
  - in-memory visualization only

Offline support path:

- CSV dataset -> Python training -> TFLite model -> C header for firmware

## 4. Hardware Components and Roles

### ESP32 board(s)

Confirmed:

- One ESP32-class sender node in `TinyMLSenderFloodAlert.ino`
- One ESP32-class receiver node in `WebServerReciever.ino`

Evidence:

- Use of `.ino` sketches and Arduino APIs
- `WiFi.h` on receiver
- ESP32-specific `analogReadResolution(12)` on sender

Exact board model:

- Not directly confirmed. The code proves ESP32 family, but not a precise dev board SKU.

### LoRa module(s)

Confirmed:

- Both sketches use the same LoRa SPI pin map:
  - SCK 18
  - MISO 19
  - MOSI 23
  - CS 5
  - RST 14
  - DIO0 26

This strongly suggests matched SPI LoRa modules on both ESP32 boards.

Module model:

- Not directly confirmed. The code only proves an SPI LoRa radio using the `LoRa.h` library.

### Sensors used

Confirmed:

- One analog water-level sensor connected to GPIO 34

PPT-only / not confirmed:

- Hoya branding
- rain gauge
- flow sensor
- soil moisture sensor

### Interfaces / protocols

Confirmed:

- Analog ADC input for the water sensor
- SPI for LoRa radio
- WiFi on receiver node
- WebSocket between receiver and browser

### Power assumptions

Not directly confirmed in code:

- battery power
- solar input
- low-power sleep strategy
- battery measurement ADC path

The PPT discusses battery/solar deployment, but the repo contains no power-management implementation.

### Other peripherals/modules

Confirmed:

- On-board or external LED on GPIO 2 for activity indication on both nodes

Not confirmed:

- siren
- enclosure hardware
- dedicated gateway tower hardware

## 5. 20306: ESP32 + LoRa Setup

### Board / platform used

Confirmed implementation:

- Arduino-style firmware for ESP32
- Sender includes `Arduino.h`, `ArduTFLite.h`, `SPI.h`, `LoRa.h`
- Receiver includes `SPI.h`, `LoRa.h`, `WiFi.h`, `AsyncTCP.h`, `ESPAsyncWebServer.h`

This is sufficient to state that the firmware environment is Arduino-on-ESP32, not ESP-IDF-native code.

### Libraries

Sender:

- `ArduTFLite`
- `SPI`
- `LoRa`

Receiver:

- `SPI`
- `LoRa`
- `WiFi`
- `AsyncTCP`
- `ESPAsyncWebServer`

### Pin mapping

Confirmed shared LoRa wiring on both nodes:

| Signal | Pin |
|---|---|
| LORA_SCK | 18 |
| LORA_MISO | 19 |
| LORA_MOSI | 23 |
| LORA_CS | 5 |
| LORA_RST | 14 |
| LORA_DIO0 | 26 |
| LED_PIN | 2 |

Sender-only:

| Signal | Pin |
|---|---|
| SENSOR_PIN | 34 |

### Initialization sequence

Sender sequence:

1. Start serial at 115200
2. Configure LED output
3. Set ADC resolution to 12 bits
4. Set sensor pin as input
5. Start SPI with LoRa pins
6. Attach LoRa pins
7. Start LoRa at 433 MHz
8. Enable CRC
9. Initialize TinyML model with 10 KB tensor arena
10. Clear runtime history buffers and state counters

Receiver sequence:

1. Start serial and LED
2. Connect to WiFi using hardcoded SSID/password
3. Start Async WebSocket and web server
4. Start SPI with LoRa pins
5. Attach LoRa pins
6. Start LoRa at 433 MHz
7. Set spreading factor to 7
8. Set bandwidth to 125 kHz
9. Enable CRC

### LoRa module setup/configuration

Confirmed:

- Frequency: 433E6 on both sender and receiver
- CRC: enabled on both nodes
- Receiver explicitly sets:
  - spreading factor = 7
  - signal bandwidth = 125E3

Not explicitly configured anywhere in repo:

- coding rate
- sync word
- TX power
- preamble length
- LoRaWAN device/session parameters

Important viva point:

The sender does not explicitly set spreading factor or bandwidth. The receiver does. Therefore, the link likely relies on library defaults on the sender side. This is a practical configuration assumption, not a fully explicit, symmetric radio configuration.

### Transmission mode and logic

Confirmed actual mode:

- raw LoRa text packets
- no LoRaWAN join/auth/MAC workflow

Packet types:

- `ALERT flash_flood raw=... pct=... score=... water_contact=... status="..." t=...`
- `DATA raw=... pct=... class=... score=... contact=... status="..." t=...`
- `ACK LIVE_ON`
- `ACK LIVE_OFF`

### Setup challenges and fixes

The clearest implementation challenge is false triggering on first water contact. This is explicitly described in `TinyMLSenderFloodAlert.txt` and directly addressed in sender constants and logic:

- `CONTACT_THRESHOLD = 1500`
- `SUBMERGED_THRESHOLD = 2000`
- `CONTACT_SETTLE_SAMPLES = 8`
- `TREND_WINDOW = 6`
- `TREND_DELTA = 5`
- `TREND_RISE_REQUIRED = 5`
- `ML_CONFIRM_CYCLES = 4`
- `FLASH_CONF_THRESHOLD = 0.80`
- `RAPID_RISE_DELTA = 150`

These values show that the project evolved past naive thresholding into hybrid ML + rule confirmation.

### Evidence-backed viva explanation

In viva language:

"The sender node is an ESP32 using an SPI LoRa radio at 433 MHz. It does not just send a flood alert on one high reading. It first checks whether the sensor has been wet for several samples, whether the TinyML model stays confident for multiple cycles, and whether the recent readings show a sustained rise. Only then does it transmit an alert packet. This was done because the sensor shows a large first-contact jump that can otherwise create false alarms."

### Truth status for 20306

- Confirmed implementation: ESP32 sender, ESP32 receiver, LoRa at 433 MHz, CRC, SPI pin mapping
- Partial implementation: explicit link-parameter tuning only on receiver side
- Not implemented / not evidenced: LoRaWAN stack, formal gateway provisioning, advanced radio config

## 6. 20313: Sensor Interfacing

### Which sensors are used

Confirmed:

- One water sensor providing analog raw readings

PPT-only / not confirmed:

- Hoya-branded sensor
- rain gauge
- flow sensor
- soil moisture sensor

### Communication interface

Confirmed:

- Direct analog ADC interface on ESP32 GPIO 34
- `analogReadResolution(12)` indicates 12-bit ADC read path

### Wiring or inferred interfacing logic

Confirmed from code:

- sensor output -> ESP32 ADC input on pin 34

Inferred from code structure:

- likely simple VCC/GND/analog-output water sensor module
- no external bus protocol or digital driver library is used

### Driver/library usage

Confirmed:

- No dedicated sensor driver library
- Raw `analogRead()` is used directly

### Data acquisition flow

Confirmed sender loop:

1. `analogRead(SENSOR_PIN)`
2. Push reading into recent history buffer
3. Update contact-state counter
4. Normalize using hardcoded mean/std
5. Run TinyML inference
6. Combine inference with heuristics
7. Send alert/live packet as needed
8. Delay 500 ms

### Calibration / scaling / threshold logic

Confirmed:

- Raw-to-percent mapping uses `ADC_MIN = 0`, `ADC_MAX = 3000`
- `rawToPercent()` maps that range to 0-100%
- Sensor wet threshold: 1500
- Sensor submerged threshold: 2000

Interpretation:

- The code treats 0-3000 as the useful operating range, not the full 0-4095 ESP32 ADC range.
- This suggests empirical tuning rather than factory calibration.

### Sampling/read frequency

Confirmed:

- Loop delay is 500 ms
- Therefore the base sampling period is approximately 2 samples per second
- Contact settling of 8 samples corresponds to about 4 seconds
- Trend window of 6 samples corresponds to about 3 seconds
- ML confirm of 4 cycles corresponds to about 2 seconds

### Preprocessing / filtering

Confirmed:

- Standardization before inference:
  - mean = 1462.115
  - std = 1024.048 in firmware

Cross-check against current CSV:

- Recomputing the current `flood_sustained_5000.csv` gives mean 1462.115 and std about 1023.946 using `StandardScaler`
- The mean matches exactly
- The std is very close but not identical

Interpretation:

- likely manual rounding or model exported from a near-identical dataset/version
- high confidence that the same dataset family was used
- not perfect one-to-one reproducibility from files alone

### Edge cases / error handling

Confirmed:

- Inference failure prints `Input error` or `Inference error` and skips the cycle
- Contact count fully resets when readings fall below wet threshold
- Alert rate-limited to once every 5 seconds
- Live data rate-limited to once every 2 seconds

False-positive mitigation is a major strength:

- first-contact false alarm suppression
- submerged rising-trend confirmation
- sustained high-confidence ML confirmation
- rapid-rise failsafe only after contact has settled

### Important sensor-side mismatch

The training dataset label is `light_rain_accumulation`, but the firmware label array uses `rain_rising` for class index 1. Because the model output is index-based, the firmware will still work numerically, but the displayed semantic label has been renamed in code and is not a direct copy of the training label set.

### Truth status for 20313

- Confirmed implementation: one analog water sensor with heuristic + ML processing
- Partial implementation: normalization constants are close but not perfectly trace-matched to current CSV export
- Not implemented / not evidenced: multi-sensor interfacing promised in PPT

## 7. 20314: Communication Analysis

### Communication architecture

Actual architecture from repo:

- Sender ESP32 -> raw LoRa text packet -> receiver ESP32 -> JSON -> WebSocket -> browser

This is not a full LoRaWAN architecture. There is no evidence of:

- end-device registration
- OTAA or ABP
- network server
- LoRaWAN MAC frames
- gateway packet forwarder
- network/application session keys

The "gateway" in the actual code is better described as an ESP32 LoRa-to-WebSocket bridge.

### Data flow from source to destination

Alert path:

1. Sender detects confirmed flood condition
2. Sender sends `ALERT ...` text packet over LoRa
3. Receiver reads packet and extracts RSSI/SNR
4. Receiver builds JSON with type `flood_alert`
5. Dashboard shows flood notification and alert state

Live path:

1. Sender live mode enabled
2. Sender sends periodic `DATA ...` packet every 2 seconds
3. Receiver parses key-value text into JSON
4. Dashboard updates water level, raw value, score, and logs

Command path:

1. Receiver WebSocket can accept `LIVE_ON` / `LIVE_OFF`
2. Receiver XOR-encrypts the command and sends it by LoRa
3. Sender accepts plaintext or XOR-decrypted command
4. Sender replies with `ACK LIVE_ON` or `ACK LIVE_OFF`

Important integration gap:

- The supplied `index.html` does not send any `LIVE_ON` or `LIVE_OFF` WebSocket messages, so the full command path exists in firmware but is not exposed by the provided dashboard UI.

### Packet/message format

Confirmed sender formats:

Alert packet:

`ALERT flash_flood raw=<int> pct=<int> score=<float> water_contact=<0/1> status="<text>" t=<millis>`

Live packet:

`DATA raw=<int> pct=<int> class=<label> score=<float> contact=<0/1> status="<text>" t=<millis>`

Ack packet:

`ACK LIVE_ON` or `ACK LIVE_OFF`

Fields not present despite PPT expectations:

- sensor ID
- battery level
- node health status
- real date-time timestamp

The `t=` field is only uptime in milliseconds from `millis()`, not an RTC or NTP timestamp.

### Sender/receiver roles

Sender:

- sensor acquisition
- TinyML inference
- flood validation
- packet generation
- command reception

Receiver:

- packet reception
- command forwarding
- link-quality estimation
- text-to-JSON transformation
- WebSocket broadcasting

### Serial debugging/logging

Confirmed logs in sender:

- class changes with raw and score
- command raw bytes and hex dump
- live mode enable/disable
- confirmation messages for ML/trend/rapid-rise triggers

Confirmed logs in receiver:

- WiFi connection progress
- WebSocket connection endpoint
- raw LoRa payload
- decrypted command logging
- command send logging

### Reliability considerations

Confirmed:

- LoRa CRC enabled on both nodes
- sender alert rate limiting reduces spamming
- sender live-data rate limiting reduces traffic
- dashboard marks connection stale after 40 seconds without data

Missing or weak:

- no ack/retry for normal data packets
- no ack/retry for alert packets
- no sequence numbers
- no deduplication
- no persistent buffering
- no store-and-forward
- no packet integrity beyond LoRa CRC

Only command acks exist, and even those are narrow in scope.

### Latency / range assumptions

Grounded in implementation:

- sender sampling loop approx. 500 ms
- live packet interval 2 s
- alert packet throttle 5 s minimum between alerts

Not grounded in empirical repo evidence:

- 5-15 km range from PPT
- field latency measurements
- packet-loss measurements
- range-vs-spreading-factor measurements

Receiver-side "distance" is not a measured flood radius. It is an estimated radio-link distance based on:

- `RSSI_AT_1M_DBM = -50.0`
- `PATH_LOSS_N = 2.7`
- `EMA_ALPHA = 0.25`
- `effectiveRssi()` adjusted by negative SNR penalty

This is a model-based estimate, not GPS-verified distance.

### Packet loss / error considerations

Partially addressed:

- CRC catches corrupted packets
- rate limiting reduces congestion

Not addressed:

- retransmission policy
- timeout-and-resend
- application-layer checksums
- multi-hop or redundant paths

### LoRa suitability and tradeoffs, grounded in actual repo

Suitable in this project because:

- payloads are short text packets
- sender transmits infrequently
- system targets remote monitoring without requiring continuous internet at the sensor node

Tradeoffs visible in this implementation:

- low payload complexity but no structured binary protocol
- simple setup but not standards-based LoRaWAN
- longer range potential but weak delivery guarantees
- low-node-complexity design but no network scalability proof in code

### Communication truth status for 20314

- Confirmed implementation: raw LoRa sender/receiver path, WebSocket bridge, text packet parser
- Partial implementation: limited command/ack workflow, model-based distance estimate
- Not implemented / not evidenced: LoRaWAN network layer, siren escalation, resilient alert delivery

## 8. 20328: Integration and Documentation

### How all modules are integrated

Confirmed integration chain:

- Dataset -> training script -> TFLite model -> C header -> sender firmware
- Sender firmware -> LoRa packets -> receiver firmware -> WebSocket -> browser dashboard

This is the strongest repo-wide integration story and is the main technical backbone of the project.

### Data pipeline across modules

Offline build-time pipeline:

- `flood_sustained_5000.csv`
- `train_and_export.py`
- `model.tflite`
- generated model header content

Runtime pipeline:

- sensor ADC read
- scaling
- TinyML inference
- heuristic confirmation
- LoRa send
- LoRa receive
- JSON conversion
- WebSocket push
- browser UI rendering

### Final working state of the system

Best evidence-based assessment:

- The codebase strongly suggests a working prototype path for sender detection, receiver bridging, and browser visualization.
- However, the repository is not fully self-contained for a clean rebuild/demo without manual fixes.

Known integration gaps:

1. Sender includes `"model.h"` but repo only contains `TinyMLSenderFloodAlert.h`.
2. Dashboard file is not served by the receiver sketch; the sketch starts a web server but no route serves `index.html`.
3. Dashboard uses a hardcoded WebSocket IP address.
4. No compile logs or flashing proof are included.
5. No screenshots or runtime alert captures are included outside the PPT images, which are not machine-readable.

### Integration sequence

Inferred operational sequence for demo:

1. Train or reuse the exported model.
2. Ensure the generated header is available as `model.h`.
3. Flash sender sketch to an ESP32 with sensor and LoRa module.
4. Flash receiver sketch to another ESP32 with LoRa module.
5. Update WiFi credentials in receiver firmware if needed.
6. Boot receiver and note its IP.
7. Update `index.html` WebSocket URL if IP changes.
8. Open the dashboard from a local file or separate static host.
9. Trigger water events and observe alert or live packets.

Steps 1-9 are mostly inferable from code structure; the repo does not provide a formal runbook.

### Dependencies between modules

- Sender depends on generated model header content.
- Receiver depends on WiFi credentials and Async web libraries.
- Dashboard depends on a reachable WebSocket endpoint.
- Training script depends on Python ML packages not declared in a requirements file.

### Documentation quality

Existing documentation artifacts:

- PPT deck
- dataset notes / raw scenario text file
- code comments, especially in sender heuristics

Missing documentation:

- README
- flashing instructions
- library installation instructions
- pinout diagram image/source
- schematic
- model-training reproducibility notes
- performance results
- test report

### What was added / built / documented as part of project

Confirmed built artifacts:

- sender firmware
- receiver firmware
- web dashboard
- final CSV dataset
- model export script
- TFLite model
- generated model header content
- PPT
- raw sensor observation notes

### Operational workflow to run/demo the project

Viva-ready description:

"The sensor node reads the water sensor every half second, runs TinyML inference, and confirms the situation with additional rules before sending a LoRa packet. The receiver node listens at 433 MHz, converts incoming packets into JSON with RSSI and estimated distance, and pushes them to a browser dashboard over WebSocket. The dashboard shows live level history, alerts, and logs."

### Integration truth status for 20328

- Confirmed integration: training-to-model-to-firmware path and LoRa-to-WebSocket-to-dashboard path
- Partial integration: dashboard deployment and live-mode control UX
- Missing evidence: rebuild instructions, field test proof, persistence, siren, power subsystem

## 9. Slide-by-Slide PPT Answer Section

### Slide 1 - LoRaWAN-Based Flood Monitoring and Early Warning System

Direct answer:

The actual repository supports a low-cost flood-monitoring prototype using ESP32, a water sensor, LoRa radio, TinyML, and a dashboard. However, the "LoRaWAN-based" phrasing is not technically accurate for the code in this repo. The implementation uses raw `LoRa.h` point-to-point packets, not a true LoRaWAN network stack.

Evidence:

- Sender and receiver both use `LoRa.begin(...)` and raw text packets.
- No LoRaWAN join/network-server/session-key code exists.

Status:

- Partial

### Slide 2 - Flooding Problem in India

Direct answer:

This slide is motivation and problem framing rather than implementation. The repo does not add external evidence for the regional statistics, but the project scope is consistent with the need for rural, low-infrastructure flood warning.

Evidence:

- PPT only

Status:

- Full as presentation context, not as implementation evidence

### Slide 3 - Proposed IoT-Based Flood Monitoring System

Direct answer:

The repo confirms the core chain: sensor node -> LoRa radio -> receiver bridge -> dashboard. The dashboard and alert generation are real in code. The sensor brand "Hoya" and a true LoRa gateway/server are not directly confirmed. The receiver is an ESP32 bridge, not a formal LoRaWAN gateway.

Evidence:

- `TinyMLSenderFloodAlert.ino`
- `WebServerReciever.ino`
- `index.html`

Status:

- Partial

### Slide 4 - IoT System Architecture

Direct answer:

The code supports a three-layer explanation:

- Perception layer: ESP32 sender + analog water sensor
- Network layer: raw LoRa radio link
- Application layer: WebSocket bridge + dashboard

The optional rain gauge, water flow sensor, and soil moisture sensor are not implemented in the repo.

Evidence:

- sender ADC logic
- receiver LoRa/WiFi/WebSocket logic
- dashboard UI

Status:

- Partial

### Slide 5 - IoT Architecture Diagram

Direct answer:

The slide heading says an architecture diagram should be shown, but the PPT payload does not contain an actual embedded diagram for this slide. The best architecture reconstruction therefore comes from the codebase rather than the slide itself.

Evidence:

- `slide5.xml` contains only title text and no embedded media

Status:

- Missing

### Slide 6 - Image-only slide

Direct answer:

Slide 6 contains two embedded images but no extractable text. Since the repository does not provide captions, alt-text beyond generic image placeholders, or separate figure files, the exact message of the slide cannot be proven from machine-readable evidence alone.

What can still be said defensibly:

- the slide is likely intended as visual evidence of implementation or UI/hardware
- the repo separately confirms actual firmware and dashboard files

Status:

- Partial

### Slide 7 - Sensor Node Operation

Direct answer:

The sensor-node workflow is largely confirmed: the ESP32 samples the water sensor periodically, classifies the reading, and transmits LoRa packets. However, the specific packet contents listed in the slide are only partially matched. The code sends raw value, percent, score, contact/status, and uptime timestamp, but does not send sensor ID, battery level, or node health.

Evidence:

- sender loop
- sender alert and live packet format strings

Status:

- Partial

### Slide 8 - LoRaWAN Communication Technology

Direct answer:

The project does use long-range LoRa radio, but the implementation is raw LoRa, not LoRaWAN. Therefore, the slide should be defended carefully in viva: say that the current prototype demonstrates the radio link concept and bridge architecture, but not a standards-compliant LoRaWAN deployment. The 5-15 km range and scalability numbers in the slide are generic LoRaWAN/LoRa claims, not experimentally validated results from this repo.

Evidence:

- `LoRa.h` usage
- no LoRaWAN stack
- no field-test logs

Status:

- Partial

### Slide 9 - Cost Efficiency and Deployment Strategy

Direct answer:

The slide provides a conceptual deployment strategy and hardware costing, but the repository does not contain a BOM, procurement records, solar-control code, enclosure documentation, or battery telemetry implementation. It should be presented as planning/context, not as code-backed implementation proof.

Evidence:

- PPT only for cost numbers
- no code for battery/solar

Status:

- Partial

### Slide 10 - Benefits, Limitations and Conclusion

Direct answer:

Some benefits are supported by the code, especially low-cost edge processing and dashboard-based alerting. The limitations section is directionally correct, but the repo shows additional limitations that should be admitted in viva:

- raw LoRa, not LoRaWAN
- no persistent storage
- no siren
- no battery telemetry
- no formal test evidence
- dashboard not served by receiver firmware

Status:

- Partial

### Slide 11 - IoT Design Methodology

Direct answer:

This is the slide with the largest mismatch between claims and repo evidence.

Confirmed:

- water level sensing
- edge TinyML inference on ESP32
- LoRa alert transmission
- dashboard monitoring

Not confirmed or contradicted:

- "TinyML Random Forest" is contradicted by the training script, which builds a dense neural network
- village siren activation is not implemented
- alert acknowledgement feedback loop is not implemented end-to-end
- battery power and solar support are not implemented in code
- node health and battery telemetry are not in packet formats

Status:

- Partial

## 10. Implementation Evidence Log

| Claim | Supporting file(s) | Relevant function(s) / config(s) | Confidence | Notes |
|---|---|---|---|---|
| Project uses two ESP32-side sketches | `TinyMLSenderFloodAlert.ino`, `WebServerReciever.ino` | Arduino-style structure | High | Exact board SKU not stated |
| Water sensor is analog on GPIO 34 | `TinyMLSenderFloodAlert.ino` | `SENSOR_PIN 34`, `analogRead()` | High | Single sensor only |
| Sender performs TinyML inference on-device | `TinyMLSenderFloodAlert.ino`, `model.tflite`, `TinyMLSenderFloodAlert.h`, `train_and_export.py` | `runInference()`, `modelInit()` | High | Model export path is present |
| Model trained from CSV with one input feature | `train_and_export.py`, `flood_sustained_5000.csv` | `X = df[["raw_value"]]` | High | Only one scalar feature |
| Model has 3 classes | `TinyMLSenderFloodAlert.ino`, `train_and_export.py` | `N_CLASSES 3`, final dense layer | High | Firmware label text differs for class 1 |
| Sender combines ML with heuristics | `TinyMLSenderFloodAlert.ino`, `TinyMLSenderFloodAlert.txt` | `detectRisingTrendNearSubmerged()`, `contactSettled()`, `mlFlashConsecutive` | High | Strong design feature |
| LoRa frequency is 433 MHz | Both `.ino` files | `LoRa.begin(433E6)` | High | Both sides aligned |
| CRC is enabled | Both `.ino` files | `LoRa.enableCrc()` | High | Confirmed |
| Receiver explicitly sets SF7 and BW125k | `WebServerReciever.ino` | `LoRa.setSpreadingFactor(7)`, `LoRa.setSignalBandwidth(125E3)` | High | Sender side not explicit |
| Communication is raw LoRa, not LoRaWAN | Both `.ino` files | `LoRa.h`, plaintext packet strings | High | Major PPT mismatch |
| Receiver bridges LoRa to WebSocket | `WebServerReciever.ino` | `AsyncWebSocket ws("/ws")`, `ws.textAll(json)` | High | No HTTP route for UI file |
| Dashboard consumes WebSocket JSON | `index.html` | `new WebSocket(WS_URL)`, `processMessage()` | High | Hardcoded endpoint |
| Live mode commands exist in firmware | `WebServerReciever.ino`, `TinyMLSenderFloodAlert.ino` | `sendCommand()`, `checkCommands()` | High | UI does not expose them |
| Dashboard ACK is local-only | `index.html` | ACK button handler | High | No message sent back to receiver |
| Receiver estimates link distance from RSSI/SNR | `WebServerReciever.ino` | `effectiveRssi()`, `estimateDistance()` | High | It is a model estimate, not a measured distance |
| Current repo is not build-complete for sender as-is | `TinyMLSenderFloodAlert.ino`, `TinyMLSenderFloodAlert.h`, `train_and_export.py` | sender includes `"model.h"` | High | Header filename mismatch |
| Random Forest is not used | `train_and_export.py` | dense neural network layers | High | Contradicts PPT slide 11 |
| Battery, solar, siren, node health are not implemented | Whole repo | none found | High | PPT-only claims |
| Training accuracy is not evidenced in repo artifacts | `train_and_export.py` | `print("Accuracy:", acc)` only | High | No saved metrics or report |

## 11. What Was Actually Built

Factual implemented components and features:

- A sender ESP32 sketch that reads one analog water sensor
- A TinyML inference path on the sender using a TFLite-derived embedded model
- Additional false-positive suppression using water-contact settling and rising-trend logic
- LoRa alert packet generation
- LoRa live-data packet generation
- Receiver-side LoRa packet ingestion on an ESP32
- WiFi-based Async WebSocket server on receiver
- Receiver-side text-to-JSON packet conversion
- Browser dashboard with alert card, signal indicator, distance display, sparkline, and logs
- Offline training/export script and a final CSV dataset

What appears partially built:

- remote live-mode control
- dashboard deployment workflow
- ack semantics beyond local UI reset

What appears planned but not implemented:

- LoRaWAN network stack
- siren escalation
- battery / solar subsystem
- node health monitoring
- multi-sensor perception layer

## 12. Missing Pieces / Risks / Weaknesses

### Missing implementation

- No true LoRaWAN stack despite PPT wording
- No siren hardware or control logic
- No battery-level telemetry
- No node-health telemetry
- No extra sensors beyond one analog water sensor
- No persistent backend or database
- No receiver route serving the dashboard file

### Weak documentation

- No README
- No wiring schematic
- No library installation instructions
- No flashing steps
- No test report
- No screenshots with captions

### Unverified assumptions

- Sender radio settings likely rely on defaults for bandwidth/spreading factor
- Dashboard likely opened separately rather than served by receiver
- Water sensor brand may not actually be Hoya
- Distance estimate may be over-interpreted in UI as physical flood proximity

### Probable viva questions on weak spots

- Why does the PPT say LoRaWAN when the code is raw LoRa?
- Where is the `model.h` file expected by the sender sketch?
- Where is the evidence for battery and siren integration?
- How is acknowledgement sent back to the node?
- Why does slide 11 say Random Forest when the training script uses dense layers?

### Honest limitations

- No compile proof in repo
- No runtime screenshots tied to code version
- No saved accuracy metrics
- No formal range test
- No measured packet-loss report
- Hardcoded secrets in source
- XOR command encryption is weak security

### What additional proof would strengthen the report

- Correctly named `model.h`
- README with pinout and flashing steps
- compile logs / board package info
- serial screenshots of sender and receiver during an alert
- field-test logs with range and packet success rate
- schematic or wiring photo with labels
- proof of dashboard hosting path

## 13. Likely Viva Questions with Strong Answers

### 1. Why did you use TinyML if the sensor is only analog?

Because the raw analog value alone is noisy and the sensor shows abrupt first-contact jumps. The project uses TinyML to classify the reading pattern into dry, rain-like, or flood-like states, then adds rule-based confirmation to prevent false alarms.

### 2. Is this project actually LoRaWAN?

No, not in the current repository. The implemented prototype uses raw LoRa point-to-point packets with the `LoRa.h` library. In viva I would say the project demonstrates the LoRa communication concept, but a full LoRaWAN stack is future work.

### 3. What flood classes does the model predict?

The training CSV uses three classes: `flash_flood`, `light_rain_accumulation`, and `normal_dry`. In firmware, class index 1 is labeled `rain_rising`, which is a renamed presentation label for the second class.

### 4. Why is extra rule logic needed if there is already a model?

Because the notes show that the sensor jumps sharply as soon as it touches water. The model alone could misclassify that transition. So the firmware requires settled contact, sustained ML confidence, or a confirmed submerged rising trend before sending an alert.

### 5. How often does the node sample and send data?

The sender loop runs roughly every 500 ms. Live data is throttled to every 2 seconds, and alert messages are throttled to at most once every 5 seconds.

### 6. What exactly is sent in the LoRa packet?

Alert packets carry raw ADC value, percent level, model score, contact flag, status text, and a `millis()` timestamp. Live packets carry raw value, percent, class label, score, contact flag, status text, and timestamp.

### 7. Does the project send battery level or node health?

No. Those are mentioned in the PPT but not implemented in the packet formats or firmware.

### 8. How is the dashboard connected to the receiver?

The receiver runs an Async WebSocket endpoint at `/ws`. The dashboard opens a WebSocket connection to that endpoint and updates the UI whenever JSON messages arrive.

### 9. Is the dashboard served by the ESP32 receiver?

Not from the code in this repo. The receiver starts a web server and WebSocket handler, but there is no route that serves `index.html`. So the dashboard likely needs to be opened separately or hosted elsewhere.

### 10. What is the "distance" shown on the dashboard?

It is not GPS distance and not flood radius. It is a radio-link distance estimate derived from RSSI and SNR using a path-loss model. It should be presented as an approximate link metric, not a precise physical measurement.

### 11. What ML model is used?

The training script builds a small dense neural network with layers of 8, 4, and 3 outputs. It is not a Random Forest, so the PPT should be corrected or carefully explained as outdated.

### 12. Why is there a filename mismatch with the model header?

The training script exports `model.h`, but the repo currently contains `TinyMLSenderFloodAlert.h`. Since the sender includes `model.h`, that file likely needs to be renamed or regenerated before building.

### 13. What are the strongest parts of this project?

The strongest part is the sender-side detection logic. It combines practical sensor behavior knowledge with TinyML and multiple confirmation gates, which is much more robust than a single threshold.

### 14. What are the weakest parts?

The weakest parts are documentation, deployment completeness, and overclaiming in the PPT. The code is stronger than the documentation, but the repo does not fully prove LoRaWAN, siren, battery, or solar support.

### 15. If you had more time, what would you improve first?

I would first align the PPT with the real implementation, add build/run documentation, serve the dashboard directly from the receiver, add packet acknowledgements and retry logic, and implement real battery/node telemetry.

## 14. Conclusion

Final status:

This repository demonstrates a meaningful flood-monitoring prototype with edge inference, LoRa transmission, a receiver bridge, and a real-time dashboard. The sender-side logic is the most technically mature part of the project, especially its handling of sensor false positives through contact settling, trend analysis, and sustained ML confirmation.

Technical maturity:

- Detection logic: relatively strong for a student prototype
- End-to-end demo path: plausible and partially integrated
- Documentation and reproducibility: weak
- Standards compliance with slide claims: weak

Strongest implemented parts:

- hybrid TinyML + rule-based flood confirmation
- clean packet generation and parsing pipeline
- receiver-to-dashboard WebSocket bridge

Weakest / least evidenced parts:

- LoRaWAN claim
- multi-sensor claim
- Random Forest claim
- siren / battery / solar claim
- self-contained build and deployment documentation

Bottom line for viva:

Defend the project as a raw-LoRa ESP32 flood-alert prototype with TinyML-assisted edge classification and a WebSocket dashboard. Do not overclaim LoRaWAN, Random Forest, siren escalation, battery telemetry, or multi-sensor deployment unless you clearly label them as planned or slide-level conceptual extensions.

## D. IMPLEMENTATION EVIDENCE APPENDIX

### Detailed claim-to-file mapping

| Claim | File and line area | Detailed evidence |
|---|---|---|
| Sender uses ESP32 ADC water-sensor input | `TinyMLSenderFloodAlert.ino` lines 16, 356-357, 389 | `SENSOR_PIN 34`, `analogReadResolution(12)`, `analogRead(SENSOR_PIN)` |
| Sender runs 3-class inference | `TinyMLSenderFloodAlert.ino` lines 33-42, 123-140 | `N_CLASSES 3`, label array, `runInference()` loops through 3 outputs |
| Sender uses hardcoded standardization | `TinyMLSenderFloodAlert.ino` lines 29-30, 111-114 | mean/std constants and `normalizeSensor()` |
| Sender mitigates false positives with contact settling | `TinyMLSenderFloodAlert.ino` lines 64-95, 172-197, 415-420 | threshold constants, `updateContactState()`, `contactSettled()`, `confirmWaterContact()`, sustained ML counter |
| Sender performs trend-based flood detection | `TinyMLSenderFloodAlert.ino` lines 199-223, 426-429 | `detectRisingTrendNearSubmerged()` and loop call |
| Sender sends alert packets only after confirmation | `TinyMLSenderFloodAlert.ino` lines 263-279, 444-447 | `sendFlashFlood()` and alert gate |
| Sender can send live packets | `TinyMLSenderFloodAlert.ino` lines 282-302, 449-451 | `sendLiveData()` and live-feed conditional |
| Sender accepts remote commands | `TinyMLSenderFloodAlert.ino` lines 305-347 | parses LoRa payload, handles `LIVE_ON` / `LIVE_OFF`, returns ACK |
| Receiver starts WiFi and WebSocket bridge | `WebServerReciever.ino` lines 24-25, 302-317 | `AsyncWebServer`, `AsyncWebSocket`, `WiFi.begin`, `server.begin` |
| Receiver uses 433 MHz LoRa with SF7/BW125k | `WebServerReciever.ino` lines 319-335 | `LoRa.begin(433E6)`, `setSpreadingFactor(7)`, `setSignalBandwidth(125E3)` |
| Receiver parses text packets into JSON | `WebServerReciever.ino` lines 156-247 | `buildJsonFromMsg()` |
| Receiver forwards packets to browser clients | `WebServerReciever.ino` lines 403-406 | `ws.textAll(json)` |
| Receiver supports encrypted command relay | `WebServerReciever.ino` lines 75-85, 249-289, 373-398 | `sendCommand()`, WebSocket event handler, decrypt-and-log path |
| Dashboard consumes WebSocket packets | `index.html` lines 632, 897-997 | hardcoded `WS_URL`, `processMessage()`, `socket.onmessage` |
| Dashboard alert acknowledge is local only | `index.html` lines 1002-1007 | no outgoing WebSocket send from ACK handler |
| Dashboard has no live-mode controls | `index.html` whole file, especially no `socket.send("LIVE_ON")` usage | only receiver firmware can process those commands; UI does not issue them |
| Training script uses dense neural network, not RF | `train_and_export.py` lines 34-37 | two hidden dense layers and softmax output |
| Training uses one feature `raw_value` | `train_and_export.py` lines 11-23 | only one scalar feature is extracted and standardized |
| Training script exports `model.h` | `train_and_export.py` lines 73-98 | generator writes `model.h` to root |
| Sender include expects `model.h` but repo contains different filename | `TinyMLSenderFloodAlert.ino` line 5, root file list | build completeness risk |
| Final CSV labels differ from some notes scenarios | `flood_sustained_5000.csv`, `TinyMLSenderFloodAlert.txt` | CSV has 3 final labels; notes mention `heavy_rain_fast_rise` and `sensor_fully_submerged` too |

### Evidence confidence summary

- High confidence:
  - sensor node flow
  - LoRa packet flow
  - WebSocket bridge
  - training script architecture
  - missing siren / battery telemetry

- Medium confidence:
  - intended deployment workflow
  - model-to-firmware reproducibility details because header filename is mismatched
  - whether slide 6 images are implementation screenshots or photos

- Low confidence:
  - exact hardware brand of the sensor
  - actual field range achieved

## E. VIVA PREPARATION APPENDIX

### Likely questions

1. Why did you choose raw LoRa instead of WiFi or GSM at the sensor node?
2. How does the project avoid false alarms from noisy water contact?
3. Why is TinyML used if there is only one sensor?
4. What are the three model classes?
5. Is the system really LoRaWAN?
6. What exactly happens when an alert is detected?
7. What data is shown on the dashboard?
8. How is acknowledgement handled?
9. Why is distance shown, and how reliable is it?
10. What is missing from the current prototype?
11. What would be needed to convert this into a real field system?
12. Why is slide 11 inconsistent with the training code?

### Strong answers

Use the answers in Section 13 directly. For viva, the safest position is:

- say "ESP32 plus raw LoRa prototype" instead of "fully deployed LoRaWAN network"
- say "dense neural network" instead of "Random Forest"
- say "single analog water sensor with hybrid ML + rule confirmation"
- say "dashboard ack is local UI only in the current repo"
- say "battery, siren, and solar were planned extensions, not repo-confirmed implementation"

### Weak-area defenses

If asked about LoRaWAN:

"Our current codebase implements the radio link and dashboard bridge using raw LoRa. The presentation uses LoRaWAN language at the architecture level, but the checked-in firmware is still at the prototype stage and does not yet include a full LoRaWAN stack."

If asked about Random Forest:

"The current final training script uses a small dense neural network for TinyML deployment. If Random Forest was discussed earlier in design, it is not what the present repo trains and exports."

If asked about siren activation:

"The repo does not contain siren control logic. That is part of the planned escalation workflow, not the confirmed implementation."

If asked about battery and solar:

"The PPT includes deployment planning for power autonomy, but the present repository does not implement battery telemetry or solar charging control."

If asked about missing `model.h`:

"The training script exports `model.h`, but the checked-in header file appears under a different filename. That is a packaging issue in the repo, not a design limitation of the model itself."

If asked about validation:

"The strongest validation evidence in the repo is the dataset, sensor behavior notes, and the sender's mitigation logic. What is still missing is a formal field-test report with measured range, packet loss, and end-to-end demo logs."

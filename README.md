# SynapSense

**A wrist-worn system for seizure detection and alerting**
*Embedded Challenge, Fall 2026*

> ⚠️ **Educational prototype. This is NOT a medical device.** SynapSense detects motion patterns that are *correlated* with certain seizures. It does not measure brain activity, cannot diagnose epilepsy, and must never be relied on for safety or medical decisions.

---

## Overview

SynapSense is a compact wrist wearable built around the **Seeed Studio XIAO nRF52840 Sense**. It continuously samples the on-board IMU, extracts features from short time windows, and runs a staged classifier. When a sustained pattern is sufficiently consistent with a target seizure pattern, the device logs an event, alerts the wearer locally, and sends a notification over Bluetooth Low Energy (BLE) to a paired phone.

### Detection scope

| Target | Status |
|---|---|
| Generalized tonic-clonic (GTC) | **Primary target** |
| Focal-to-bilateral tonic-clonic | **Primary target** (once the bilateral convulsive phase begins) |
| Selected focal motor / tonic events | Secondary research target (needs a person-specific pattern) |
| Absence, most focal-aware, epileptic spasms | Not reliably detectable with a wrist IMU |

**Known limitations**

- Many seizures produce little or no distinctive wrist movement, so this is not a stand-alone detector for every seizure type.
- The device will not provide advance warning and may miss the initial focal phase.
- Exercise, brushing teeth, vigorous hand movements, loose fit, and sensor artifacts can cause false alarms. The design reduces these but cannot eliminate them.

---

## Hardware

| Component | Notes |
|---|---|
| **Seeed Studio XIAO nRF52840 Sense** | Make sure you have the **Sense** version, not the standard XIAO nRF52840. |
| On-board 6-DoF IMU | 3-axis accelerometer + 3-axis gyroscope, the primary sensor |
| On-board microphone | Optional, contextual research only. Not a seizure trigger (privacy concerns, misses quiet events). |
| BLE (nRF52840) | Link to smartphone |
| LiPo battery | Housed in the enclosure |
| 3D-printed enclosure | Houses controller and battery |
| 22 mm watch strap | Standard size |
| LED / vibration motor | Local feedback to the wearer |

**Optional external sensors (not required):** PPG heart rate/SpO₂, skin temperature, EDA. The Sense board has none of these built in, so adding them requires extra wiring, mechanical integration, and power budgeting.

---

## How it works

```
 IMU  ──►  Signal processing  ──►  Event classifier  ──►  BLE connection  ──►  Phone alerts
(accel + gyro)  (filter, features)    (staged detector)      (notification)      (nRF Connect)
```

1. **Acquire**: synchronized 3-axis accel and gyro samples at 25-100 Hz (final rate chosen after power and sensor testing).
2. **Preprocess**: bias removal, filtering, acceleration-magnitude and angular-rate-magnitude computation, missing/saturated-sample detection.
3. **Window and extract features**: overlapping 2-5 s windows; signal energy, peak-to-peak amplitude, variance, dominant frequency, periodicity, jerk, axis relationships, duration.
4. **Candidate stage**: flags unusually intense or rhythmic movement.
5. **Confirmation stage**: checks the pattern persists and matches the expected signature (tonic-to-clonic evolution).
6. **Context checks**: activity state, device fit, sensor quality, and wearer cancellation of a preliminary alert.
7. **Declare event**: if confidence stays above a calibrated threshold for a defined duration, timestamp the event, save a short sensor-data window, and start the alert workflow.

The first version uses a **transparent rule-based detector**. It can later be swapped for or augmented with a TinyML classifier once representative data has been collected.

### False-alarm mitigation

- **Multi-feature confirmation**: no single acceleration spike triggers an alert
- **Persistence and sequence logic**: isolated impacts and brief movements are rejected
- **Personal calibration**: thresholds tuned to the individual
- **Activity-aware logic**: activity used as context, not as a blanket suppressor
- **Sensor-quality checks**: loose/removed device, clipping, dropouts, low battery. Faults are reported separately from seizure alerts.
- **Two-stage alert**: local prompt with a short, configurable cancel window. Cancellation is *not required* to confirm an event, since the wearer may be unable to respond.
- **Hysteresis and cooldown**: separate trigger/reset thresholds; no repeated alerts for one continuous event

---

## Alerts

| Channel | Status |
|---|---|
| On-device LED / vibration | **Required** |
| Smartphone BLE notification | **Required** (event time, confidence, battery status) |
| Audible alert | Future |
| Caregiver / family push or SMS | Future |
| Escalation workflow | Future |
| Emergency services (911) | Future. Not enabled by default in a student prototype. |

No custom phone app is needed. Use a generic BLE app such as **nRF Connect** (free, iOS/Android) to receive notifications.

---

## Repository structure

> Adjust to match your actual layout.

```
SynapSense/
├── README.md
├── platformio.ini
├── src/
│   ├── main.cpp            # Main loop, scheduling, power management
│   ├── imu.cpp / imu.h     # IMU acquisition + windowed buffer
│   ├── features.cpp / .h   # Feature extraction
│   ├── classifier.cpp / .h # Candidate + confirmation stages
│   ├── alerts.cpp / .h     # LED / vibration handling
│   └── ble.cpp / .h        # BLE service and notifications
├── include/
├── hardware/
│   └── enclosure/          # 3D-printable enclosure files (STL/STEP)
├── docs/
│   └── SynapSense_OnePager.pdf
└── data/                   # Optional recorded test windows
```

---

## Getting started

### Prerequisites

- [VS Code](https://code.visualstudio.com/) with the [PlatformIO extension](https://platformio.org/install/ide?install=vscode)
- XIAO nRF52840 **Sense** board and USB-C cable
- A smartphone with **nRF Connect**

### Build and flash

1. Clone the repo:
   ```bash
   git clone https://github.com/<your-username>/SynapSense.git
   cd SynapSense
   ```
2. Open the folder in VS Code with PlatformIO.
3. Confirm the board and framework in `platformio.ini`. Two frameworks are available (Arduino, or Mbed over Arduino). If using Mbed, select **"XIAO nRF52840 Sense mbed"**. Refer to the setup guide provided separately for the exact board ID.
   ```ini
   ; platformio.ini (example, confirm values against the course setup guide)
   [env:xiao_sense]
   platform = nordicnrf52
   board = <XIAO nRF52840 Sense board ID>
   framework = arduino
   monitor_speed = 115200
   ```
4. Build and upload:
   ```bash
   pio run -t upload
   pio device monitor
   ```

### Connecting to your phone

1. Power the device and open **nRF Connect**.
2. Scan and connect to the device (name: `SynapSense`, or whatever you set in `ble.cpp`).
3. Enable notifications on the event characteristic.
4. Trigger a test event (e.g., sustained rhythmic shaking of the wrist) and confirm the notification arrives.

---

## Project deliverables

| # | Deliverable | Points | Status |
|---|---|---|---|
| 1 | 3D-printed enclosure (controller + battery) with 22 mm watch strap | 10 | ☐ |
| 2 | One-page PDF describing what the device detects and how | 15 | ☐ |
| 3 | PlatformIO project set up for XIAO nRF52840 Sense | 5 | ☐ |
| 4 | IMU data acquisition and real-time storage of the data window | 20 | ☐ |
| 5 | Classifier / signal processing to trigger on seizure patterns | 20 | ☐ |
| 6 | BLE connection and notification forwarding to phone | 20 | ☐ |
| 7 | Efficient use of hardware (LEDs, timers, GPIO, low power) | 10 | ☐ |

---

## Validation and testing

- Test against everyday activities (walking, running, cycling, brushing teeth, typing, gesturing) to measure false-trigger rates.
- Use simulated convulsive-style motion (sustained, rhythmic, high-amplitude shaking) to verify detection and latency.
- Log trigger/reset thresholds, detection latency, and battery life.
- Any real seizure data must be clinician-reviewed and collected with appropriate consent. This prototype has no clinical validation.

---

## References

- CDC, [Types of Seizures](https://www.cdc.gov/epilepsy/about/types-of-seizures.html) (May 15, 2024)
- Epilepsy Foundation, [Types of Seizures](https://www.epilepsy.com/what-is-epilepsy/seizure-types)
- ILAE, [Updated classification of epileptic seizures: Position paper](https://pmc.ncbi.nlm.nih.gov/articles/PMC12169392/)
- AES, Epilepsy Foundation, and Danny Did Foundation, [Position Statement on Noninvasive Seizure Detection/Alerting Devices](https://cms.aesnet.org/about/about-aes/position-statements/noninvasive-seizure-detectionalerting-devices)
- [Automated seizure detection using wearable devices: updated systematic review and meta-analysis (2026)](https://pmc.ncbi.nlm.nih.gov/articles/PMC13350324/)

---

## Team

<!-- Add names / contact info -->

## License

<!-- Choose a license, e.g. MIT -->

---

*SynapSense is a concept design for an educational embedded-systems challenge. It is not intended for clinical or safety-critical use.*

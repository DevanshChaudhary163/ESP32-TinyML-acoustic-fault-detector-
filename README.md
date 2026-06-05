# ESP32 TinyML Acoustic Fault Detector

A real-time embedded TinyML acoustic fault detection system built using an ESP32, INMP441 I2S microphone, Edge Impulse, ESP-IDF, FreeRTOS, and SD card logging.

The system listens to audio from a machine or environment, runs an on-device machine learning model, classifies the sound as `background`, `normal`, or `faulty`, applies confidence-based smoothing, and logs prediction results to an SD card as a CSV file.

---

## Project Overview

This project implements a complete embedded machine learning pipeline, starting from raw audio data collection and ending with real-time on-device fault detection.

The system was built in multiple phases:

1. Microphone testing using the INMP441 I2S microphone
2. SD card testing and FAT32-based storage
3. WAV audio dataset recording on ESP32
4. Dataset collection for `background`, `normal`, and `faulty` sounds
5. Model training using Edge Impulse
6. Model deployment to ESP32 using ESP-IDF
7. Real-time live inference
8. Microphone volume debugging
9. Confidence-based prediction smoothing
10. SD card CSV logging
11. FreeRTOS queue-based logging architecture

The final firmware runs fully offline on the ESP32 without requiring cloud processing.

---

## Features

- Real-time audio capture using INMP441 I2S microphone
- 16 kHz audio sampling
- Edge Impulse TinyML model deployed on ESP32
- Three-class acoustic classification:
  - `background`
  - `normal`
  - `faulty`

- Live microphone level monitoring:
  - average absolute amplitude
  - peak amplitude
  - RMS value

- Confidence thresholding
- Rolling-window prediction smoothing
- Stable status decision logic
- SD card CSV logging
- FreeRTOS queue-based logging task
- Works without Wi-Fi or cloud connection
- Built using ESP-IDF

---

## Hardware Used

| Component              | Purpose                                |
| ---------------------- | -------------------------------------- |
| ESP32 Dev Board        | Main microcontroller                   |
| INMP441 I2S Microphone | Audio input                            |
| MicroSD Card Module    | CSV/data storage                       |
| MicroSD Card           | Stores WAV samples and prediction logs |

---

The SD card SPI speed was reduced to improve reliability with jumper wires and the microSD card module.

```cpp
host.max_freq_khz = 400;
```

This helped avoid SD card CRC errors during initialization and logging.

---

## System Architecture

```text
INMP441 Microphone
        |
        v
ESP32 I2S Audio Capture
        |
        v
Audio Sample Buffer
        |
        v
Mic Level Calculation
        |
        v
Edge Impulse TinyML Classifier
        |
        v
Instant Prediction
        |
        v
Confidence Thresholding
        |
        v
Prediction Smoothing Window
        |
        v
Stable Status Decision
        |
        v
FreeRTOS Queue
        |
        v
SD Card Logging Task
        |
        v
predictions.csv
```

---

## Model Classes

The model classifies audio into three categories:

| Class        | Description                                 |
| ------------ | ------------------------------------------- |
| `background` | Idle sound, silence, or environmental noise |
| `normal`     | Normal operating sound                      |
| `faulty`     | Abnormal or fault-like sound                |

---

## Dataset Collection

Audio samples were collected using the ESP32 and INMP441 microphone.

The dataset contained three categories:

| Class      | Description                     |
| ---------- | ------------------------------- |
| Background | Room noise, silence, idle sound |
| Normal     | Normal operating sound          |
| Faulty     | Fault-like or abnormal sound    |

The ESP32 was first used as a dataset recorder. Audio was captured from the INMP441 microphone and saved as WAV files to the SD card. These files were later uploaded to Edge Impulse for model training.

---

## Edge Impulse Model

The model was trained using Edge Impulse with audio classification blocks.

The final model was exported as a C++ library and integrated into an ESP-IDF project.

Final reported model testing accuracy:

```text
72.55%
```

After deployment, prediction smoothing improved real-world stability by reducing false triggers from single incorrect predictions.

---

## Prediction Smoothing

Instead of trusting a single prediction, the system uses a rolling prediction window.

Current smoothing settings:

```cpp
#define SMOOTHING_WINDOW_SIZE    5
#define CONFIDENCE_THRESHOLD     0.60f
#define FAULT_TRIGGER_COUNT      3
#define NORMAL_TRIGGER_COUNT     3
#define BACKGROUND_TRIGGER_COUNT 3
```

This means the firmware looks at the last 5 confident predictions and declares a stable status only if a class appears at least 3 times.

Example:

```text
Smoothing window: background=0 normal=1 faulty=4 unknown=0 / 5
STABLE STATUS: FAULT_DETECTED
```

This reduces false alarms caused by occasional wrong predictions.

---

## Instant Status vs Stable Status

The firmware prints two types of status.

The instant status is the result of the current inference window.

```text
INSTANT STATUS: FAULTY
```

The stable status is the smoothed result based on the recent prediction history.

```text
STABLE STATUS: FAULT_DETECTED
```

The stable status is more reliable and should be used for actual fault decisions.

---

## SD Card Logging

The system logs every prediction cycle to:

```text
/sdcard/predictions.csv
```

CSV header:

```csv
timestamp_ms,avg_abs,peak,rms,background,normal,faulty,instant_status,stable_status
```

Example row:

```csv
23456,310,4200,610.25,0.031,0.122,0.847,FAULTY,FAULT_DETECTED
```

### Logged Fields

| Field          | Description                       |
| -------------- | --------------------------------- |
| timestamp_ms   | Time since boot in milliseconds   |
| avg_abs        | Average absolute microphone level |
| peak           | Peak microphone level             |
| rms            | RMS microphone level              |
| background     | Model confidence for background   |
| normal         | Model confidence for normal       |
| faulty         | Model confidence for faulty       |
| instant_status | Current window prediction         |
| stable_status  | Smoothed system status            |

---

## FreeRTOS Queue-Based Logging

The final firmware uses a FreeRTOS queue to separate inference from SD card writing.

Before FreeRTOS queue logging:

```text
Inference directly wrote to SD card
```

After FreeRTOS queue logging:

```text
Inference code
    |
    v
prediction_result_t structure
    |
    v
FreeRTOS Queue
    |
    v
logging_task
    |
    v
SD card CSV file
```

This improves firmware structure because SD card writes can be slow. The inference path no longer directly handles file writing.

## Example Serial Output

<img width="1433" height="671" alt="WhatsApp Image 2026-06-05 at 13 52 44" src="https://github.com/user-attachments/assets/1ded35c9-bb78-4f2b-8f6b-6fc810b6072f" />

<img width="1433" height="671" alt="WhatsApp Image 2026-06-05 at 13 52 44" src="https://github.com/user-attachments/assets/3f2e1ba8-2245-445a-9a26-0b9463e24225" />


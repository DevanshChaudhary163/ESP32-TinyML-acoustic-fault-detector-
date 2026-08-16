# ESP32 TinyML Real-Time Acoustic Fault Detector

[![MCU](https://img.shields.io/badge/MCU-ESP32--WROOM--32-E7352C?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/en/products/socs/esp32)
[![TinyML](https://img.shields.io/badge/TinyML-Edge%20Impulse%20%2F%20TFLite%20Micro-00C4B4?style=for-the-badge&logo=tensorflow&logoColor=white)](https://edgeimpulse.com/)
[![RTOS](https://img.shields.io/badge/RTOS-FreeRTOS-326CE5?style=for-the-badge&logo=freertos&logoColor=white)](https://www.freertos.org/)
[![Framework](https://img.shields.io/badge/Framework-ESP--IDF%20v5.x-E7352C?style=for-the-badge&logo=espressif&logoColor=white)](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/)
[![Language](https://img.shields.io/badge/Language-C%2B%2B%20%2F%20C-00599C?style=for-the-badge&logo=cplusplus&logoColor=white)](https://isocpp.org/)
[![Sensor](https://img.shields.io/badge/Sensor-INMP441%20I2S%20%40%2016kHz-orange?style=for-the-badge)](https://invensense.tdk.com/products/digital/inmp441/)
[![Status](https://img.shields.io/badge/Status-Active%20%2F%20Verified-success?style=for-the-badge)](https://github.com/DevanshChaudhary163/ESP32-TinyML-acoustic-fault-detector-)

> **An end-to-end on-device TinyML acoustic anomaly detection system running on the ESP32. Captures 16 kHz digital audio via an INMP441 I2S MEMS microphone, extracts Mel-Frequency Cepstral Coefficients (MFCC), executes an INT8-quantized neural network in real time, applies confidence thresholding with rolling-window decision smoothing, and asynchronously logs telemetry to a FAT32 MicroSD card via FreeRTOS queues.**

---

<p align="center">
  <img src="https://github.com/user-attachments/assets/1ded35c9-bb78-4f2b-8f6b-6fc810b6072f" alt="Serial Output - Healthy State" width="760" />
  <br />
  <em>Figure 1: Live ESP32 serial console showing real-time microphone level metrics, class probabilities, instant status, and smoothed stable status.</em>
</p>

---

## Table of Contents

- [1. Project Overview](#1-project-overview)
- [2. Quick Start Guide](#2-quick-start-guide)
- [3. Hardware Specifications & Pinout](#3-hardware-specifications--pinout)
- [4. System & Firmware Architecture](#4-system--firmware-architecture)
- [5. Audio Ingestion & Digital Signal Processing (MFCC)](#5-audio-ingestion--digital-signal-processing-mfcc)
- [6. Edge Impulse Model Training & Quantization](#6-edge-impulse-model-training--quantization)
- [7. Real-Time Signal Level Diagnostics](#7-real-time-signal-level-diagnostics)
- [8. Decision Smoothing & Confidence Logic](#8-decision-smoothing--confidence-logic)
- [9. FreeRTOS Task & Queue-Based Logging](#9-freertos-task--queue-based-logging)
- [10. MicroSD Card Storage & CSV Telemetry](#10-microsd-card-storage--csv-telemetry)
- [11. Repository Structure](#11-repository-structure)
- [12. Demonstration & Console Logs](#12-demonstration--console-logs)
- [13. Completed Project Milestones](#13-completed-project-milestones)
- [14. Future Roadmap](#14-future-roadmap)
- [15. Summary](#15-summary)

---

## 1. Project Overview

Predictive maintenance in industrial automation relies heavily on acoustic vibration monitoring to detect mechanical wear, bearing friction, loose fittings, and motor rotor imbalances before catastrophic failure occurs. Traditional solutions stream raw audio to the cloud, introducing high latency, significant bandwidth costs, and privacy vulnerabilities.

This project delivers a **100% offline, on-device Edge AI acoustic condition monitoring system** engineered on the **ESP32 dual-core microcontroller**.

```mermaid
flowchart LR
    A["INMP441 I2S Mic<br/>(16 kHz Mono)"] --> B["ESP32 DMA Sampling<br/>& Gain Scaling"]
    B --> C["MFCC Feature Extraction<br/>(32 Filters, 13 Coeffs)"]
    C --> D["TFLite-Micro NN<br/>(INT8 Quantized)"]
    D --> E["Rolling-Window<br/>Decision Smoothing"]
    E --> F["FreeRTOS Queue<br/>(Decoupled Logging)"]
    F --> G["MicroSD Card<br/>(predictions.csv)"]
```

### Key Engineering Features
* **Zero Cloud Dependency:** Operates fully standalone in remote environments with zero network requirements.
* **Low-Latency Edge Inference:** 1-second rolling audio capture and classification cycle.
* **Robust Signal Preprocessing:** 24-bit to 16-bit normalization with bit-shifting (`>> 14`), software gain multipliers, and dynamic clamping.
* **Rolling-Window Anti-Glitch Smoothing:** Eliminates transient acoustic spikes using a 5-window rolling vote before declaring a stable fault condition.
* **Asynchronous FreeRTOS I/O Decoupling:** FreeRTOS inter-task queues isolate time-sensitive DSP/ML inference from blocking SPI SD card writes.

---

## 2. Quick Start Guide

### 1. Prerequisites
* **Development Framework:** [ESP-IDF v5.x](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/) (configured with environment variables).
* **Hardware:** ESP32 development board, INMP441 I2S microphone module, SPI MicroSD card module, FAT32-formatted MicroSD card (Class 10 recommended).

### 2. Clone & Build
```bash
# Clone the repository
git clone https://github.com/DevanshChaudhary163/ESP32-TinyML-acoustic-fault-detector-.git
cd ESP32-TinyML-acoustic-fault-detector-/FIRMWARE/LIVE_INFERENCE

# Set target microcontroller
idf.py set-target esp32

# Build the firmware
idf.py build
```

### 3. Flash & Monitor
Connect your ESP32 board over USB (e.g., `/dev/ttyUSB0` or `COM3` on Windows) and run:
```bash
idf.py -p COM3 flash monitor
```

To exit the serial monitor, press `Ctrl + ]`.

---

## 3. Hardware Specifications & Pinout

<div align="center">

| Subsystem | Component | Key Specification |
| :--- | :--- | :--- |
| **Main Processing Unit** | ESP32-WROOM-32 | Dual-core Tensilica Xtensa LX6 @ 240 MHz, 520 KB SRAM, 4 MB Flash |
| **Acoustic Sensor** | INMP441 MEMS Microphone | High-precision I2S digital output, 61 dBA SNR, 60 Hz – 15 kHz flat response |
| **Data Logging Storage** | MicroSD Card SPI Adapter | FAT32 file system, buffered SPI interface @ 400 kHz |
| **Operating System** | FreeRTOS on ESP-IDF | Preemptive multitasking, inter-task queues, hardware timers |

</div>

### Hardware Wiring Reference

```mermaid
flowchart TD
    subgraph ESP32["ESP32 Development Board"]
        P26["GPIO 26 (I2S BCLK)"]
        P25["GPIO 25 (I2S WS)"]
        P33["GPIO 33 (I2S DIN)"]
        
        P19["GPIO 19 (SPI MISO)"]
        P23["GPIO 23 (SPI MOSI)"]
        P18["GPIO 18 (SPI SCLK)"]
        P5["GPIO 5  (SPI CS)"]
        
        V33["3.3V Rail"]
        GND["GND Rail"]
    end

    subgraph INMP441["INMP441 I2S MEMS Microphone"]
        MIC_SCK["SCK / BCLK"]
        MIC_WS["WS / LRCLK"]
        MIC_SD["SD / DIN"]
        MIC_LR["L/R Select (GND = Left Channel)"]
        MIC_VDD["VDD (3.3V)"]
        MIC_GND["GND"]
    end

    subgraph SD_MOD["MicroSD Card Module (SPI)"]
        SD_MISO["MISO"]
        SD_MOSI["MOSI"]
        SD_SCK["SCK / CLK"]
        SD_CS["CS"]
        SD_VCC["VCC (3.3V / 5V)"]
        SD_GND["GND"]
    end

    P26 <-->|Bit Clock| MIC_SCK
    P25 <-->|Word Select| MIC_WS
    P33 <-->|Serial Data| MIC_SD
    V33 --- MIC_VDD
    GND --- MIC_GND
    GND --- MIC_LR

    P19 <-->|Master In Slave Out| SD_MISO
    P23 <-->|Master Out Slave In| SD_MOSI
    P18 <-->|SPI Clock| SD_SCK
    P5 <-->|Chip Select| SD_CS
    V33 --- SD_VCC
    GND --- SD_GND
```

### GPIO Pin Mapping Table

| Peripheral | Signal / Function | ESP32 GPIO | Module Pin | Notes |
| :--- | :--- | :---: | :---: | :--- |
| **INMP441** | `I2S_BCLK` (Serial Clock) | **GPIO 26** | `SCK` | Continuous bit clock for audio frame timing |
| **INMP441** | `I2S_WS` (Word Select / L-R) | **GPIO 25** | `WS` | Frame synchronization (16 kHz) |
| **INMP441** | `I2S_DIN` (Data Output) | **GPIO 33** | `SD` | 24-bit audio data output into ESP32 DMA |
| **INMP441** | `L/R` (Channel Select) | — | `L/R` | Tied to `GND` for Mono Left Channel |
| **MicroSD** | `SPI_MISO` (Data Out) | **GPIO 19** | `MISO` | SPI bus master data input |
| **MicroSD** | `SPI_MOSI` (Data In) | **GPIO 23** | `MOSI` | SPI bus master data output |
| **MicroSD** | `SPI_SCLK` (Clock) | **GPIO 18** | `SCK` | SPI clock (configured at 400 kHz) |
| **MicroSD** | `SPI_CS` (Chip Select) | **GPIO 5** | `CS` | Active-low hardware chip select |

> [!TIP]
> The SPI clock frequency for the SD card is intentionally configured to `400 kHz` (`host.max_freq_khz = 400`). This ensures signal integrity and prevents CRC error frames when using standard prototyping jumper wires.

---

## 4. System & Firmware Architecture

The system firmware is designed around FreeRTOS tasks to guarantee determinism in the digital signal acquisition pipeline while isolating slower file I/O operations:

```mermaid
flowchart TD
    subgraph AudioCapture["1. Audio Acquisition & Normalization"]
        A1["INMP441 I2S Audio Stream<br/>(32-bit Slots / 24-bit Data)"] --> A2["DMA Buffer Read<br/><code>i2s_channel_read()</code>"]
        A2 --> A3["Sample Normalization:<br/><code>sample = (raw >> 14) * GAIN</code>"]
        A3 --> A4["16-bit Clamped Buffer<br/>(16,000 Samples @ 16 kHz)"]
    end

    subgraph FeatureAndInference["2. DSP & TinyML Classification"]
        A4 --> B1["Signal Metrics Calculation<br/>(Average Absolute, Peak, RMS)"]
        A4 --> B2["MFCC Feature Extraction<br/>(32 Mel Filterbanks, 13 Coefficients)"]
        B2 --> B3["TFLite-Micro Inference<br/><code>run_classifier()</code>"]
        B3 --> B4["Class Probabilities:<br/><code>background</code> | <code>normal</code> | <code>faulty</code>"]
    end

    subgraph DecisionSmoothing["3. Decision Engine & Confidence Filtering"]
        B4 --> C1{"Max Score >= 0.60?"}
        C1 -- "Yes" --> C2["Map to Detected Class"]
        C1 -- "No" --> C3["Mark as UNCERTAIN"]
        C2 --> C4["Push to 5-Window Circular Buffer"]
        C3 --> C4
        C4 --> C5{"Count >= 3 in Window?"}
        C5 -- "faulty >= 3" --> C6["STABLE: FAULT_DETECTED"]
        C5 -- "normal >= 3" --> C7["STABLE: MACHINE_NORMAL"]
        C5 -- "background >= 3" --> C8["STABLE: BACKGROUND_IDLE"]
        C5 -- "No majority" --> C9["STABLE: UNCERTAIN"]
    end

    subgraph DecoupledStorage["4. FreeRTOS Inter-Task Queue & Storage"]
        C6 --> D1["Package <code>prediction_result_t</code>"]
        C7 --> D1
        C8 --> D1
        C9 --> D1
        D1 --> D2["<code>xQueueSend(prediction_queue)</code>"]
        D2 --> D3["<code>logging_task</code> (FreeRTOS)"]
        D3 --> D4["Append Record to <code>/sdcard/predictions.csv</code>"]
    end
```

---

## 5. Audio Ingestion & Digital Signal Processing (MFCC)

### 1. Raw Audio Preprocessing
The INMP441 outputs audio in standard 32-bit Philips I2S slots where the upper 24 bits represent the audio sample. The firmware applies bit-shifting and software amplification to scale the waveform to standard signed 16-bit PCM:

```cpp
/*
 * Convert 32-bit raw I2S word to scaled 16-bit PCM
 * - Bit-shift right by 14 bits
 * - Apply software gain multiplier (2x)
 * - Clamp within [-32768, 32767]
 */
int32_t sample = raw_i2s_samples[i] >> 14;
sample = sample * SOFTWARE_GAIN;
inference_audio_buffer[samples_collected] = clamp_to_int16(sample);
```

### 2. Mel-Frequency Cepstral Coefficients (MFCC)
Acoustic machine signatures reside across distinct spectral bands. Mel-Frequency Cepstral Coefficients (MFCC) compress raw frequency bins into perceptually weighted representations:

```mermaid
flowchart LR
    S1["Raw Audio<br/>(16,000 samples)"] --> S2["Framing & Windowing<br/>(20ms Frame, 20ms Stride)"]
    S2 --> S3["FFT Computation<br/>(Length: 256)"]
    S3 --> S4["Mel Filterbank<br/>(32 Triangular Filters)"]
    S4 --> S5["Log Energy & DCT"]
    S5 --> S6["650 Feature Vector<br/>(13 Cepstral Coeffs)"]
```

* **Sample Frequency:** 16,000 Hz
* **Frame Length / Stride:** 0.02s (20 ms) / 0.02s (20 ms)
* **FFT Length:** 256 points
* **Mel Filterbank Count:** 32 filters
* **Cepstral Coefficients:** 13
* **Total Feature Vector Size:** 650 values per 1-second sample window

---

## 6. Edge Impulse Model Training & Quantization

The acoustic model was developed and trained through Edge Impulse Studio using real-world audio datasets recorded directly on the ESP32 hardware.

```mermaid
flowchart LR
    subgraph DataCollection["1. Dataset Collection"]
        D1["ESP32 WAV Recorder"] --> D2["SD Card WAV Storage"]
        D2 --> D3["Edge Impulse Studio"]
    end

    subgraph StudioTraining["2. Training & Quantization"]
        D3 --> T1["MFCC Preprocessing"]
        T1 --> T2["1D Convolutional / Dense NN"]
        T2 --> T3["INT8 Quantization (TFLite)"]
    end

    subgraph Deployment["3. Edge Deployment"]
        T3 --> E1["C++ Source Export"]
        E1 --> E2["ESP-IDF Firmware Integration"]
    end
```

### Model Classification Categories

| Class Label | Acoustic Characteristics | Target Operational Condition |
| :--- | :--- | :--- |
| **`background`** | Ambient room noise, airflow, silence, operator voices | Machine powered off / idle |
| **`normal`** | Steady rhythmic hum, smooth motor rotation | Healthy operational machine |
| **`faulty`** | High-frequency squeaks, irregular knocking, friction grind | Bearing fault / mechanical wear |

### Quantization & Model Performance

* **Model Format:** TensorFlow Lite for Microcontrollers (compiled via Edge Impulse EON Compiler)
* **Weight Quantization:** Fully quantized **INT8** arithmetic (weights & activations)
* **Test Set Accuracy:** **72.55%**
* **Inference Latency:** $\approx 40\text{ ms}$ on ESP32 @ 240 MHz

---

## 7. Real-Time Signal Level Diagnostics

In addition to neural network inferences, the firmware computes primary time-domain acoustic metrics to verify sensor health and ambient volume levels:

$$\text{Avg Abs} = \frac{1}{N} \sum_{i=0}^{N-1} |x[i]|, \quad \text{Peak} = \max(|x[i]|), \quad \text{RMS} = \sqrt{\frac{1}{N} \sum_{i=0}^{N-1} x[i]^2}$$

```cpp
static void calculate_and_print_mic_level(int32_t *avg_abs_out, int16_t *peak_out, float *rms_out)
{
    int64_t sum_abs = 0;
    int64_t sum_sq = 0;
    int16_t peak = 0;

    for (int i = 0; i < AUDIO_SAMPLE_COUNT; i++) {
        int16_t sample = inference_audio_buffer[i];
        int32_t abs_sample = abs(sample);

        sum_abs += abs_sample;
        sum_sq += (int64_t)sample * sample;
        if (abs_sample > peak) peak = abs_sample;
    }

    *avg_abs_out = sum_abs / AUDIO_SAMPLE_COUNT;
    *peak_out = peak;
    *rms_out = sqrtf((float)sum_sq / AUDIO_SAMPLE_COUNT);
}
```

---

## 8. Decision Smoothing & Confidence Logic

Single-window machine learning predictions can be vulnerable to brief acoustic anomalies (e.g., a dropped tool, coughing, or electrical noise). To eliminate false alarms, the firmware implements a **confidence-gated rolling-window majority filter**.

```mermaid
flowchart TD
    InferenceResult["Raw ML Prediction<br/>(background, normal, faulty)"] --> Gate{"Confidence >= 0.60?"}
    
    Gate -- "No" --> Unc["Instant Status: UNCERTAIN"]
    Gate -- "Yes" --> Inst["Instant Status: (Highest Class)"]
    
    Unc --> Hist["Append to Circular Window (Size = 5)"]
    Inst --> Hist
    
    Hist --> Eval["Count Class Frequencies in History"]
    
    Eval --> F_Check{"faulty >= 3?"}
    F_Check -- "Yes" --> S_Fault["STABLE STATUS: FAULT_DETECTED"]
    
    F_Check -- "No" --> N_Check{"normal >= 3?"}
    N_Check -- "Yes" --> S_Norm["STABLE STATUS: MACHINE_NORMAL"]
    
    N_Check -- "No" --> B_Check{"background >= 3?"}
    B_Check -- "Yes" --> S_Back["STABLE STATUS: BACKGROUND_IDLE"]
    
    B_Check -- "No" --> S_Unc["STABLE STATUS: UNCERTAIN"]
```

### Smoothing Configuration (`main.cpp`)

```cpp
#define SMOOTHING_WINDOW_SIZE    5      // Evaluates the last 5 confident inferences
#define CONFIDENCE_THRESHOLD     0.60f  // Minimum softmax confidence required (60%)
#define FAULT_TRIGGER_COUNT      3      // Requires >= 3 faulty predictions to declare fault
#define NORMAL_TRIGGER_COUNT     3      // Requires >= 3 normal predictions
#define BACKGROUND_TRIGGER_COUNT 3      // Requires >= 3 background predictions
```

---

## 9. FreeRTOS Task & Queue-Based Logging

Writing to flash media via SPI can encounter intermittent write latencies (ranging from $10\text{ ms}$ up to $250\text{ ms}$ during block allocation). Performing file writes directly inside the inference loop would cause audio buffer overruns and sample drops.

A dedicated FreeRTOS inter-task communication pipeline completely decouples the inference pipeline from the SD card storage engine:

```mermaid
sequenceDiagram
    autonumber
    participant InfTask as Main Task (Inference Loop)
    participant Q as FreeRTOS Queue (prediction_queue)
    participant LogTask as Logging Task (priority 4)
    participant SD as MicroSD Card (SPI FAT32)

    Note over InfTask: Audio Capture (1s) & DSP / ML Inference
    InfTask->>InfTask: Format prediction_result_t
    InfTask->>Q: xQueueSend(prediction_queue, &result, 10ms)
    Note over InfTask: Continues immediately to next audio capture

    Q-->>LogTask: xQueueReceive(portMAX_DELAY) wakes task
    LogTask->>SD: fopen("/sdcard/predictions.csv", "a")
    LogTask->>SD: fprintf(file, "%lld,%ld,%d,%.2f,...\n")
    LogTask->>SD: fclose(file)
    Note over LogTask: Returns to blocked state waiting for next queue entry
```

### FreeRTOS Queue Data Structure

```cpp
typedef struct
{
    int64_t timestamp_ms;      // Time elapsed since boot (milliseconds)
    int32_t avg_abs;           // Average absolute microphone amplitude
    int16_t peak;              // Peak microphone amplitude
    float rms;                 // RMS amplitude
    float background_score;    // Model confidence for background [0.0 - 1.0]
    float normal_score;        // Model confidence for normal [0.0 - 1.0]
    float faulty_score;        // Model confidence for faulty [0.0 - 1.0]
    char instant_status[24];   // Current instantaneous classification
    char stable_status[24];    // Rolling-window smoothed status
} prediction_result_t;
```

---

## 10. MicroSD Card Storage & CSV Telemetry

Every inference event is formatted and committed to the MicroSD card under `/sdcard/predictions.csv`.

### CSV Header & Column Schema

```csv
timestamp_ms,avg_abs,peak,rms,background,normal,faulty,instant_status,stable_status
```

| Field Name | Data Type | Units / Range | Description |
| :--- | :---: | :---: | :--- |
| `timestamp_ms` | `int64` | Milliseconds | Timestamp since system boot |
| `avg_abs` | `int32` | Raw ADC units | Mean absolute amplitude over 16,000 samples |
| `peak` | `int16` | Raw ADC units | Peak instantaneous sample amplitude |
| `rms` | `float` | Amplitude | Root-Mean-Square signal energy |
| `background` | `float` | `0.000 - 1.000` | Model softmax probability for background noise |
| `normal` | `float` | `0.000 - 1.000` | Model softmax probability for healthy operation |
| `faulty` | `float` | `0.000 - 1.000` | Model softmax probability for acoustic fault |
| `instant_status`| `string`| Status Enum | Instantaneous classification for this window |
| `stable_status` | `string`| Status Enum | Smoothed classification across the last 5 cycles |

### Sample Telemetry Rows

```csv
23456,310,4200,610.25,0.031,0.122,0.847,FAULTY,FAULT_DETECTED
24956,305,4150,604.80,0.028,0.115,0.857,FAULTY,FAULT_DETECTED
26456,312,4310,618.10,0.035,0.130,0.835,FAULTY,FAULT_DETECTED
```

---

## 11. Repository Structure

```text
ESP32-TinyML-acoustic-fault-detector-/
│
├── FIRMWARE/
│   └── LIVE_INFERENCE/
│       ├── CMakeLists.txt                 # Top-level ESP-IDF build script
│       ├── sdkconfig.example              # Reference ESP-IDF project configuration
│       │
│       ├── main/
│       │   ├── CMakeLists.txt             # Component registration
│       │   ├── idf_component.yml          # Component dependency manager
│       │   └── main.cpp                   # I2S capture, ML runner, smoothing, FreeRTOS tasks
│       │
│       └── components/
│           └── edge_impulse/              # Edge Impulse C++ SDK & Trained Model
│               ├── CMakeLists.txt
│               ├── edge-impulse-sdk/      # DSP, MFCC routines, TFLite-Micro runtime
│               ├── model-parameters/      # Model variables, thresholds, and metadata
│               └── tflite-model/          # INT8 compiled model graph and operations
│
├── .gitignore
├── LICENSE
└── README.md
```

---

## 12. Demonstration & Console Logs

<p align="center">
  <img src="https://github.com/user-attachments/assets/3f2e1ba8-2245-445a-9a26-0b9463e24225" alt="Serial Output - Fault Detection" width="760" />
  <br />
  <em>Figure 2: Real-time detection of an acoustic machine fault with 84.7% confidence and confirmed smoothed status.</em>
</p>

### Serial Monitor Telemetry Output

```text
I (1420) LIVE_INFERENCE: Capturing 16000 audio samples...
I (2450) LIVE_INFERENCE: Audio capture complete
Mic level - Avg: 310  Peak: 4200  RMS: 610.25

=====================================
Prediction result
=====================================
background: 0.031
faulty: 0.847
normal: 0.122
-------------------------------------
Detected class: faulty
Confidence: 0.847
-------------------------------------
INSTANT STATUS: FAULTY
Smoothing window: background=0 normal=1 faulty=4 unknown=0 / 5
STABLE STATUS: FAULT_DETECTED
I (2510) LIVE_INFERENCE: Logged prediction row to SD card
=====================================
```

---

## 13. Completed Project Milestones

- [x] Hardware validation and I2S digital audio streaming with the INMP441 sensor.
- [x] Raw WAV dataset collection pipeline on ESP32 with FAT32 SD card storage.
- [x] Acoustic dataset curation for three operating states (`background`, `normal`, `faulty`).
- [x] MFCC digital signal processing and feature extraction block optimization.
- [x] INT8 neural network model training in Edge Impulse Studio (72.55% accuracy).
- [x] C++ deployment into an ESP-IDF v5.x real-time application.
- [x] Time-domain signal diagnostic engine (Average Absolute, Peak, RMS amplitude).
- [x] Rolling-window decision smoothing and confidence thresholding engine.
- [x] Multi-threaded FreeRTOS task architecture with non-blocking queue logging.
- [x] SD card CSV telemetry recording for long-term historical analysis.

---

## 14. Future Roadmap

* **Continuous / Ring-Buffer Audio Inference:** Implement double-buffering DMA to achieve continuous sliding-window inference with zero dead time between 1-second capture frames.
* **Acoustic Anomaly Detection (GMM / K-Means):** Integrate unsupervised anomaly detection alongside classification to catch novel unknown fault signatures.
* **BLE / Wi-Fi Alert Dispatch:** Add an asynchronous FreeRTOS network task to broadcast MQTT or BLE notifications upon `FAULT_DETECTED` state transitions.
* **On-Device Audio EQ / Pre-Filtering:** Apply high-pass digital IIR filters to eliminate low-frequency structural rumble below 100 Hz.

---

## 15. Summary

This project showcases a complete, production-style implementation of **Embedded Machine Learning (TinyML) on the ESP32**. By combining digital I2S audio acquisition, Mel-Frequency Cepstral Coefficients, quantized neural network inference, confidence filtering, and FreeRTOS task isolation, the system achieves reliable on-device anomaly detection without needing cloud infrastructure or external computers.

---

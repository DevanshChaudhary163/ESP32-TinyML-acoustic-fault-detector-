#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <stdarg.h>

#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"

#include "driver/i2s_std.h"
#include "driver/gpio.h"

// Edge Impulse includes
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "edge-impulse-sdk/dsp/numpy.hpp"

// =====================
// Edge Impulse printf hook
// =====================
void ei_printf(const char *format, ...)
{
    va_list my_args;
    va_start(my_args, format);
    vprintf(format, my_args);
    va_end(my_args);
}

// =====================
// INMP441 I2S Pins
// =====================
#define I2S_BCLK_PIN GPIO_NUM_26
#define I2S_WS_PIN GPIO_NUM_25
#define I2S_DIN_PIN GPIO_NUM_33

// =====================
// SD Card SPI Pins
// =====================
#define SD_MISO_PIN GPIO_NUM_19
#define SD_MOSI_PIN GPIO_NUM_23
#define SD_SCLK_PIN GPIO_NUM_18
#define SD_CS_PIN GPIO_NUM_5

#define MOUNT_POINT "/sdcard"
#define LOG_FILE_PATH "/sdcard/predictions.csv"

// =====================
// Audio Settings
// =====================
#define SAMPLE_RATE EI_CLASSIFIER_FREQUENCY
#define AUDIO_SAMPLE_COUNT EI_CLASSIFIER_RAW_SAMPLE_COUNT

#define SOFTWARE_GAIN 2
#define I2S_BUFFER_SIZE 256

// =====================
// Decision Smoothing Settings
// =====================
#define SMOOTHING_WINDOW_SIZE 5
#define CONFIDENCE_THRESHOLD 0.60f
#define FAULT_TRIGGER_COUNT 3
#define NORMAL_TRIGGER_COUNT 3
#define BACKGROUND_TRIGGER_COUNT 3

// =====================
// Queue Settings
// =====================
#define PREDICTION_QUEUE_LENGTH 10
#define LOGGING_TASK_STACK_SIZE 4096
#define LOGGING_TASK_PRIORITY 4

static const char *TAG = "LIVE_INFERENCE";

static i2s_chan_handle_t rx_chan;
static bool sd_card_ready = false;

// Raw I2S buffer
static int32_t raw_i2s_samples[I2S_BUFFER_SIZE];

// Final audio buffer passed to Edge Impulse
static int16_t inference_audio_buffer[AUDIO_SAMPLE_COUNT];

// =====================
// Prediction classes
// =====================
typedef enum
{
    CLASS_UNKNOWN = 0,
    CLASS_BACKGROUND,
    CLASS_NORMAL,
    CLASS_FAULTY
} predicted_class_t;

// =====================
// Prediction result structure for FreeRTOS logging queue
// =====================
typedef struct
{
    int64_t timestamp_ms;

    int32_t avg_abs;
    int16_t peak;
    float rms;

    float background_score;
    float normal_score;
    float faulty_score;

    char instant_status[24];
    char stable_status[24];
} prediction_result_t;

static predicted_class_t prediction_history[SMOOTHING_WINDOW_SIZE];
static int history_index = 0;
static int history_count = 0;

// Queue used to send prediction results to SD logging task
static QueueHandle_t prediction_queue = NULL;

// =====================
// Clamp helper
// =====================
static int16_t clamp_to_int16(int32_t value)
{
    if (value > 32767)
    {
        return 32767;
    }

    if (value < -32768)
    {
        return -32768;
    }

    return (int16_t)value;
}

// =====================
// I2S Microphone Init
// =====================
static esp_err_t init_i2s_mic(void)
{
    ESP_LOGI(TAG, "Initializing INMP441 microphone...");
    ESP_LOGI(TAG, "Sample rate from Edge Impulse: %d Hz", SAMPLE_RATE);
    ESP_LOGI(TAG, "Required audio samples: %d", AUDIO_SAMPLE_COUNT);

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(
        I2S_NUM_0,
        I2S_ROLE_MASTER);

    esp_err_t ret = i2s_new_channel(&chan_cfg, NULL, &rx_chan);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2S channel creation failed: %s", esp_err_to_name(ret));
        return ret;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),

        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
            I2S_DATA_BIT_WIDTH_32BIT,
            I2S_SLOT_MODE_MONO),

        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCLK_PIN,
            .ws = I2S_WS_PIN,
            .dout = I2S_GPIO_UNUSED,
            .din = I2S_DIN_PIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };

    ret = i2s_channel_init_std_mode(rx_chan, &std_cfg);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2S std mode init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = i2s_channel_enable(rx_chan);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "I2S channel enable failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "I2S microphone initialized successfully");
    return ESP_OK;
}

// =====================
// SD Card Init
// =====================
static esp_err_t init_sd_card(void)
{
    ESP_LOGI(TAG, "Initializing SD card...");

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024};

    sdmmc_card_t *card = NULL;
    const char mount_point[] = MOUNT_POINT;

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();

    // Keep slow for reliable CSV logging
    host.max_freq_khz = 400;

    spi_bus_config_t bus_cfg = {
        .mosi_io_num = SD_MOSI_PIN,
        .miso_io_num = SD_MISO_PIN,
        .sclk_io_num = SD_SCLK_PIN,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };

    esp_err_t ret = spi_bus_initialize((spi_host_device_t)host.slot, &bus_cfg, SDSPI_DEFAULT_DMA);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to initialize SPI bus: %s", esp_err_to_name(ret));
        return ret;
    }

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = SD_CS_PIN;
    slot_config.host_id = (spi_host_device_t)host.slot;

    ESP_LOGI(TAG, "Mounting SD card filesystem...");

    ret = esp_vfs_fat_sdspi_mount(
        mount_point,
        &host,
        &slot_config,
        &mount_config,
        &card);

    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Failed to mount SD card: %s", esp_err_to_name(ret));
        spi_bus_free((spi_host_device_t)host.slot);
        return ret;
    }

    sdmmc_card_print_info(stdout, card);

    FILE *file = fopen(LOG_FILE_PATH, "r");

    if (file == NULL)
    {
        file = fopen(LOG_FILE_PATH, "w");

        if (file == NULL)
        {
            ESP_LOGE(TAG, "Failed to create prediction log file");
            return ESP_FAIL;
        }

        fprintf(file, "timestamp_ms,avg_abs,peak,rms,background,normal,faulty,instant_status,stable_status\n");
        fclose(file);

        ESP_LOGI(TAG, "Created new prediction log file");
    }
    else
    {
        fclose(file);
        ESP_LOGI(TAG, "Prediction log file already exists");
    }

    ESP_LOGI(TAG, "SD card initialized successfully");
    return ESP_OK;
}

// =====================
// Capture 1 second audio
// =====================
static bool capture_audio_for_inference(void)
{
    int samples_collected = 0;
    size_t bytes_read = 0;

    ESP_LOGI(TAG, "Capturing %d audio samples...", AUDIO_SAMPLE_COUNT);

    while (samples_collected < AUDIO_SAMPLE_COUNT)
    {
        esp_err_t ret = i2s_channel_read(
            rx_chan,
            raw_i2s_samples,
            sizeof(raw_i2s_samples),
            &bytes_read,
            pdMS_TO_TICKS(1000));

        if (ret != ESP_OK)
        {
            ESP_LOGE(TAG, "I2S read failed: %s", esp_err_to_name(ret));
            return false;
        }

        if (bytes_read == 0)
        {
            ESP_LOGE(TAG, "I2S returned 0 bytes");
            return false;
        }

        int samples_read = bytes_read / sizeof(int32_t);

        for (int i = 0; i < samples_read && samples_collected < AUDIO_SAMPLE_COUNT; i++)
        {
            /*
                Must match dataset recorder preprocessing:
                sample = raw_sample >> 14;
                sample = sample * SOFTWARE_GAIN;
            */
            int32_t sample = raw_i2s_samples[i] >> 14;
            sample = sample * SOFTWARE_GAIN;

            inference_audio_buffer[samples_collected] = clamp_to_int16(sample);
            samples_collected++;
        }
    }

    ESP_LOGI(TAG, "Audio capture complete");
    return true;
}

// =====================
// Edge Impulse signal callback
// =====================
static int get_signal_data(size_t offset, size_t length, float *out_ptr)
{
    numpy::int16_to_float(
        &inference_audio_buffer[offset],
        out_ptr,
        length);

    return 0;
}

// =====================
// Mic level calculation + print
// =====================
static void calculate_and_print_mic_level(int32_t *avg_abs_out, int16_t *peak_out, float *rms_out)
{
    int64_t sum_abs = 0;
    int64_t sum_sq = 0;
    int16_t peak = 0;

    for (int i = 0; i < AUDIO_SAMPLE_COUNT; i++)
    {
        int16_t sample = inference_audio_buffer[i];

        int32_t abs_sample = sample;
        if (abs_sample < 0)
        {
            abs_sample = -abs_sample;
        }

        sum_abs += abs_sample;
        sum_sq += (int64_t)sample * sample;

        if (abs_sample > peak)
        {
            peak = abs_sample;
        }
    }

    int32_t avg_abs = sum_abs / AUDIO_SAMPLE_COUNT;
    float rms = sqrtf((float)sum_sq / AUDIO_SAMPLE_COUNT);

    *avg_abs_out = avg_abs;
    *peak_out = peak;
    *rms_out = rms;

    printf("Mic level - Avg: %ld  Peak: %d  RMS: %.2f\n",
           (long)avg_abs,
           peak,
           rms);
}

// =====================
// Convert EI label to enum
// =====================
static predicted_class_t label_to_class(const char *label)
{
    if (strcmp(label, "background") == 0)
    {
        return CLASS_BACKGROUND;
    }
    else if (strcmp(label, "normal") == 0)
    {
        return CLASS_NORMAL;
    }
    else if (strcmp(label, "faulty") == 0)
    {
        return CLASS_FAULTY;
    }

    return CLASS_UNKNOWN;
}

// =====================
// Update smoothing history
// =====================
static void update_prediction_history(predicted_class_t predicted_class)
{
    prediction_history[history_index] = predicted_class;

    history_index = (history_index + 1) % SMOOTHING_WINDOW_SIZE;

    if (history_count < SMOOTHING_WINDOW_SIZE)
    {
        history_count++;
    }
}

// =====================
// Get + print stable status from last N predictions
// =====================
static const char *get_and_print_stable_status(void)
{
    int background_count = 0;
    int normal_count = 0;
    int faulty_count = 0;
    int unknown_count = 0;

    for (int i = 0; i < history_count; i++)
    {
        switch (prediction_history[i])
        {
        case CLASS_BACKGROUND:
            background_count++;
            break;

        case CLASS_NORMAL:
            normal_count++;
            break;

        case CLASS_FAULTY:
            faulty_count++;
            break;

        default:
            unknown_count++;
            break;
        }
    }

    printf("Smoothing window: background=%d normal=%d faulty=%d unknown=%d / %d\n",
           background_count,
           normal_count,
           faulty_count,
           unknown_count,
           history_count);

    if (faulty_count >= FAULT_TRIGGER_COUNT)
    {
        printf("STABLE STATUS: FAULT_DETECTED\n");
        return "FAULT_DETECTED";
    }
    else if (normal_count >= NORMAL_TRIGGER_COUNT)
    {
        printf("STABLE STATUS: MACHINE_NORMAL\n");
        return "MACHINE_NORMAL";
    }
    else if (background_count >= BACKGROUND_TRIGGER_COUNT)
    {
        printf("STABLE STATUS: BACKGROUND_IDLE\n");
        return "BACKGROUND_IDLE";
    }
    else
    {
        printf("STABLE STATUS: UNCERTAIN\n");
        return "UNCERTAIN";
    }
}

// =====================
// Send prediction result to logging task
// =====================
static void send_prediction_to_logger(
    int32_t avg_abs,
    int16_t peak,
    float rms,
    float background_score,
    float normal_score,
    float faulty_score,
    const char *instant_status,
    const char *stable_status)
{
    if (prediction_queue == NULL)
    {
        return;
    }

    prediction_result_t result;
    memset(&result, 0, sizeof(result));

    result.timestamp_ms = esp_timer_get_time() / 1000;
    result.avg_abs = avg_abs;
    result.peak = peak;
    result.rms = rms;
    result.background_score = background_score;
    result.normal_score = normal_score;
    result.faulty_score = faulty_score;

    strncpy(result.instant_status, instant_status, sizeof(result.instant_status) - 1);
    strncpy(result.stable_status, stable_status, sizeof(result.stable_status) - 1);

    result.instant_status[sizeof(result.instant_status) - 1] = '\0';
    result.stable_status[sizeof(result.stable_status) - 1] = '\0';

    if (xQueueSend(prediction_queue, &result, pdMS_TO_TICKS(10)) != pdTRUE)
    {
        ESP_LOGW(TAG, "Prediction logging queue full, dropped one log row");
    }
}

// =====================
// SD logging task
// =====================
static void logging_task(void *pvParameters)
{
    prediction_result_t result;

    ESP_LOGI(TAG, "Logging task started");

    while (1)
    {
        if (xQueueReceive(prediction_queue, &result, portMAX_DELAY) == pdTRUE)
        {
            if (!sd_card_ready)
            {
                continue;
            }

            FILE *file = fopen(LOG_FILE_PATH, "a");

            if (file == NULL)
            {
                ESP_LOGE(TAG, "Failed to open prediction log file for appending");
                continue;
            }

            fprintf(file,
                    "%lld,%ld,%d,%.2f,%.3f,%.3f,%.3f,%s,%s\n",
                    result.timestamp_ms,
                    (long)result.avg_abs,
                    result.peak,
                    result.rms,
                    result.background_score,
                    result.normal_score,
                    result.faulty_score,
                    result.instant_status,
                    result.stable_status);

            fclose(file);
            ESP_LOGI(TAG, "Logged prediction row to SD card");
        }
    }
}

// =====================
// Run classifier
// =====================
static void run_live_inference(int32_t avg_abs, int16_t peak, float rms)
{
    signal_t signal;

    signal.total_length = AUDIO_SAMPLE_COUNT;
    signal.get_data = &get_signal_data;

    ei_impulse_result_t result;
    memset(&result, 0, sizeof(result));

    EI_IMPULSE_ERROR res = run_classifier(
        &signal,
        &result,
        false);

    if (res != EI_IMPULSE_OK)
    {
        ESP_LOGE(TAG, "Edge Impulse classifier failed: %d", res);
        return;
    }

    printf("\n=====================================\n");
    printf("Prediction result\n");
    printf("=====================================\n");

    float max_value = 0.0f;
    const char *max_label = "unknown";

    float background_score = 0.0f;
    float normal_score = 0.0f;
    float faulty_score = 0.0f;

    for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++)
    {
        const char *label = result.classification[ix].label;
        float value = result.classification[ix].value;

        printf("%s: %.3f\n", label, value);

        if (strcmp(label, "background") == 0)
        {
            background_score = value;
        }
        else if (strcmp(label, "normal") == 0)
        {
            normal_score = value;
        }
        else if (strcmp(label, "faulty") == 0)
        {
            faulty_score = value;
        }

        if (value > max_value)
        {
            max_value = value;
            max_label = label;
        }
    }

#if EI_CLASSIFIER_HAS_ANOMALY == 1
    printf("anomaly: %.3f\n", result.anomaly);
#endif

    printf("-------------------------------------\n");
    printf("Detected class: %s\n", max_label);
    printf("Confidence: %.3f\n", max_value);

    predicted_class_t instant_class = CLASS_UNKNOWN;

    if (max_value >= CONFIDENCE_THRESHOLD)
    {
        instant_class = label_to_class(max_label);
    }
    else
    {
        instant_class = CLASS_UNKNOWN;
    }

    update_prediction_history(instant_class);

    printf("-------------------------------------\n");

    const char *instant_status_string = "UNCERTAIN";

    if (instant_class == CLASS_FAULTY)
    {
        instant_status_string = "FAULTY";
        printf("INSTANT STATUS: FAULTY\n");
    }
    else if (instant_class == CLASS_NORMAL)
    {
        instant_status_string = "NORMAL";
        printf("INSTANT STATUS: NORMAL\n");
    }
    else if (instant_class == CLASS_BACKGROUND)
    {
        instant_status_string = "BACKGROUND";
        printf("INSTANT STATUS: BACKGROUND\n");
    }
    else
    {
        instant_status_string = "UNCERTAIN";
        printf("INSTANT STATUS: UNCERTAIN\n");
    }

    const char *stable_status_string = get_and_print_stable_status();

    send_prediction_to_logger(
        avg_abs,
        peak,
        rms,
        background_score,
        normal_score,
        faulty_score,
        instant_status_string,
        stable_status_string);

    printf("=====================================\n\n");
}

// =====================
// Main
// =====================
extern "C" void app_main(void)
{
    ESP_LOGI(TAG, "ESP32 TinyML Acoustic Fault Detection - Live Inference");

    ESP_LOGI(TAG, "Edge Impulse model info:");
    ESP_LOGI(TAG, "Sample rate: %d Hz", EI_CLASSIFIER_FREQUENCY);
    ESP_LOGI(TAG, "Raw sample count: %d", EI_CLASSIFIER_RAW_SAMPLE_COUNT);
    ESP_LOGI(TAG, "Number of labels: %d", EI_CLASSIFIER_LABEL_COUNT);

    if (init_i2s_mic() != ESP_OK)
    {
        ESP_LOGE(TAG, "Microphone initialization failed");

        while (1)
        {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    if (init_sd_card() == ESP_OK)
    {
        sd_card_ready = true;
        ESP_LOGI(TAG, "SD logging enabled");
    }
    else
    {
        sd_card_ready = false;
        ESP_LOGW(TAG, "SD logging disabled. Continuing without SD card.");
    }

    prediction_queue = xQueueCreate(PREDICTION_QUEUE_LENGTH, sizeof(prediction_result_t));

    if (prediction_queue == NULL)
    {
        ESP_LOGE(TAG, "Failed to create prediction logging queue");
    }
    else
    {
        ESP_LOGI(TAG, "Prediction logging queue created");

        BaseType_t task_created = xTaskCreate(
            logging_task,
            "logging_task",
            LOGGING_TASK_STACK_SIZE,
            NULL,
            LOGGING_TASK_PRIORITY,
            NULL);

        if (task_created != pdPASS)
        {
            ESP_LOGE(TAG, "Failed to create logging task");
        }
        else
        {
            ESP_LOGI(TAG, "Logging task created");
        }
    }

    vTaskDelay(pdMS_TO_TICKS(1000));

    while (1)
    {
        bool ok = capture_audio_for_inference();

        if (ok)
        {
            int32_t avg_abs = 0;
            int16_t peak = 0;
            float rms = 0.0f;

            calculate_and_print_mic_level(&avg_abs, &peak, &rms);
            run_live_inference(avg_abs, peak, rms);
        }
        else
        {
            ESP_LOGE(TAG, "Audio capture failed, skipping inference");
        }

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

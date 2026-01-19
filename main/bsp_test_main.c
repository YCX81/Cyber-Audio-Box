/*
 * Cyber Audio Box BSP Test Program
 *
 * This program tests all BSP functionalities including:
 * - LCD Display & Touch
 * - SD Card
 * - Audio Codec
 * - PCA9557 IO Expander
 * - QMI8658 IMU Sensor
 */

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#if CONFIG_LV_USE_DEMO_BENCHMARK
#include "demos/lv_demos.h"  // LVGL benchmark demo
#endif

#ifdef CONFIG_BSP_CAMERA_SUPPORT
#include "esp_camera.h"
#include "esp_cache.h"  // for esp_cache_msync() - cache flush for DMA coherency
#endif

// Performance monitoring constants
#define PERFMON_TASK_STACK_SIZE 4096
#define PERFMON_TASK_PRIORITY 2        // Low priority to minimize impact
#define PERFMON_UPDATE_INTERVAL_MS 5000 // 5 seconds
#define PERFMON_MAX_TASKS 20           // Maximum tasks to monitor

static const char *TAG = "BSP_TEST";
static const char *PERFMON_TAG = "PERFMON";

// Event group for synchronization
EventGroupHandle_t test_event_group;

// Display handle for rotation testing
static lv_display_t *g_disp = NULL;

// Camera test globals - LVGL Timer architecture (eliminates lock contention)
static QueueHandle_t frame_queue = NULL;
static TaskHandle_t producer_task_handle = NULL;
static lv_timer_t *s_camera_timer = NULL;   // LVGL timer for display updates
static volatile bool camera_preview_running =
    false;                             // volatile for multi-task visibility
static volatile bool camera_transitioning =
    false;                             // prevent rapid button clicks
static volatile bool camera_first_frame =
    true;                              // delay canvas show until first frame
static lv_obj_t *camera_canvas = NULL; // LVGL canvas widget

// Dual display buffers for camera (true double buffering to eliminate tearing)
static uint8_t *front_buffer = NULL;  // LCD DMA reads from this buffer
static uint8_t *back_buffer = NULL;   // CPU writes to this buffer
static const size_t DISPLAY_BUFFER_SIZE = 320 * 240 * sizeof(uint16_t); // 153600 bytes (150KB per buffer)

// Microphone test globals
static int16_t *mic_record_buffer = NULL;
static size_t mic_record_size = 0;
static lv_obj_t *mic_status_label = NULL;

// Global codec handles (14-handheld pattern - initialized once, reused)
static esp_codec_dev_handle_t g_spk_codec = NULL;
static esp_codec_dev_handle_t g_mic_codec = NULL;

#define LCD_INIT_BIT (1 << 0)
#define TOUCH_INIT_BIT (1 << 1)
#define SDCARD_INIT_BIT (1 << 2)
#define AUDIO_INIT_BIT (1 << 3)
#define IO_EXP_INIT_BIT (1 << 4)
#define IMU_INIT_BIT (1 << 5)
#define CAMERA_INIT_BIT (1 << 6)
#define MIC_INIT_BIT (1 << 7)

/******************************************************************************
 * Performance Monitoring
 *****************************************************************************/

/**
 * @brief Calculate and print real-time CPU usage statistics
 *
 * This function samples task runtime statistics over a short period and
 * calculates the CPU usage percentage for each task. For dual-core ESP32-S3,
 * IDLE0 and IDLE1 tasks represent idle time on Core 0 and Core 1 respectively.
 */
static void print_cpu_usage(void)
{
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    TaskStatus_t *start_array = NULL;
    TaskStatus_t *end_array = NULL;
    UBaseType_t start_count, end_count;
    uint32_t start_time, end_time;
    uint32_t total_elapsed;

    // Allocate arrays for task status
    start_array = heap_caps_malloc(PERFMON_MAX_TASKS * sizeof(TaskStatus_t),
                                   MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    end_array = heap_caps_malloc(PERFMON_MAX_TASKS * sizeof(TaskStatus_t),
                                 MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);

    if (start_array == NULL || end_array == NULL) {
        ESP_LOGE(PERFMON_TAG, "Failed to allocate memory for task arrays");
        goto cleanup;
    }

    // Take first snapshot
    start_count = uxTaskGetSystemState(start_array, PERFMON_MAX_TASKS, &start_time);
    if (start_count == 0) {
        ESP_LOGE(PERFMON_TAG, "Failed to get system state (start)");
        goto cleanup;
    }

    // Wait for sampling period (100ms)
    vTaskDelay(pdMS_TO_TICKS(100));

    // Take second snapshot
    end_count = uxTaskGetSystemState(end_array, PERFMON_MAX_TASKS, &end_time);
    if (end_count == 0) {
        ESP_LOGE(PERFMON_TAG, "Failed to get system state (end)");
        goto cleanup;
    }

    total_elapsed = end_time - start_time;
    if (total_elapsed == 0) {
        ESP_LOGW(PERFMON_TAG, "No time elapsed between snapshots");
        goto cleanup;
    }

    ESP_LOGI(PERFMON_TAG, "========== CPU Usage (100ms sample) ==========");

    float idle0_percent = 0.0f;
    float idle1_percent = 0.0f;

    // Match tasks and calculate delta runtime
    for (int i = 0; i < end_count; i++) {
        for (int j = 0; j < start_count; j++) {
            if (end_array[i].xTaskNumber == start_array[j].xTaskNumber) {
                uint32_t task_time = end_array[i].ulRunTimeCounter -
                                     start_array[j].ulRunTimeCounter;
                float percent = (task_time * 100.0f) / total_elapsed;

                // Track IDLE tasks for per-core calculation
                if (strcmp(end_array[i].pcTaskName, "IDLE0") == 0) {
                    idle0_percent = percent;
                } else if (strcmp(end_array[i].pcTaskName, "IDLE1") == 0) {
                    idle1_percent = percent;
                }

                // Print tasks with > 0.1% usage
                if (percent > 0.1f) {
                    ESP_LOGI(PERFMON_TAG, "  %-16s: %5.2f%%  HWM:%4lu",
                             end_array[i].pcTaskName, percent,
                             (unsigned long)end_array[i].usStackHighWaterMark);
                }
                break;
            }
        }
    }

    // Calculate per-core CPU usage (100% - IDLE percentage)
    float core0_usage = 50.0f - idle0_percent;
    float core1_usage = 50.0f - idle1_percent;
    if (core0_usage < 0) {
        core0_usage = 0;
    }
    if (core1_usage < 0) {
        core1_usage = 0;
    }
    core0_usage = (core0_usage / 50.0f) * 100.0f;
    core1_usage = (core1_usage / 50.0f) * 100.0f;

    ESP_LOGI(PERFMON_TAG, "  Core0: %.1f%% | Core1: %.1f%%", core0_usage, core1_usage);
    ESP_LOGI(PERFMON_TAG, "==============================================");

cleanup:
    if (start_array) {
        heap_caps_free(start_array);
    }
    if (end_array) {
        heap_caps_free(end_array);
    }
#else
    ESP_LOGW(PERFMON_TAG, "Runtime stats not enabled");
#endif
}

/**
 * @brief Display comprehensive memory usage statistics
 */
static void display_memory_stats(void)
{
    size_t total_dram = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    size_t free_dram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t used_dram = total_dram - free_dram;
    size_t dram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    size_t dram_min = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);

    size_t total_psram = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    size_t free_psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t used_psram = total_psram - free_psram;
    size_t psram_largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    size_t psram_min = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM);

    ESP_LOGI(PERFMON_TAG, "========== Memory Status ==========");
    ESP_LOGI(PERFMON_TAG, "DRAM:  %zuKB/%zuKB (%.1f%%) Largest:%zuKB Min:%zuKB",
             used_dram / 1024, total_dram / 1024,
             (float)used_dram / total_dram * 100,
             dram_largest / 1024, dram_min / 1024);
    ESP_LOGI(PERFMON_TAG, "PSRAM: %zuKB/%zuKB (%.1f%%) Largest:%zuKB Min:%zuKB",
             used_psram / 1024, total_psram / 1024,
             (float)used_psram / total_psram * 100,
             psram_largest / 1024, psram_min / 1024);
    ESP_LOGI(PERFMON_TAG, "===================================");
}

/**
 * @brief Print task list with stack watermark and state
 */
static void print_task_list(void)
{
    TaskStatus_t *task_array;
    UBaseType_t task_count;
    uint32_t total_runtime;

    task_count = uxTaskGetNumberOfTasks();
    if (task_count == 0) {
        ESP_LOGW(PERFMON_TAG, "No tasks found");
        return;
    }

    task_array = heap_caps_malloc(task_count * sizeof(TaskStatus_t),
                                  MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (task_array == NULL) {
        ESP_LOGE(PERFMON_TAG, "Failed to allocate task list");
        return;
    }

    task_count = uxTaskGetSystemState(task_array, task_count, &total_runtime);

    ESP_LOGI(PERFMON_TAG, "========== Task List (%lu) ==========",
             (unsigned long)task_count);
    ESP_LOGI(PERFMON_TAG, "%-12s %-8s Pri  HWM", "Name", "State");

    const char *states[] = {"Run", "Ready", "Block", "Susp", "Del", "Inv"};

    for (int i = 0; i < task_count; i++) {
        eTaskState state = task_array[i].eCurrentState;
        const char *state_name = (state <= eInvalid) ? states[state] : "?";

        UBaseType_t hwm = task_array[i].usStackHighWaterMark;
        uint32_t hwm_bytes = hwm * sizeof(StackType_t);
        const char *warn = (hwm_bytes < 256) ? "!" : "";

        ESP_LOGI(PERFMON_TAG, "%-12s %-8s %2lu   %4luB %s",
                 task_array[i].pcTaskName, state_name,
                 (unsigned long)task_array[i].uxCurrentPriority,
                 (unsigned long)hwm_bytes, warn);
    }
    ESP_LOGI(PERFMON_TAG, "=====================================");

    heap_caps_free(task_array);
}

/**
 * @brief Performance monitoring task - runs every 5 seconds
 */
static void perfmon_task(void *pvParameters)
{
    ESP_LOGI(PERFMON_TAG, "Performance monitor started on Core %d", xPortGetCoreID());

    // Initial delay to let system stabilize
    vTaskDelay(pdMS_TO_TICKS(3000));

    while (1) {
        ESP_LOGI(PERFMON_TAG, "");
        ESP_LOGI(PERFMON_TAG, "########## PERFORMANCE REPORT ##########");

        print_cpu_usage();
        display_memory_stats();
        print_task_list();

        ESP_LOGI(PERFMON_TAG, "########################################");
        ESP_LOGI(PERFMON_TAG, "");

        // Wait for remaining interval (subtract 100ms for CPU sampling)
        vTaskDelay(pdMS_TO_TICKS(PERFMON_UPDATE_INTERVAL_MS - 100));
    }
}

// Note: Individual I2C and IO Expander tests removed
// Use bsp_board_init() instead which initializes all peripherals in correct
// order

/******************************************************************************
 * QMI8658 IMU Sensor Test
 *****************************************************************************/
static esp_err_t test_imu_sensor(void)
{
    ESP_LOGI(TAG, "[TEST] Testing QMI8658 IMU Sensor (already initialized by "
             "bsp_board_init)...");

    // Read IMU data to verify sensor is working
    ESP_LOGI(TAG, "[TEST] Reading IMU data...");
    bsp_imu_data_t imu_data;
    esp_err_t ret = bsp_imu_read(&imu_data);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] IMU read failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "[DATA] Accel: X=%.3f, Y=%.3f, Z=%.3f g", imu_data.acc_x,
             imu_data.acc_y, imu_data.acc_z);
    ESP_LOGI(TAG, "[DATA] Gyro:  X=%.3f, Y=%.3f, Z=%.3f dps", imu_data.gyro_x,
             imu_data.gyro_y, imu_data.gyro_z);
    ESP_LOGI(TAG, "[PASS] IMU sensor test OK");

    return ESP_OK;
}

/******************************************************************************
 * Display & Touch Test
 *****************************************************************************/
static esp_err_t test_display(void)
{
    ESP_LOGI(TAG, "[TEST] Initializing Display...");

    lv_display_t *display = bsp_display_start();
    if (display == NULL) {
        ESP_LOGE(TAG, "[FAIL] Display initialization failed");
        return ESP_FAIL;
    }

    // Save display handle for rotation testing
    g_disp = display;

    ESP_LOGI(TAG, "[PASS] Display initialized successfully");

    // Set backlight brightness
    ESP_LOGI(TAG, "[TEST] Setting backlight brightness...");
    bsp_display_brightness_set(80);
    ESP_LOGI(TAG, "[PASS] Backlight set to 80%%");

    xEventGroupSetBits(test_event_group, LCD_INIT_BIT);
    return ESP_OK;
}

static esp_err_t test_touch(void)
{
    ESP_LOGI(TAG, "[TEST] Initializing Touch...");

    lv_indev_t *touch_indev = bsp_display_get_input_dev();
    if (touch_indev == NULL) {
        ESP_LOGE(TAG, "[FAIL] Touch initialization failed");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "[PASS] Touch initialized successfully");
    xEventGroupSetBits(test_event_group, TOUCH_INIT_BIT);
    return ESP_OK;
}

/******************************************************************************
 * SD Card Test
 *****************************************************************************/
static esp_err_t test_sdcard(void)
{
    ESP_LOGI(TAG, "[TEST] Mounting SD Card...");

    esp_err_t ret = bsp_sdcard_mount();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "[WARN] SD Card mount failed or no card inserted");
        return ESP_FAIL;
    }

    sdmmc_card_t *card = bsp_sdcard_get_handle();
    if (card == NULL) {
        ESP_LOGW(TAG, "[WARN] SD Card handle is NULL");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "[PASS] SD Card mounted successfully");
    ESP_LOGI(TAG, "[DATA] SD Card Name: %s", card->cid.name);
    ESP_LOGI(TAG, "[DATA] SD Card Size: %llu MB",
             ((uint64_t)card->csd.capacity) * card->csd.sector_size /
             (1024 * 1024));

    xEventGroupSetBits(test_event_group, SDCARD_INIT_BIT);
    return ESP_OK;
}

/******************************************************************************
 * Audio Codec Initialization (14-handheld pattern)
 *****************************************************************************/
/**
 * @brief Initialize global codec handles once (similar to 14-handheld)
 *
 * Initializes both speaker and microphone codecs and stores them in global
 * variables for reuse. This prevents I2S state conflicts from repeated
 * initialization/deinitialization.
 */
static esp_err_t init_audio_codecs(void)
{
    ESP_LOGI(TAG, "[TEST] Initializing Audio Codecs (global handles)...");

    // Initialize speaker codec
    g_spk_codec = bsp_audio_codec_speaker_init();
    if (g_spk_codec == NULL) {
        ESP_LOGE(TAG, "[FAIL] Speaker codec initialization failed");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "[PASS] Speaker codec initialized");

    // Initialize microphone codec
    g_mic_codec = bsp_audio_codec_microphone_init();
    if (g_mic_codec == NULL) {
        ESP_LOGE(TAG, "[FAIL] Microphone codec initialization failed");
        esp_codec_dev_close(g_spk_codec);
        g_spk_codec = NULL;
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "[PASS] Microphone codec initialized");

    // Set default volume
    esp_codec_dev_set_out_vol(g_spk_codec, 60);
    ESP_LOGI(TAG, "[PASS] Volume set to 60%%");

    xEventGroupSetBits(test_event_group, AUDIO_INIT_BIT);
    return ESP_OK;
}

/******************************************************************************
 * Audio Codec Test (DEPRECATED - kept for reference)
 *****************************************************************************/
/*
 * NOTE: This function is commented out because it conflicts with the global
 * codec handle approach used in 14-handheld. Repeatedly initializing and
 * deinitializing codecs causes I2S state conflicts that prevent
 * recording/playback from working correctly.
 *
 * Use init_audio_codecs() instead to initialize global handles once.
 */
#if 0
static esp_err_t test_audio_codec(void)
{
    ESP_LOGI(TAG, "[TEST] Initializing Audio Codec...");

    esp_codec_dev_handle_t codec = bsp_audio_codec_speaker_init();
    if (codec == NULL) {
        ESP_LOGE(TAG, "[FAIL] Audio codec initialization failed");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "[PASS] Audio codec initialized successfully");

    // Set volume
    ESP_LOGI(TAG, "[TEST] Setting volume to 60%%...");
    esp_codec_dev_set_out_vol(codec, 60);
    ESP_LOGI(TAG, "[PASS] Volume set successfully");

    // Test audio playback with a simple tone
    ESP_LOGI(TAG, "[TEST] Testing audio playback...");

    // Enable power amplifier
    ESP_LOGI(TAG, "[TEST] Enabling power amplifier...");
    bsp_io_expander_set_pa_en(1);
    vTaskDelay(pdMS_TO_TICKS(100));

    // Open codec with sample configuration
    esp_codec_dev_sample_info_t fs = {
        .sample_rate = 16000,
        .channel = 2,
        .bits_per_sample = 16,
    };

    esp_err_t ret = esp_codec_dev_open(codec, &fs);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] Failed to open codec: %s", esp_err_to_name(ret));
        bsp_io_expander_set_pa_en(0);
        return ret;
    }

    // Generate a simple 1kHz test tone (0.5 seconds)
    const int sample_count = 16000 / 2;  // 0.5 seconds at 16kHz
    int16_t* test_tone =
        (int16_t*)heap_caps_malloc(sample_count * 2 * sizeof(int16_t),
                                   MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    if (test_tone == NULL) {
        ESP_LOGE(TAG, "[FAIL] Failed to allocate memory for test tone");
        esp_codec_dev_close(codec);
        bsp_io_expander_set_pa_en(0);
        return ESP_ERR_NO_MEM;
    }

    // Generate 1kHz sine wave (stereo)
    const float freq = 1000.0;       // 1kHz
    const float amplitude = 8000.0;  // Moderate volume
    for (int i = 0; i < sample_count; i++) {
        float sample = amplitude * sinf(2.0 * M_PI * freq * i / 16000.0);
        test_tone[i * 2] = (int16_t)sample;      // Left channel
        test_tone[i * 2 + 1] = (int16_t)sample;  // Right channel
    }

    // Play the test tone
    ESP_LOGI(TAG, "[TEST] Playing 1kHz test tone for 0.5 seconds...");
    ret =
        esp_codec_dev_write(codec, test_tone, sample_count * 2 * sizeof(int16_t));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] Failed to play test tone: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "[PASS] Test tone played successfully");
        vTaskDelay(pdMS_TO_TICKS(600));  // Wait for playback to complete
    }

    // Cleanup
    free(test_tone);
    esp_codec_dev_close(codec);
    bsp_io_expander_set_pa_en(0);
    ESP_LOGI(TAG, "[TEST] Power amplifier disabled");

    xEventGroupSetBits(test_event_group, AUDIO_INIT_BIT);
    return ESP_OK;
}
#endif

/******************************************************************************
 * Camera Test
 *****************************************************************************/
#ifdef CONFIG_BSP_CAMERA_SUPPORT
static esp_err_t test_camera_init(void)
{
    ESP_LOGI(TAG, "[TEST] Initializing Camera...");

    esp_err_t ret = bsp_camera_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] Camera initialization failed: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "[PASS] Camera initialized successfully");

    // Get camera sensor for configuration
    sensor_t *sensor = esp_camera_sensor_get();
    if (sensor != NULL) {
        // Configure camera settings for optimal preview
        // Note: BSP already initializes with QVGA, this ensures consistency
        sensor->set_framesize(
            sensor, FRAMESIZE_QVGA); // 320x240 (DMA buffer sized accordingly)
        sensor->set_pixformat(sensor, PIXFORMAT_RGB565);
        sensor->set_vflip(sensor, 0);

// GC0308 requires horizontal mirror for correct orientation
// GC0308_PID is defined in esp_camera sensor.h (typically 0x9B)
#ifdef GC0308_PID
        if (sensor->id.PID == GC0308_PID) {
            sensor->set_hmirror(sensor, 1); // Enable mirror for GC0308
            ESP_LOGI(TAG, "[DATA] GC0308 detected, horizontal mirror enabled");
        } else {
            sensor->set_hmirror(sensor, 0);
        }
#else
        // Fallback: Check PID value directly (GC0308 PID = 0x9B)
        if (sensor->id.PID == 0x9B) {
            sensor->set_hmirror(sensor, 1); // Enable mirror for GC0308
            ESP_LOGI(TAG,
                     "[DATA] GC0308 detected (PID=0x9B), horizontal mirror enabled");
        } else {
            sensor->set_hmirror(sensor, 0);
        }
#endif

        ESP_LOGI(TAG, "[DATA] Camera: QVGA (320x240), RGB565 format");
    } else {
        ESP_LOGW(TAG,
                 "[WARN] Camera sensor handle is NULL - skipping configuration");
    }

    xEventGroupSetBits(test_event_group, CAMERA_INIT_BIT);
    return ESP_OK;
}

/**
 * @brief Helper function to swap bytes in an RGB565 buffer.
 *        This converts little-endian data from the camera to big-endian for the display.
 */
static void swap_rgb565_bytes(void *buf, uint32_t size)
{
    uint16_t *pixels = (uint16_t *)buf;
    uint32_t num_pixels = size / 2;
    for (uint32_t i = 0; i < num_pixels; i++) {
        pixels[i] = __builtin_bswap16(pixels[i]); // Use hardware byte swap instruction
    }
}

/**
 * @brief Camera Producer Task (runs on Core 1)
 *
 * Responsibilities:
 * 1. Capture camera frames via esp_camera_fb_get()
 * 2. Send frame pointer to queue
 * 3. If queue is full, drop frame to prevent blocking
 */
static void camera_producer_task(void *pvParameters)
{
    ESP_LOGI(TAG, "[CAMERA] Producer task started on Core %d", xPortGetCoreID());

    while (camera_preview_running) {
        // 1. Capture camera frame
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb) {
            ESP_LOGW(TAG, "[CAMERA] Frame buffer capture failed");
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        // 2. Send frame pointer to queue with 200ms timeout
        // If queue is full after 200ms, consumer is stuck - drop this frame
        if (xQueueSend(frame_queue, &fb, pdMS_TO_TICKS(200)) != pdTRUE) {
            ESP_LOGW(TAG, "[CAMERA] Queue is full. Dropping frame.");
            // Must return frame buffer here to prevent memory leak
            esp_camera_fb_return(fb);
        }
    }

    ESP_LOGI(TAG, "[CAMERA] Producer task stopping.");
    producer_task_handle = NULL;
    vTaskDelete(NULL);
}

/**
 * @brief LVGL timer callback for camera display (true double buffering)
 *
 * This callback runs inside lv_timer_handler() which already holds
 * the LVGL lock, eliminating lock contention with button callbacks.
 *
 * Architecture: True double buffering with front/back buffers
 * - LCD DMA always reads from front_buffer (stable, never modified)
 * - CPU always writes to back_buffer (safe, not being displayed)
 * - Buffers are swapped atomically after write completes
 * - Cache flush ensures DMA sees updated data
 *
 * This eliminates all screen tearing caused by read-write conflicts.
 *
 * @param timer LVGL timer handle (unused)
 */
static void camera_display_timer_cb(lv_timer_t *timer)
{
    (void)timer; // Unused parameter

    camera_fb_t *new_fb = NULL;

    // Non-blocking receive - don't block LVGL if no frame available
    if (xQueueReceive(frame_queue, &new_fb, 0) != pdTRUE) {
        return;  // No frame available, exit quickly
    }

    // Check for NULL (should not happen with timer architecture)
    if (new_fb == NULL) {
        return;
    }

    // 1. Write to back buffer (LCD DMA is reading from front buffer - safe!)
    memcpy(back_buffer, new_fb->buf, new_fb->len);

    // 2. Perform byte swap on back buffer
    //    Camera buffer remains unchanged, safe to return immediately
    swap_rgb565_bytes(back_buffer, new_fb->len);

    // 3. Flush cache to ensure LCD DMA can see the updated data
    //    This solves cache coherency issues between CPU writes and DMA reads
    esp_cache_msync(back_buffer, DISPLAY_BUFFER_SIZE, ESP_CACHE_MSYNC_FLAG_DIR_C2M);

    // 4. Return camera frame immediately - we're done with it
    //    This maximizes camera driver's double-buffering efficiency
    esp_camera_fb_return(new_fb);

    // 5. Atomically swap front and back buffers
    //    After this, LCD DMA will read from the newly updated buffer
    uint8_t *temp = front_buffer;
    front_buffer = back_buffer;
    back_buffer = temp;

    // 6. Set canvas to use new front buffer
    //    LVGL will configure LCD DMA to read from this buffer
    lv_canvas_set_buffer(camera_canvas, front_buffer,
                         320, 240, LV_COLOR_FORMAT_NATIVE);

    // 7. Show canvas after first valid frame arrives (prevents initial garbage display)
    if (camera_first_frame) {
        lv_obj_clear_flag(camera_canvas, LV_OBJ_FLAG_HIDDEN);
        camera_first_frame = false;
    }
}

/**
 * @brief Start camera preview (LVGL timer architecture)
 *
 * Uses LVGL timer instead of separate consumer task to eliminate
 * lock contention between button callbacks and display updates.
 */
static esp_err_t camera_start_preview(void)
{
    if (camera_preview_running) {
        ESP_LOGW(TAG, "[CAMERA] Preview already running");
        return ESP_OK;
    }

    if (camera_canvas == NULL) {
        ESP_LOGE(TAG, "[CAMERA] Canvas widget not created. Cannot start preview.");
        return ESP_FAIL;
    }

    // Set transitioning flag to block rapid clicks
    camera_transitioning = true;

    // 1. Create queue with size=2 (double buffering)
    frame_queue = xQueueCreate(2, sizeof(camera_fb_t *));
    if (frame_queue == NULL) {
        ESP_LOGE(TAG, "[CAMERA] Failed to create frame queue");
        camera_transitioning = false;
        return ESP_ERR_NO_MEM;
    }

    // 2. Allocate dual display buffers (300KB PSRAM total)
    //    True double buffering: LCD DMA reads from front_buffer while CPU writes to back_buffer
    if (front_buffer == NULL) {
        front_buffer = (uint8_t *)heap_caps_malloc(
                           DISPLAY_BUFFER_SIZE,
                           MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT
                       );
        if (front_buffer == NULL) {
            ESP_LOGE(TAG, "[CAMERA] Failed to allocate front buffer (150KB PSRAM)");
            vQueueDelete(frame_queue);
            frame_queue = NULL;
            camera_transitioning = false;
            return ESP_ERR_NO_MEM;
        }
        ESP_LOGI(TAG, "[CAMERA] Front buffer allocated: 150KB PSRAM at %p", front_buffer);
    }

    if (back_buffer == NULL) {
        back_buffer = (uint8_t *)heap_caps_malloc(
                          DISPLAY_BUFFER_SIZE,
                          MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT
                      );
        if (back_buffer == NULL) {
            ESP_LOGE(TAG, "[CAMERA] Failed to allocate back buffer (150KB PSRAM)");
            // Clean up front buffer if back buffer allocation fails
            if (front_buffer != NULL) {
                heap_caps_free(front_buffer);
                front_buffer = NULL;
            }
            vQueueDelete(frame_queue);
            frame_queue = NULL;
            camera_transitioning = false;
            return ESP_ERR_NO_MEM;
        }
        ESP_LOGI(TAG, "[CAMERA] Back buffer allocated: 150KB PSRAM at %p", back_buffer);
    }

    camera_preview_running = true;
    camera_first_frame = true;  // Reset first frame flag

    // 3. Create producer task on Core 1
    xTaskCreatePinnedToCore(camera_producer_task, "CamProducer", 4096, NULL, 5,
                            &producer_task_handle, 1);

    // 4. Create LVGL timer (runs inside lv_timer_handler, no lock needed)
    //    Period: 33ms (~30 FPS) - matches camera frame rate
    s_camera_timer = lv_timer_create(camera_display_timer_cb, 33, NULL);
    if (s_camera_timer == NULL) {
        ESP_LOGE(TAG, "[CAMERA] Failed to create LVGL timer");
        camera_preview_running = false;
        vTaskDelete(producer_task_handle);
        producer_task_handle = NULL;
        vQueueDelete(frame_queue);
        frame_queue = NULL;
        camera_transitioning = false;
        return ESP_FAIL;
    }

    // 4. Canvas remains hidden until first frame arrives in timer callback

#if CONFIG_LOG_MASTER_LEVEL
    // Suppress logging during preview to prevent UART blocking and display flicker
    esp_log_set_level_master(ESP_LOG_NONE);
#endif

    camera_transitioning = false;
    // Note: This log won't output when master level is NONE
    ESP_LOGI(TAG, "[CAMERA] Preview started (LVGL timer architecture)");
    return ESP_OK;
}

/**
 * @brief Stop camera preview (LVGL timer architecture)
 *
 * Safe to call from button callback - no deadlock because timer
 * deletion happens in the same LVGL context.
 */
static esp_err_t camera_stop_preview(void)
{
    if (!camera_preview_running) {
        return ESP_OK;
    }

    // Set transitioning flag to block rapid clicks
    camera_transitioning = true;

    // 1. Set flag to stop producer task
    camera_preview_running = false;

    // 2. Delete LVGL timer first (safe - we're inside LVGL callback)
    if (s_camera_timer != NULL) {
        lv_timer_delete(s_camera_timer);
        s_camera_timer = NULL;
    }

    // 3. Wait for producer task to exit
    while (producer_task_handle != NULL) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    // 4. Drain queue and return remaining frames
    if (frame_queue != NULL) {
        camera_fb_t *fb = NULL;
        while (xQueueReceive(frame_queue, &fb, 0) == pdTRUE) {
            if (fb != NULL) {
                esp_camera_fb_return(fb);
            }
        }
        vQueueDelete(frame_queue);
        frame_queue = NULL;
    }

    // Note: s_previous_fb no longer used (frames returned immediately in timer callback)

    // 5. Hide canvas widget (already inside LVGL context from button callback)
    lv_obj_add_flag(camera_canvas, LV_OBJ_FLAG_HIDDEN);

#if CONFIG_LOG_MASTER_LEVEL
    // Restore logging after preview stops
    esp_log_set_level_master(ESP_LOG_INFO);
#endif

    camera_transitioning = false;
    ESP_LOGI(TAG, "[CAMERA] Preview stopped");
    return ESP_OK;
}
#endif // CONFIG_BSP_CAMERA_SUPPORT

/******************************************************************************
 * Microphone Test
 *****************************************************************************/
static esp_err_t test_microphone_record(void)
{
    ESP_LOGI(TAG, "[MIC] Starting microphone recording test...");

    // Check if global codec handle is available
    if (g_mic_codec == NULL) {
        ESP_LOGE(TAG, "[FAIL] Microphone codec not initialized");
        if (mic_status_label) {
            // No lock needed - already inside LVGL callback context
            lv_label_set_text(mic_status_label, "Mic: Not Initialized!");
            lv_obj_set_style_text_color(mic_status_label, lv_color_hex(0xFF0000),
                                        LV_PART_MAIN);
        }
        return ESP_FAIL;
    }

    // Configure recording parameters
    esp_codec_dev_sample_info_t fs = {
        .sample_rate = 16000,
        .channel = 2,
        .bits_per_sample = 16,
    };

    esp_err_t ret = esp_codec_dev_open(g_mic_codec, &fs);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] Failed to open microphone codec: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    // Allocate buffer for 3 seconds of audio
    mic_record_size =
        16000 * 2 * 2 * 3; // 16kHz * 2 channels * 2 bytes * 3 seconds
    if (mic_record_buffer) {
        heap_caps_free(mic_record_buffer);
    }
    mic_record_buffer =
        (int16_t *)heap_caps_malloc(mic_record_size, MALLOC_CAP_SPIRAM);
    if (mic_record_buffer == NULL) {
        ESP_LOGE(TAG, "[FAIL] Failed to allocate recording buffer");
        esp_codec_dev_close(g_mic_codec);
        return ESP_ERR_NO_MEM;
    }

    // Update status label (no lock needed - already inside LVGL callback context)
    if (mic_status_label) {
        lv_label_set_text(mic_status_label, "Recording... (3s)");
    }

    // Record audio
    ESP_LOGI(TAG, "[MIC] Recording 3 seconds...");
    ret = esp_codec_dev_read(g_mic_codec, mic_record_buffer, mic_record_size);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] Recording failed: %s", esp_err_to_name(ret));
        esp_codec_dev_close(g_mic_codec);
        return ret;
    }

    ESP_LOGI(TAG, "[PASS] Recording completed successfully");
    ESP_LOGI(TAG, "[DATA] Recorded %zu bytes (3 seconds at 16kHz stereo)",
             mic_record_size);

    // Update status label (no lock needed - already inside LVGL callback context)
    if (mic_status_label) {
        lv_label_set_text(mic_status_label, "Recording Complete!");
    }

    esp_codec_dev_close(g_mic_codec);
    xEventGroupSetBits(test_event_group, MIC_INIT_BIT);
    return ESP_OK;
}

static esp_err_t test_microphone_playback(void)
{
    if (mic_record_buffer == NULL || mic_record_size == 0) {
        ESP_LOGW(TAG, "[MIC] No recorded audio to playback");
        return ESP_FAIL;
    }

    // Check if global codec handle is available
    if (g_spk_codec == NULL) {
        ESP_LOGE(TAG, "[FAIL] Speaker codec not initialized");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "[MIC] Playing back recorded audio...");

    // Configure playback parameters (same as recording)
    esp_codec_dev_sample_info_t fs = {
        .sample_rate = 16000,
        .channel = 2,
        .bits_per_sample = 16,
    };

    esp_err_t ret = esp_codec_dev_open(g_spk_codec, &fs);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] Failed to open speaker codec: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    // Set volume
    esp_codec_dev_set_out_vol(g_spk_codec, 60);

    // Enable power amplifier
    bsp_io_expander_set_pa_en(1);
    vTaskDelay(pdMS_TO_TICKS(100));

    // Update status label (no lock needed - already inside LVGL callback context)
    if (mic_status_label) {
        lv_label_set_text(mic_status_label, "Playing...");
    }

    // Playback recorded audio
    ESP_LOGI(TAG, "[MIC] Playing recorded audio...");
    ret = esp_codec_dev_write(g_spk_codec, mic_record_buffer, mic_record_size);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "[FAIL] Playback failed: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "[PASS] Playback completed");
    }

    // Wait for playback to complete
    vTaskDelay(pdMS_TO_TICKS(3100));

    // Update status label (no lock needed - already inside LVGL callback context)
    if (mic_status_label) {
        lv_label_set_text(mic_status_label, "Playback Complete!");
    }

    // Cleanup
    bsp_io_expander_set_pa_en(0);
    esp_codec_dev_close(g_spk_codec);

    return ESP_OK;
}

/******************************************************************************
 * UI Test Interface
 *****************************************************************************/

/**
 * @brief Rotation button event callback
 */
static void rotation_button_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && g_disp != NULL) {
        lv_disp_rotation_t rotation =
            (lv_disp_rotation_t)(uintptr_t)lv_event_get_user_data(e);

        const char *rotation_names[] = {"0°", "90°", "180°", "270°"};
        ESP_LOGI(TAG, "[ROTATION] Attempting to rotate display to %s",
                 rotation_names[rotation]);

        // Try to reinitialize LCD with new rotation
        esp_err_t ret = bsp_display_reinit_with_rotation(rotation);
        if (ret == ESP_ERR_NOT_SUPPORTED) {
            ESP_LOGW(TAG, "[ROTATION] Runtime rotation not fully implemented");
            ESP_LOGW(
                TAG,
                "[ROTATION] SPI interface requires complex display reinitialization");
            ESP_LOGW(TAG,
                     "[ROTATION] Current rotation remains at 0° (landscape 320x240)");
        } else if (ret != ESP_OK) {
            ESP_LOGE(TAG, "[ROTATION] Failed to reinitialize display: %d", ret);
        } else {
            ESP_LOGI(TAG, "[ROTATION] Display rotated successfully");
        }
    }
}

#if CONFIG_LV_USE_DEMO_BENCHMARK
/**
 * @brief Benchmark button callback - launches LVGL benchmark test
 */
static void benchmark_button_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ESP_LOGI(TAG, "[BENCHMARK] Starting LVGL benchmark...");

        // Clear screen and run benchmark
        lv_obj_clean(lv_scr_act());
        lv_demo_benchmark();

        ESP_LOGI(TAG, "[BENCHMARK] Benchmark started. Check screen for results.");
    }
}
#endif

/**
 * @brief Screen touch event callback - shows touch coordinates
 */
static void screen_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_PRESSED) {
        lv_indev_t *indev = lv_indev_get_act();
        if (indev) {
            lv_point_t point;
            lv_indev_get_point(indev, &point);
            ESP_LOGI(TAG, "[TOUCH] Screen pressed at X=%d, Y=%d", point.x, point.y);
        }
    } else if (code == LV_EVENT_RELEASED) {
        ESP_LOGI(TAG, "[TOUCH] Screen released");
    }
}

#ifdef CONFIG_BSP_CAMERA_SUPPORT
/**
 * @brief Camera preview button callback
 *
 * Safe to call start/stop preview - LVGL timer architecture eliminates
 * the deadlock that occurred with the old consumer task approach.
 */
static void camera_preview_btn_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        // Ignore rapid clicks during state transition
        if (camera_transitioning) {
            ESP_LOGW(TAG, "[CAMERA] Ignoring click - transition in progress");
            return;
        }

        lv_obj_t *btn = lv_event_get_target(e);
        lv_obj_t *label = lv_obj_get_child(btn, 0);

        if (camera_preview_running) {
            camera_stop_preview();
            lv_label_set_text(label, "Start Preview");
        } else {
            camera_start_preview();
            lv_label_set_text(label, "Stop Preview");
        }
    }
}
#endif

/**
 * @brief Microphone record button callback
 */
static void mic_record_btn_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        test_microphone_record();
    }
}

/**
 * @brief Microphone playback button callback
 */
static void mic_playback_btn_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        test_microphone_playback();
    }
}

/**
 * @brief Internal function to create test UI (called from LVGL context)
 */
static void create_test_ui_internal(void)
{
    // No lock needed - running inside LVGL timer context

    // Get active screen
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x003a57), LV_PART_MAIN);

    // Create compact title label
    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "Cyber Audio Box BSP");
    lv_obj_set_style_text_color(title, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 3);

    // Create tabview (320x215 to fit below title)
    lv_obj_t *tabview = lv_tabview_create(scr);
    lv_obj_set_size(tabview, 320, 215);
    lv_obj_align(tabview, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(tabview, lv_color_hex(0x003a57), LV_PART_MAIN);

    // Add tabs
    lv_obj_t *tab_status = lv_tabview_add_tab(tabview, "Status");
    lv_obj_t *tab_camera = lv_tabview_add_tab(tabview, "Camera");
    lv_obj_t *tab_audio = lv_tabview_add_tab(tabview, "Audio");

    // ====================================================================
    // Tab 1: System Status
    // ====================================================================
    lv_obj_set_style_bg_color(tab_status, lv_color_hex(0xF8F8FF), LV_PART_MAIN);

    // Status information (compact 2-column layout)
    lv_obj_t *status_label = lv_label_create(tab_status);
    lv_obj_set_style_text_color(status_label, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(status_label, &lv_font_montserrat_14,
                               LV_PART_MAIN);
    lv_obj_align(status_label, LV_ALIGN_TOP_LEFT, 10, 10);

    char status_text[256];
    snprintf(status_text, sizeof(status_text),
             "LCD:    %s  Touch: %s\n"
             "SD:     %s  IMU:   %s\n"
             "Camera: %s  Mic:   %s",
             (test_event_group &&
              (xEventGroupGetBits(test_event_group) & LCD_INIT_BIT))
             ? "OK"
             : "FAIL",
             (test_event_group &&
              (xEventGroupGetBits(test_event_group) & TOUCH_INIT_BIT))
             ? "OK"
             : "FAIL",
             (test_event_group &&
              (xEventGroupGetBits(test_event_group) & SDCARD_INIT_BIT))
             ? "OK"
             : "WARN",
             (test_event_group &&
              (xEventGroupGetBits(test_event_group) & IMU_INIT_BIT))
             ? "OK"
             : "FAIL",
             (test_event_group &&
              (xEventGroupGetBits(test_event_group) & CAMERA_INIT_BIT))
             ? "OK"
             : "N/A",
             (test_event_group &&
              (xEventGroupGetBits(test_event_group) & MIC_INIT_BIT))
             ? "OK"
             : "N/A");
    lv_label_set_text(status_label, status_text);

    // Rotation buttons (2x2 layout) in Tab 1
    const lv_disp_rotation_t rotations[] = {
        LV_DISPLAY_ROTATION_0, LV_DISPLAY_ROTATION_90, LV_DISPLAY_ROTATION_180,
        LV_DISPLAY_ROTATION_270
    };
    const char *rotation_labels[] = {"0°", "90°", "180°", "270°"};

    lv_obj_t *rot_title = lv_label_create(tab_status);
    lv_label_set_text(rot_title, "Screen Rotation:");
    lv_obj_set_style_text_color(rot_title, lv_color_hex(0x00FFFF), LV_PART_MAIN);
    lv_obj_set_style_text_font(rot_title, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(rot_title, LV_ALIGN_TOP_LEFT, 10, 65);

    for (int i = 0; i < 4; i++) {
        lv_obj_t *rot_btn = lv_btn_create(tab_status);
        lv_obj_set_size(rot_btn, 65, 35);

        // 2x2 layout: row = i/2, col = i%2
        int x_offset = 15 + (i % 2) * 75; // Column position
        int y_offset = 90 + (i / 2) * 45; // Row position
        lv_obj_set_pos(rot_btn, x_offset, y_offset);

        lv_obj_add_event_cb(rot_btn, rotation_button_cb, LV_EVENT_CLICKED,
                            (void *)(uintptr_t)rotations[i]);

        lv_obj_t *rot_label = lv_label_create(rot_btn);
        lv_label_set_text(rot_label, rotation_labels[i]);
        lv_obj_center(rot_label);
    }

    // Benchmark button (right side of rotation buttons)
#if CONFIG_LV_USE_DEMO_BENCHMARK
    lv_obj_t *bench_btn = lv_btn_create(tab_status);
    lv_obj_set_size(bench_btn, 120, 80);
    lv_obj_set_pos(bench_btn, 175, 90);
    lv_obj_add_event_cb(bench_btn, benchmark_button_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *bench_label = lv_label_create(bench_btn);
    lv_label_set_text(bench_label, "Run\nBenchmark");
    lv_obj_set_style_text_align(bench_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(bench_label);
#endif

    // Touch instruction in Tab 1
    lv_obj_t *info = lv_label_create(tab_status);
    lv_label_set_text(info, "Touch screen to test");
    lv_obj_set_style_text_color(info, lv_color_hex(0x00FF00), LV_PART_MAIN);
    lv_obj_set_style_text_font(info, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(info, LV_ALIGN_BOTTOM_MID, 0, -5);

    // ====================================================================
    // Tab 2: Camera
    // ====================================================================
#ifdef CONFIG_BSP_CAMERA_SUPPORT
    lv_obj_set_style_bg_color(tab_camera, lv_color_hex(0x003a57), LV_PART_MAIN);

    // Create LVGL canvas widget for camera display (QVGA: 320x240)
    // Canvas buffer will be set dynamically to camera frame buffer (esp-who
    // pattern)
    camera_canvas = lv_canvas_create(tab_camera);
    lv_obj_set_size(camera_canvas, 320, 240); // Set size for layout
    lv_obj_align(camera_canvas, LV_ALIGN_TOP_MID, 0,
                 10);                                   // Position at top center
    lv_obj_add_flag(camera_canvas, LV_OBJ_FLAG_HIDDEN); // Initially hidden

    ESP_LOGI(TAG,
             "[CAMERA] LVGL canvas widget created (QVGA 320x240, direct buffer)");

    // Camera status label (shown when not previewing)
    lv_obj_t *camera_status = lv_label_create(tab_camera);
    lv_label_set_text(camera_status,
                      "Camera Ready\n\nPress button to start preview");
    lv_obj_set_style_text_color(camera_status, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(camera_status, &lv_font_montserrat_14,
                               LV_PART_MAIN);
    lv_obj_set_style_text_align(camera_status, LV_TEXT_ALIGN_CENTER,
                                LV_PART_MAIN);
    lv_obj_align(camera_status, LV_ALIGN_CENTER, 0, -10);

    // Camera preview button
    lv_obj_t *camera_btn = lv_btn_create(tab_camera);
    lv_obj_set_size(camera_btn, 140, 40);
    lv_obj_align(camera_btn, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_add_event_cb(camera_btn, camera_preview_btn_cb, LV_EVENT_CLICKED,
                        NULL);

    lv_obj_t *camera_btn_label = lv_label_create(camera_btn);
    lv_label_set_text(camera_btn_label, "Start Preview");
    lv_obj_center(camera_btn_label);
#else
    // Camera not available message
    lv_obj_t *camera_na = lv_label_create(tab_camera);
    lv_label_set_text(camera_na, "Camera support\nnot enabled");
    lv_obj_set_style_text_color(camera_na, lv_color_hex(0xFF8800), LV_PART_MAIN);
    lv_obj_set_style_text_align(camera_na, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_center(camera_na);
#endif

    // ====================================================================
    // Tab 3: Audio (Microphone & Speaker)
    // ====================================================================
    lv_obj_set_style_bg_color(tab_audio, lv_color_hex(0x003a57), LV_PART_MAIN);

    // Microphone section title
    lv_obj_t *mic_title = lv_label_create(tab_audio);
    lv_label_set_text(mic_title, "Microphone Test");
    lv_obj_set_style_text_color(mic_title, lv_color_hex(0xFFFF00), LV_PART_MAIN);
    lv_obj_set_style_text_font(mic_title, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_align(mic_title, LV_ALIGN_TOP_MID, 0, 10);

    // Microphone status label
    mic_status_label = lv_label_create(tab_audio);
    lv_label_set_text(mic_status_label, "Status: Ready");
    lv_obj_set_style_text_color(mic_status_label, lv_color_hex(0x00FF00),
                                LV_PART_MAIN);
    lv_obj_set_style_text_font(mic_status_label, &lv_font_montserrat_14,
                               LV_PART_MAIN);
    lv_obj_align(mic_status_label, LV_ALIGN_TOP_LEFT, 10, 40);

    // Record button
    lv_obj_t *mic_record_btn = lv_btn_create(tab_audio);
    lv_obj_set_size(mic_record_btn, 130, 40);
    lv_obj_align(mic_record_btn, LV_ALIGN_CENTER, 0, -20);
    lv_obj_add_event_cb(mic_record_btn, mic_record_btn_cb, LV_EVENT_CLICKED,
                        NULL);

    lv_obj_t *mic_record_label = lv_label_create(mic_record_btn);
    lv_label_set_text(mic_record_label, "Record (3s)");
    lv_obj_center(mic_record_label);

    // Playback button
    lv_obj_t *mic_play_btn = lv_btn_create(tab_audio);
    lv_obj_set_size(mic_play_btn, 130, 40);
    lv_obj_align(mic_play_btn, LV_ALIGN_CENTER, 0, 30);
    lv_obj_add_event_cb(mic_play_btn, mic_playback_btn_cb, LV_EVENT_CLICKED,
                        NULL);

    lv_obj_t *mic_play_label = lv_label_create(mic_play_btn);
    lv_label_set_text(mic_play_label, "Playback");
    lv_obj_center(mic_play_label);

    // Instruction text
    lv_obj_t *mic_info = lv_label_create(tab_audio);
    lv_label_set_text(
        mic_info, "1. Press Record to capture 3s\n2. Press Playback to hear it");
    lv_obj_set_style_text_color(mic_info, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(mic_info, &lv_font_montserrat_14, LV_PART_MAIN);
    lv_obj_set_style_text_align(mic_info, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_align(mic_info, LV_ALIGN_BOTTOM_MID, 0, -10);

    // ====================================================================
    // Global screen touch events
    // ====================================================================
    lv_obj_add_event_cb(scr, screen_event_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(scr, screen_event_cb, LV_EVENT_RELEASED, NULL);

    ESP_LOGI(TAG, "[UI] Tabview interface created (Status, Camera, Audio)");
}

/**
 * @brief One-shot timer callback to create UI in LVGL context
 */
static void init_ui_timer_cb(lv_timer_t *timer)
{
    create_test_ui_internal();
    lv_timer_delete(timer);
}

/**
 * @brief Schedule UI creation in LVGL context (no lock needed)
 */
static void create_test_ui(void)
{
    // Create one-shot timer to run in LVGL context
    lv_timer_create(init_ui_timer_cb, 0, NULL);
}

/******************************************************************************
 * IMU Monitor Task
 *****************************************************************************/
static void imu_monitor_task(void *pvParameters)
{
    // Wait for IMU initialization
    xEventGroupWaitBits(test_event_group, IMU_INIT_BIT, pdFALSE, pdFALSE,
                        portMAX_DELAY);

    bsp_imu_data_t imu_data;

    while (1) {
        if (bsp_imu_read(&imu_data) == ESP_OK) {
            ESP_LOGI(
                TAG,
                "[IMU] Accel: [%.2f, %.2f, %.2f] g | Gyro: [%.2f, %.2f, %.2f] dps",
                imu_data.acc_x, imu_data.acc_y, imu_data.acc_z, imu_data.gyro_x,
                imu_data.gyro_y, imu_data.gyro_z);
        }

        vTaskDelay(pdMS_TO_TICKS(2000)); // Update every 2 seconds
    }
}

/******************************************************************************
 * Main Application
 *****************************************************************************/
void app_main(void)
{
    esp_err_t ret;

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "   Cyber Audio Box BSP Test Program");
    ESP_LOGI(TAG, "========================================");

    // Initialize NVS
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
            ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Create event group
    test_event_group = xEventGroupCreate();

    /* Use unified board initialization - initializes I2C, IO Expander, and IMU */
    ESP_LOGI(TAG, "\n========== Board Initialization ==========");
    ret = bsp_board_init();
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "[PASS] Board initialization completed");
        xEventGroupSetBits(test_event_group, IO_EXP_INIT_BIT | IMU_INIT_BIT);
    } else {
        ESP_LOGE(TAG, "[FAIL] Board initialization failed");
    }

    // // Test 1: IMU Sensor (initialized by bsp_board_init)
    ESP_LOGI(TAG, "\n========== Test 1: IMU Sensor ==========");
    test_imu_sensor();

    // Test 2: Display
    ESP_LOGI(TAG, "\n========== Test 2: Display ==========");
    test_display();

    // Test 3: Touch
    ESP_LOGI(TAG, "\n========== Test 3: Touch ==========");
    test_touch();

    // Test 4: SD Card
    ESP_LOGI(TAG, "\n========== Test 4: SD Card ==========");
    test_sdcard();

    // Test 5: Audio Codec (Initialize global handles)
    ESP_LOGI(TAG, "\n========== Test 5: Audio Codec ==========");
    init_audio_codecs();

#ifdef CONFIG_BSP_CAMERA_SUPPORT
    // Test 6: Camera
    ESP_LOGI(TAG, "\n========== Test 6: Camera ==========");
    test_camera_init();
#endif

    // Note: Microphone test is triggered via UI buttons

    // Create Test UI
    ESP_LOGI(TAG, "\n========== Creating Test UI ==========");
    create_test_ui();

    // Start IMU monitor task
    xTaskCreatePinnedToCore(imu_monitor_task, "imu_monitor", 4096, NULL, 5, NULL,
                            1);

    // Start Performance Monitoring Task
    xTaskCreatePinnedToCore(perfmon_task, "perfmon", PERFMON_TASK_STACK_SIZE,
                            NULL, PERFMON_TASK_PRIORITY, NULL, 0);

    ESP_LOGI(TAG, "\n========== All Tests Completed ==========");

    // Main loop - keep app_main alive (perfmon task handles monitoring)
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}

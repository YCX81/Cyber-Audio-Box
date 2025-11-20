/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include "unity.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "nvs_flash.h"
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_task_wdt.h"

static const char *TAG = "unit_test_app";

void app_main(void)
{
    // Disable watchdog timer
    esp_task_wdt_deinit();

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Initialize BSP
    ESP_LOGI(TAG, "Initializing BSP...");
    bsp_board_init();

    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "  Cyber Audio Box Unit Test App");
    ESP_LOGI(TAG, "========================================");

    // Short delay for stability
    vTaskDelay(pdMS_TO_TICKS(200));

    // Run all unit tests
    unity_run_all_tests();
}

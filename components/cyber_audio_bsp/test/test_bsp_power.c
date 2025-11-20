/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_rom_sys.h"

static const char *TAG = "bsp_test_power";

/* ===== 多阶段测试：深度睡眠和重启原因检查 ===== */

/* 第一阶段：触发深度睡眠 */
static void trigger_deepsleep(void)
{
    ESP_LOGI(TAG, "Stage 1: Triggering deep sleep for 2 seconds");
    ESP_LOGI(TAG, "Device will wake up automatically...");

    // 配置 2 秒后定时唤醒
    esp_sleep_enable_timer_wakeup(2 * 1000000);  // 2 seconds in microseconds

    // 等待一小段时间让日志输出
    vTaskDelay(pdMS_TO_TICKS(100));

    // 进入深度睡眠
    esp_deep_sleep_start();
}

/* 第二阶段：检查深度睡眠唤醒原因 */
static void check_deepsleep_reset_reason(void)
{
    ESP_LOGI(TAG, "Stage 2: Checking reset reason after deep sleep");

    // 获取唤醒原因
    esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
    ESP_LOGI(TAG, "Wakeup cause: %d", wakeup_reason);

    switch (wakeup_reason) {
        case ESP_SLEEP_WAKEUP_TIMER:
            ESP_LOGI(TAG, "Wakeup caused by timer (as expected)");
            break;
        case ESP_SLEEP_WAKEUP_EXT0:
            ESP_LOGI(TAG, "Wakeup caused by external signal using RTC_IO");
            break;
        case ESP_SLEEP_WAKEUP_EXT1:
            ESP_LOGI(TAG, "Wakeup caused by external signal using RTC_CNTL");
            break;
        case ESP_SLEEP_WAKEUP_TOUCHPAD:
            ESP_LOGI(TAG, "Wakeup caused by touchpad");
            break;
        case ESP_SLEEP_WAKEUP_ULP:
            ESP_LOGI(TAG, "Wakeup caused by ULP program");
            break;
        default:
            ESP_LOGI(TAG, "Wakeup was not caused by deep sleep: %d", wakeup_reason);
            break;
    }

    // 验证唤醒原因是定时器
    TEST_ASSERT_EQUAL(ESP_SLEEP_WAKEUP_TIMER, wakeup_reason);
    ESP_LOGI(TAG, "Deep sleep wakeup test passed!");
}

/* 注册多阶段测试 */
TEST_CASE_MULTIPLE_STAGES("deep sleep wakeup test", "[bsp][power][multi_stage]",
                          trigger_deepsleep,
                          check_deepsleep_reset_reason);

/* ===== 多阶段测试：软件重启 ===== */

/* 第一阶段：触发软件重启 */
static void trigger_software_reset(void)
{
    ESP_LOGI(TAG, "Stage 1: Triggering software reset");
    vTaskDelay(pdMS_TO_TICKS(100));

    // 触发软件重启
    esp_restart();
}

/* 第二阶段：检查软件重启原因 */
static void check_software_reset_reason(void)
{
    ESP_LOGI(TAG, "Stage 2: Checking reset reason after software reset");

    // 获取重启原因
    esp_reset_reason_t reset_reason = esp_reset_reason();
    ESP_LOGI(TAG, "Reset reason: %d", reset_reason);

    const char *reset_reason_str;
    switch (reset_reason) {
        case ESP_RST_POWERON:
            reset_reason_str = "Power-on reset";
            break;
        case ESP_RST_SW:
            reset_reason_str = "Software reset (esp_restart)";
            break;
        case ESP_RST_PANIC:
            reset_reason_str = "Exception/panic reset";
            break;
        case ESP_RST_INT_WDT:
            reset_reason_str = "Interrupt watchdog reset";
            break;
        case ESP_RST_TASK_WDT:
            reset_reason_str = "Task watchdog reset";
            break;
        case ESP_RST_WDT:
            reset_reason_str = "Other watchdog reset";
            break;
        case ESP_RST_DEEPSLEEP:
            reset_reason_str = "Deep sleep reset";
            break;
        case ESP_RST_BROWNOUT:
            reset_reason_str = "Brownout reset";
            break;
        case ESP_RST_SDIO:
            reset_reason_str = "SDIO reset";
            break;
        default:
            reset_reason_str = "Unknown reset";
            break;
    }
    ESP_LOGI(TAG, "Reset reason: %s", reset_reason_str);

    // 验证重启原因是软件重启
    TEST_ASSERT_EQUAL(ESP_RST_SW, reset_reason);
    ESP_LOGI(TAG, "Software reset test passed!");
}

/* 注册多阶段测试 */
TEST_CASE_MULTIPLE_STAGES("software reset test", "[bsp][power][multi_stage]",
                          trigger_software_reset,
                          check_software_reset_reason);

/* ===== 常规测试：轻度睡眠 ===== */

TEST_CASE("Light sleep test", "[bsp][power]")
{
    ESP_LOGI(TAG, "Testing light sleep mode");

    // 配置 1 秒后定时唤醒
    esp_sleep_enable_timer_wakeup(1 * 1000000);  // 1 second

    ESP_LOGI(TAG, "Entering light sleep for 1 second...");
    int64_t t_before_us = esp_timer_get_time();

    // 进入轻度睡眠
    esp_err_t ret = esp_light_sleep_start();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    int64_t t_after_us = esp_timer_get_time();
    int64_t sleep_time_ms = (t_after_us - t_before_us) / 1000;

    ESP_LOGI(TAG, "Woke up from light sleep");
    ESP_LOGI(TAG, "Sleep time: %lld ms", sleep_time_ms);

    // 验证睡眠时间大约是 1 秒（允许 ±200ms 误差）
    TEST_ASSERT_INT_WITHIN(200, 1000, (int)sleep_time_ms);

    // 验证唤醒原因
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    TEST_ASSERT_EQUAL(ESP_SLEEP_WAKEUP_TIMER, cause);

    ESP_LOGI(TAG, "Light sleep test passed!");
}

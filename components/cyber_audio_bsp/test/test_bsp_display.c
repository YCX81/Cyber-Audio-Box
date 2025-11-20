/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#if BSP_CONFIG_NO_GRAPHIC_LIB == 0

static const char *TAG = "bsp_test_display";

/* 测试显示初始化 */
TEST_CASE("Display initialization", "[bsp][display]")
{
    // 先初始化板级（包含 I2C 和 IO 扩展器）
    esp_err_t ret = bsp_board_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    // 启动显示（包含 LVGL）
    lv_display_t *disp = bsp_display_start();
    TEST_ASSERT_NOT_NULL(disp);
    ESP_LOGI(TAG, "Display started successfully");

    // 等待一小段时间让 LVGL 任务运行
    vTaskDelay(pdMS_TO_TICKS(500));
}

/* 测试背光控制 */
TEST_CASE("Display backlight control", "[bsp][display]")
{
    esp_err_t ret;

    // 初始化显示
    bsp_board_init();
    lv_display_t *disp = bsp_display_start();
    TEST_ASSERT_NOT_NULL(disp);

    // 测试关闭背光
    ret = bsp_display_backlight_off();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "Backlight turned off");
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 测试打开背光
    ret = bsp_display_backlight_on();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "Backlight turned on");
    vTaskDelay(pdMS_TO_TICKS(500));
}

/* 测试背光亮度调节 */
TEST_CASE("Display brightness control", "[bsp][display]")
{
    esp_err_t ret;

    // 初始化显示
    bsp_board_init();
    lv_display_t *disp = bsp_display_start();
    TEST_ASSERT_NOT_NULL(disp);

    // 测试不同亮度级别
    int brightness_levels[] = {10, 30, 50, 80, 100};
    for (int i = 0; i < sizeof(brightness_levels) / sizeof(brightness_levels[0]); i++) {
        ret = bsp_display_brightness_set(brightness_levels[i]);
        TEST_ASSERT_EQUAL(ESP_OK, ret);
        ESP_LOGI(TAG, "Brightness set to %d%%", brightness_levels[i]);
        vTaskDelay(pdMS_TO_TICKS(300));
    }

    // 恢复到 100%
    ret = bsp_display_brightness_set(100);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
}

/* 测试显示线程安全锁 */
TEST_CASE("Display lock and unlock", "[bsp][display]")
{
    // 初始化显示
    bsp_board_init();
    lv_display_t *disp = bsp_display_start();
    TEST_ASSERT_NOT_NULL(disp);

    // 测试锁定（超时 1000ms）
    bool locked = bsp_display_lock(1000);
    TEST_ASSERT_TRUE(locked);
    ESP_LOGI(TAG, "Display locked successfully");

    // 模拟对 LVGL 的操作
    vTaskDelay(pdMS_TO_TICKS(100));

    // 解锁
    bsp_display_unlock();
    ESP_LOGI(TAG, "Display unlocked");
}

/* 测试触摸输入设备获取 */
TEST_CASE("Touch input device get", "[bsp][display][touch]")
{
    // 初始化显示
    bsp_board_init();
    lv_display_t *disp = bsp_display_start();
    TEST_ASSERT_NOT_NULL(disp);

    // 获取触摸输入设备
    lv_indev_t *indev = bsp_display_get_input_dev();
    TEST_ASSERT_NOT_NULL(indev);
    ESP_LOGI(TAG, "Touch input device obtained: %p", indev);
}

#else
/* 当禁用图形库时的占位测试 */
TEST_CASE("Display tests disabled (BSP_CONFIG_NO_GRAPHIC_LIB=1)", "[bsp][display]")
{
    ESP_LOGW(TAG, "Display tests are disabled because BSP_CONFIG_NO_GRAPHIC_LIB=1");
    TEST_IGNORE_MESSAGE("Display support is disabled in configuration");
}
#endif // BSP_CONFIG_NO_GRAPHIC_LIB == 0

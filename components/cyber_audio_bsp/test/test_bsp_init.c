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

static const char *TAG = "bsp_test_init";

/* 测试前的准备工作 */
void setUp(void)
{
    // 每个测试用例运行前执行
}

/* 测试后的清理工作 */
void tearDown(void)
{
    // 每个测试用例运行后执行
}

/* 测试 I2C 总线初始化和去初始化 */
TEST_CASE("I2C bus init and deinit", "[bsp][i2c]")
{
    esp_err_t ret;

    // 测试初始化
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "I2C bus initialized successfully");

    // 获取 I2C 句柄
    i2c_master_bus_handle_t i2c_handle = bsp_i2c_get_handle();
    TEST_ASSERT_NOT_NULL(i2c_handle);
    ESP_LOGI(TAG, "I2C handle obtained: %p", i2c_handle);

    // 等待一小段时间
    vTaskDelay(pdMS_TO_TICKS(100));

    // 测试去初始化
    ret = bsp_i2c_deinit();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "I2C bus deinitialized successfully");
}

/* 测试 I2C 重复初始化（应该不会失败） */
TEST_CASE("I2C bus multiple init", "[bsp][i2c]")
{
    esp_err_t ret;

    // 第一次初始化
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    // 第二次初始化（应该返回成功，内部有保护）
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "Multiple I2C init handled correctly");

    // 清理
    bsp_i2c_deinit();
}

/* 测试 IO 扩展器初始化 */
TEST_CASE("IO Expander initialization", "[bsp][io_expander]")
{
    esp_err_t ret;

    // 先初始化 I2C（IO 扩展器依赖 I2C）
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    // 初始化 IO 扩展器
    ret = bsp_io_expander_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "IO Expander initialized successfully");

    // 测试功放使能控制
    ret = bsp_io_expander_set_pa_en(0);  // 禁用功放
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    vTaskDelay(pdMS_TO_TICKS(100));

    ret = bsp_io_expander_set_pa_en(1);  // 启用功放
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "PA enable control tested successfully");

    // 清理
    bsp_i2c_deinit();
}

/* 测试板级一次性初始化 */
TEST_CASE("Board initialization", "[bsp][board]")
{
    esp_err_t ret;

    // 调用板级初始化（包含所有必要的初始化）
    ret = bsp_board_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "Board initialized successfully");

    // 验证 I2C 已经初始化
    i2c_master_bus_handle_t i2c_handle = bsp_i2c_get_handle();
    TEST_ASSERT_NOT_NULL(i2c_handle);

    ESP_LOGI(TAG, "Board initialization test passed");
}

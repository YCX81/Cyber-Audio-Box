/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <math.h>
#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "bsp_test_imu";

/* 测试 IMU 初始化 */
TEST_CASE("IMU sensor initialization", "[bsp][imu]")
{
    esp_err_t ret;

    // 先初始化 I2C（IMU 依赖 I2C）
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    // 初始化 IMU
    ret = bsp_imu_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "IMU initialization failed (sensor may not be present): %s", esp_err_to_name(ret));
        bsp_i2c_deinit();
        TEST_IGNORE_MESSAGE("IMU sensor not available");
        return;
    }
    ESP_LOGI(TAG, "IMU sensor initialized successfully");

    // 清理
    bsp_i2c_deinit();
}

/* 测试 IMU 数据读取 */
TEST_CASE("IMU sensor data read", "[bsp][imu]")
{
    esp_err_t ret;
    bsp_imu_data_t imu_data;

    // 初始化
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ret = bsp_imu_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "IMU not available");
        bsp_i2c_deinit();
        TEST_IGNORE_MESSAGE("IMU sensor not available");
        return;
    }

    // 等待传感器稳定
    vTaskDelay(pdMS_TO_TICKS(100));

    // 读取 IMU 数据
    ret = bsp_imu_read(&imu_data);
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "IMU Data:");
    ESP_LOGI(TAG, "  Accel: X=%.3f, Y=%.3f, Z=%.3f m/s²",
             imu_data.acc_x, imu_data.acc_y, imu_data.acc_z);
    ESP_LOGI(TAG, "  Gyro:  X=%.3f, Y=%.3f, Z=%.3f rad/s",
             imu_data.gyro_x, imu_data.gyro_y, imu_data.gyro_z);

    // 验证数据合理性（重力加速度应该接近 9.8 m/s²）
    float total_accel = sqrt(
        imu_data.acc_x * imu_data.acc_x +
        imu_data.acc_y * imu_data.acc_y +
        imu_data.acc_z * imu_data.acc_z
    );
    ESP_LOGI(TAG, "  Total acceleration: %.3f m/s² (expected ~9.8)", total_accel);

    // 允许 ±50% 的误差（考虑到校准和噪声）
    TEST_ASSERT_FLOAT_WITHIN(5.0, 9.8, total_accel);

    // 清理
    bsp_i2c_deinit();
}

/* 测试 IMU 连续读取 */
TEST_CASE("IMU sensor continuous read", "[bsp][imu]")
{
    esp_err_t ret;
    bsp_imu_data_t imu_data;
    const int samples = 10;

    // 初始化
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ret = bsp_imu_init();
    if (ret != ESP_OK) {
        bsp_i2c_deinit();
        TEST_IGNORE_MESSAGE("IMU sensor not available");
        return;
    }

    ESP_LOGI(TAG, "Reading %d IMU samples...", samples);

    // 连续读取多个样本
    for (int i = 0; i < samples; i++) {
        ret = bsp_imu_read(&imu_data);
        TEST_ASSERT_EQUAL(ESP_OK, ret);

        ESP_LOGI(TAG, "Sample %d: Accel(%.2f, %.2f, %.2f), Gyro(%.2f, %.2f, %.2f)",
                 i + 1,
                 imu_data.acc_x, imu_data.acc_y, imu_data.acc_z,
                 imu_data.gyro_x, imu_data.gyro_y, imu_data.gyro_z);

        vTaskDelay(pdMS_TO_TICKS(100));
    }

    ESP_LOGI(TAG, "Continuous read test completed");

    // 清理
    bsp_i2c_deinit();
}

/* 测试 IMU 静止状态检测（陀螺仪应该接近 0） */
TEST_CASE("IMU gyro at rest", "[bsp][imu]")
{
    esp_err_t ret;
    bsp_imu_data_t imu_data;

    // 初始化
    ret = bsp_i2c_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ret = bsp_imu_init();
    if (ret != ESP_OK) {
        bsp_i2c_deinit();
        TEST_IGNORE_MESSAGE("IMU sensor not available");
        return;
    }

    ESP_LOGI(TAG, "Please keep the device still for this test");
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 读取数据
    ret = bsp_imu_read(&imu_data);
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "Gyro at rest: X=%.3f, Y=%.3f, Z=%.3f rad/s",
             imu_data.gyro_x, imu_data.gyro_y, imu_data.gyro_z);

    // 验证陀螺仪数据接近 0（允许 ±0.5 rad/s 的误差）
    TEST_ASSERT_FLOAT_WITHIN(0.5, 0.0, imu_data.gyro_x);
    TEST_ASSERT_FLOAT_WITHIN(0.5, 0.0, imu_data.gyro_y);
    TEST_ASSERT_FLOAT_WITHIN(0.5, 0.0, imu_data.gyro_z);

    ESP_LOGI(TAG, "Gyro at rest test passed");

    // 清理
    bsp_i2c_deinit();
}

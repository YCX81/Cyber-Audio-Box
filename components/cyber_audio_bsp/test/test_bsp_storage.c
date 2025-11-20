/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"
#include "esp_vfs.h"
#include "sd_protocol.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "bsp_test_storage";

/* 测试 SPIFFS 挂载和卸载 */
TEST_CASE("SPIFFS mount and unmount", "[bsp][storage][spiffs]")
{
    esp_err_t ret;

    // 挂载 SPIFFS
    ret = bsp_spiffs_mount();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "SPIFFS mounted successfully");

    // 验证挂载点存在
    struct stat st;
    ret = stat(BSP_SPIFFS_MOUNT_POINT, &st);
    TEST_ASSERT_EQUAL(0, ret);
    ESP_LOGI(TAG, "SPIFFS mount point verified: %s", BSP_SPIFFS_MOUNT_POINT);

    // 等待一小段时间
    vTaskDelay(pdMS_TO_TICKS(100));

    // 卸载 SPIFFS
    ret = bsp_spiffs_unmount();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "SPIFFS unmounted successfully");
}

/* 测试 SPIFFS 文件读写 */
TEST_CASE("SPIFFS file read/write", "[bsp][storage][spiffs]")
{
    esp_err_t ret;
    const char *test_file = BSP_SPIFFS_MOUNT_POINT "/test.txt";
    const char *test_data = "Hello, Cyber Audio Box!";
    char read_buffer[64] = {0};

    // 挂载 SPIFFS
    ret = bsp_spiffs_mount();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    // 写入测试文件
    FILE *f = fopen(test_file, "w");
    TEST_ASSERT_NOT_NULL(f);
    fprintf(f, "%s", test_data);
    fclose(f);
    ESP_LOGI(TAG, "Test file written: %s", test_file);

    // 读取测试文件
    f = fopen(test_file, "r");
    TEST_ASSERT_NOT_NULL(f);
    fgets(read_buffer, sizeof(read_buffer), f);
    fclose(f);
    ESP_LOGI(TAG, "Test file read: %s", read_buffer);

    // 验证数据
    TEST_ASSERT_EQUAL_STRING(test_data, read_buffer);

    // 删除测试文件
    unlink(test_file);

    // 卸载 SPIFFS
    bsp_spiffs_unmount();
}

/* 测试 SD 卡挂载和卸载 */
TEST_CASE("SD card mount and unmount", "[bsp][storage][sdcard]")
{
    esp_err_t ret;

    ESP_LOGI(TAG, "Please insert SD card before running this test");
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 挂载 SD 卡
    ret = bsp_sdcard_mount();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "SD card mount failed (is SD card inserted?): %s", esp_err_to_name(ret));
        TEST_IGNORE_MESSAGE("SD card not present or mount failed");
        return;
    }
    ESP_LOGI(TAG, "SD card mounted successfully");

    // 获取 SD 卡句柄
    sdmmc_card_t *card = bsp_sdcard_get_handle();
    TEST_ASSERT_NOT_NULL(card);
    ESP_LOGI(TAG, "SD card info: Name=%s, Type=%s, Speed=%d MHz, Size=%llu MB",
             card->cid.name,
             (card->ocr & SD_OCR_SDHC_CAP) ? "SDHC/SDXC" : "SDSC",
             card->max_freq_khz / 1000,
             ((uint64_t)card->csd.capacity) * card->csd.sector_size / (1024 * 1024));

    // 验证挂载点
    struct stat st;
    ret = stat(BSP_SD_MOUNT_POINT, &st);
    TEST_ASSERT_EQUAL(0, ret);

    // 卸载 SD 卡
    ret = bsp_sdcard_unmount();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "SD card unmounted successfully");
}

/* 测试 SD 卡文件读写 */
TEST_CASE("SD card file read/write", "[bsp][storage][sdcard]")
{
    esp_err_t ret;
    const char *test_file = BSP_SD_MOUNT_POINT "/test.txt";
    const char *test_data = "SD Card Test Data - Cyber Audio Box";
    char read_buffer[64] = {0};

    ESP_LOGI(TAG, "Please insert SD card before running this test");
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 挂载 SD 卡
    ret = bsp_sdcard_mount();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "SD card mount failed: %s", esp_err_to_name(ret));
        TEST_IGNORE_MESSAGE("SD card not present");
        return;
    }

    // 写入测试文件
    FILE *f = fopen(test_file, "w");
    TEST_ASSERT_NOT_NULL(f);
    fprintf(f, "%s", test_data);
    fclose(f);
    ESP_LOGI(TAG, "Test file written to SD card");

    // 读取测试文件
    f = fopen(test_file, "r");
    TEST_ASSERT_NOT_NULL(f);
    fgets(read_buffer, sizeof(read_buffer), f);
    fclose(f);
    ESP_LOGI(TAG, "Test file read from SD card: %s", read_buffer);

    // 验证数据
    TEST_ASSERT_EQUAL_STRING(test_data, read_buffer);

    // 删除测试文件
    unlink(test_file);

    // 卸载 SD 卡
    bsp_sdcard_unmount();
}

/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "sdkconfig.h"

#ifdef CONFIG_BSP_BLE_SUPPORT

#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "test_ble";

/* 测试1: BLE初始化和反初始化 */
TEST_CASE("BLE init and deinit", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 等待BLE栈同步 */
    vTaskDelay(pdMS_TO_TICKS(2000));

    ret = bsp_ble_deinit();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
}

/* 测试2: 重复初始化 */
TEST_CASE("BLE repeated init", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    /* 第二次初始化应该返回成功（幂等性） */
    ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ret = bsp_ble_deinit();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
}

/* 测试3: BLE MAC地址获取 */
TEST_CASE("BLE get MAC address", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    uint8_t mac[6];
    ret = bsp_ble_get_mac(mac);
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "BLE MAC: %02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    /* 验证MAC地址不全为0 */
    bool all_zero = true;
    for (int i = 0; i < 6; i++) {
        if (mac[i] != 0) {
            all_zero = false;
            break;
        }
    }
    TEST_ASSERT_FALSE(all_zero);

    bsp_ble_deinit();
}

/* 测试4: 未初始化时获取MAC */
TEST_CASE("BLE get MAC without init", "[bsp][ble]")
{
    uint8_t mac[6];
    esp_err_t ret = bsp_ble_get_mac(mac);
    TEST_ASSERT_EQUAL(ESP_FAIL, ret);
}

/* 测试5: BLE扫描 */
TEST_CASE("BLE scan", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    bsp_ble_device_t devices[10];
    uint16_t device_count = 10;

    ESP_LOGI(TAG, "Starting BLE scan (5 seconds)...");
    ret = bsp_ble_scan(devices, &device_count, 5);
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "Found %d BLE devices:", device_count);
    for (int i = 0; i < device_count; i++) {
        ESP_LOGI(TAG, "  [%d] %s (MAC: %02X:%02X:%02X:%02X:%02X:%02X, RSSI: %d)",
                 i, devices[i].name,
                 devices[i].address[0], devices[i].address[1], devices[i].address[2],
                 devices[i].address[3], devices[i].address[4], devices[i].address[5],
                 devices[i].rssi);
    }

    bsp_ble_deinit();
}

/* 测试6: BLE扫描空数组 */
TEST_CASE("BLE scan with zero count", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    bsp_ble_device_t devices[1];
    uint16_t device_count = 0;

    ret = bsp_ble_scan(devices, &device_count, 3);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_EQUAL(0, device_count);

    bsp_ble_deinit();
}

/* 测试7: 未初始化时扫描 */
TEST_CASE("BLE scan without init", "[bsp][ble]")
{
    bsp_ble_device_t devices[10];
    uint16_t device_count = 10;

    esp_err_t ret = bsp_ble_scan(devices, &device_count, 5);
    TEST_ASSERT_EQUAL(ESP_FAIL, ret);
}

/* 测试8: BLE广播 */
TEST_CASE("BLE advertising", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    ret = bsp_ble_start_advertising();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "BLE advertising started (use phone to scan for '%s')", CONFIG_BSP_BLE_DEVICE_NAME);
    vTaskDelay(pdMS_TO_TICKS(10000));  /* 广播10秒 */

    ret = bsp_ble_stop_advertising();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    bsp_ble_deinit();
}

/* 测试9: 重复启动广播 */
TEST_CASE("BLE repeated advertising start", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    ret = bsp_ble_start_advertising();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 第二次启动可能失败或成功（取决于实现） */
    ret = bsp_ble_start_advertising();
    ESP_LOGI(TAG, "Second advertising start result: %s", esp_err_to_name(ret));

    bsp_ble_stop_advertising();
    bsp_ble_deinit();
}

/* 测试10: 停止未启动的广播 */
TEST_CASE("BLE stop advertising without start", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    ret = bsp_ble_stop_advertising();
    /* 未启动时停止可能失败或成功 */
    ESP_LOGI(TAG, "Stop advertising result: %s", esp_err_to_name(ret));

    bsp_ble_deinit();
}

/* 测试11: 未初始化时启动广播 */
TEST_CASE("BLE advertising without init", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_start_advertising();
    TEST_ASSERT_EQUAL(ESP_FAIL, ret);
}

/* 测试12: 参数验证 */
TEST_CASE("BLE API parameter validation", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    /* 空指针测试 */
    ret = bsp_ble_scan(NULL, NULL, 5);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, ret);

    ret = bsp_ble_get_mac(NULL);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, ret);

    bsp_ble_deinit();
}

/* 测试13: 广播和扫描同时进行 */
TEST_CASE("BLE advertising and scanning simultaneously", "[bsp][ble]")
{
    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    /* 启动广播 */
    ret = bsp_ble_start_advertising();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 尝试扫描（可能失败，因为正在广播） */
    bsp_ble_device_t devices[5];
    uint16_t device_count = 5;

    ret = bsp_ble_scan(devices, &device_count, 3);
    ESP_LOGI(TAG, "Scan while advertising result: %s", esp_err_to_name(ret));

    bsp_ble_stop_advertising();
    bsp_ble_deinit();
}

/* 测试14: GATT连接测试（手动测试 - 需要客户端） */
TEST_CASE("BLE GATT connection", "[bsp][ble][manual]")
{
    TEST_IGNORE_MESSAGE("Manual test - requires BLE client connection");

    esp_err_t ret = bsp_ble_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    vTaskDelay(pdMS_TO_TICKS(2000));

    ret = bsp_ble_start_advertising();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "BLE advertising - connect with nRF Connect or similar app");
    ESP_LOGI(TAG, "Device name: %s", CONFIG_BSP_BLE_DEVICE_NAME);
    ESP_LOGI(TAG, "Waiting for connection (30 seconds)...");

    vTaskDelay(pdMS_TO_TICKS(30000));

    bsp_ble_stop_advertising();
    bsp_ble_deinit();
}

#endif  // CONFIG_BSP_BLE_SUPPORT

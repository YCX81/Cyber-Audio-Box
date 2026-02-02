/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "sdkconfig.h"

#ifdef CONFIG_BSP_WIFI_SUPPORT

#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "test_wifi";

/* 测试1: WiFi初始化和反初始化 */
TEST_CASE("WiFi init and deinit", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ret = bsp_wifi_deinit();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
}

/* 测试2: 重复初始化 */
TEST_CASE("WiFi repeated init", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 第二次初始化应该返回成功（幂等性） */
    ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ret = bsp_wifi_deinit();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
}

/* 测试3: WiFi扫描 */
TEST_CASE("WiFi scan", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    bsp_wifi_ap_record_t ap_records[10];
    uint16_t ap_count = 10;

    ret = bsp_wifi_scan(ap_records, &ap_count);
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ESP_LOGI(TAG, "Found %d WiFi APs:", ap_count);
    for (int i = 0; i < ap_count; i++) {
        ESP_LOGI(TAG, "  [%d] %s (RSSI: %d, Ch: %d, Auth: %d)",
                 i, ap_records[i].ssid, ap_records[i].rssi,
                 ap_records[i].channel, ap_records[i].authmode);
    }

    bsp_wifi_deinit();
}

/* 测试4: WiFi扫描空数组 */
TEST_CASE("WiFi scan with zero count", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    bsp_wifi_ap_record_t ap_records[1];
    uint16_t ap_count = 0;

    ret = bsp_wifi_scan(ap_records, &ap_count);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_EQUAL(0, ap_count);

    bsp_wifi_deinit();
}

/* 测试5: 未初始化时扫描 */
TEST_CASE("WiFi scan without init", "[bsp][wifi]")
{
    bsp_wifi_ap_record_t ap_records[10];
    uint16_t ap_count = 10;

    esp_err_t ret = bsp_wifi_scan(ap_records, &ap_count);
    TEST_ASSERT_EQUAL(ESP_FAIL, ret);
}

/* 测试6: WiFi连接状态检查 */
TEST_CASE("WiFi connection status", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 初始应该未连接 */
    bool connected = bsp_wifi_is_connected();
    TEST_ASSERT_FALSE(connected);

    bsp_wifi_deinit();
}

/* 测试7: 获取IP地址（未连接） */
TEST_CASE("WiFi get IP without connection", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    char ip_str[16];
    ret = bsp_wifi_get_ip(ip_str, sizeof(ip_str));
    TEST_ASSERT_EQUAL(ESP_FAIL, ret);

    bsp_wifi_deinit();
}

/* 测试8: WiFi连接（手动测试 - 需要实际凭据） */
TEST_CASE("WiFi connect", "[bsp][wifi][manual]")
{
    TEST_IGNORE_MESSAGE("Manual test - requires WiFi credentials");

    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 注意：需要修改为实际的WiFi SSID和密码 */
    bsp_wifi_config_t config = {
        .ssid = "TestSSID",
        .password = "TestPassword",
        .event_cb = NULL
    };

    ret = bsp_wifi_connect(&config);
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 等待连接 */
    vTaskDelay(pdMS_TO_TICKS(10000));

    bool connected = bsp_wifi_is_connected();
    TEST_ASSERT_TRUE(connected);

    char ip_str[16];
    ret = bsp_wifi_get_ip(ip_str, sizeof(ip_str));
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    ESP_LOGI(TAG, "IP Address: %s", ip_str);

    bsp_wifi_disconnect();
    vTaskDelay(pdMS_TO_TICKS(1000));

    bsp_wifi_deinit();
}

/* 测试9: WiFi连接错误凭据（手动测试） */
TEST_CASE("WiFi connect with wrong credentials", "[bsp][wifi][manual]")
{
    TEST_IGNORE_MESSAGE("Manual test - requires WiFi environment");

    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    bsp_wifi_config_t config = {
        .ssid = "NonExistentSSID12345",
        .password = "WrongPassword",
        .event_cb = NULL
    };

    ret = bsp_wifi_connect(&config);
    TEST_ASSERT_EQUAL(ESP_FAIL, ret);

    bool connected = bsp_wifi_is_connected();
    TEST_ASSERT_FALSE(connected);

    bsp_wifi_deinit();
}

/* 测试10: WiFi断开连接（未连接时） */
TEST_CASE("WiFi disconnect without connection", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    ret = bsp_wifi_disconnect();
    /* 未连接时断开可能失败，但不应该崩溃 */
    ESP_LOGI(TAG, "Disconnect result: %s", esp_err_to_name(ret));

    bsp_wifi_deinit();
}

/* 测试11: 参数验证 */
TEST_CASE("WiFi API parameter validation", "[bsp][wifi]")
{
    esp_err_t ret = bsp_wifi_init();
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    /* 空指针测试 */
    ret = bsp_wifi_scan(NULL, NULL);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, ret);

    ret = bsp_wifi_connect(NULL);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, ret);

    ret = bsp_wifi_get_ip(NULL, 16);
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, ret);

    char ip_str[8];
    ret = bsp_wifi_get_ip(ip_str, 8);  /* 缓冲区太小 */
    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_ARG, ret);

    bsp_wifi_deinit();
}

#endif  // CONFIG_BSP_WIFI_SUPPORT

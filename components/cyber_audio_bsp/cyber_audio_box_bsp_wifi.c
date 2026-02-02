/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "sdkconfig.h"

#ifdef CONFIG_BSP_WIFI_SUPPORT

#include <string.h>
#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "nvs_flash.h"

#ifdef CONFIG_BSP_WIFI_NTP_ENABLE
#include "esp_sntp.h"
#endif

#include "bsp/cyber_audio_box_bsp.h"

/* 日志标签 */
static const char *TAG = "bsp_wifi";

/* WiFi事件组位定义 */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

/* 静态变量 */
static bool s_wifi_initialized = false;
static bool s_wifi_connected = false;
static EventGroupHandle_t s_wifi_event_group = NULL;
static esp_netif_t *s_sta_netif = NULL;
static int s_retry_num = 0;
static bsp_wifi_config_t s_wifi_config = {0};

/* WiFi事件处理函数 */
static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "WiFi started, connecting to AP...");
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        s_wifi_connected = false;

#ifdef CONFIG_BSP_WIFI_AUTO_RECONNECT
        if (s_retry_num < CONFIG_BSP_WIFI_MAX_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "Retry connecting to AP... (%d/%d)", s_retry_num, CONFIG_BSP_WIFI_MAX_RETRY);
            vTaskDelay(pdMS_TO_TICKS(CONFIG_BSP_WIFI_RETRY_INTERVAL_MS));
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
            ESP_LOGE(TAG, "Failed to connect to AP after %d retries", CONFIG_BSP_WIFI_MAX_RETRY);
        }
#else
        xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        ESP_LOGW(TAG, "Disconnected from AP");
#endif

        /* 调用用户回调函数 */
        if (s_wifi_config.event_cb) {
            s_wifi_config.event_cb(WIFI_EVENT_STA_DISCONNECTED, NULL);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "Got IP address: " IPSTR, IP2STR(&event->ip_info.ip));

        s_retry_num = 0;
        s_wifi_connected = true;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);

#ifdef CONFIG_BSP_WIFI_NTP_ENABLE
        /* 同步NTP时间 */
        ESP_LOGI(TAG, "Initializing SNTP");
        esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, CONFIG_BSP_WIFI_NTP_SERVER);
        esp_sntp_init();

        /* 设置时区 */
        setenv("TZ", CONFIG_BSP_WIFI_TIMEZONE, 1);
        tzset();
#endif

        /* 调用用户回调函数 */
        if (s_wifi_config.event_cb) {
            s_wifi_config.event_cb(IP_EVENT_STA_GOT_IP, event_data);
        }
    }
}

esp_err_t bsp_wifi_init(void)
{
    if (s_wifi_initialized) {
        ESP_LOGW(TAG, "WiFi already initialized");
        return ESP_OK;
    }

    /* 初始化NVS（WiFi需要） */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* 创建事件组 */
    s_wifi_event_group = xEventGroupCreate();
    if (s_wifi_event_group == NULL) {
        ESP_LOGE(TAG, "Failed to create event group");
        return ESP_FAIL;
    }

    /* 初始化网络接口 */
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_sta_netif = esp_netif_create_default_wifi_sta();
    if (s_sta_netif == NULL) {
        ESP_LOGE(TAG, "Failed to create default WiFi STA netif");
        return ESP_FAIL;
    }

    /* 初始化WiFi */
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    /* 注册事件处理程序 */
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));

    /* 设置WiFi模式 */
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

#ifdef CONFIG_BSP_WIFI_POWER_SAVE
    /* 启用省电模式 */
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_MIN_MODEM));
    ESP_LOGI(TAG, "WiFi power save enabled");
#else
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
#endif

    s_wifi_initialized = true;
    ESP_LOGI(TAG, "WiFi initialized");

    return ESP_OK;
}

esp_err_t bsp_wifi_connect(const bsp_wifi_config_t *config)
{
    if (!s_wifi_initialized) {
        ESP_LOGE(TAG, "WiFi not initialized");
        return ESP_FAIL;
    }

    if (config == NULL) {
        ESP_LOGE(TAG, "Invalid config parameter");
        return ESP_ERR_INVALID_ARG;
    }

    /* 保存配置 */
    memcpy(&s_wifi_config, config, sizeof(bsp_wifi_config_t));

    /* 配置WiFi */
    wifi_config_t wifi_config = {
        .sta = {
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {
                .capable = true,
                .required = false
            },
        },
    };

    strncpy((char *)wifi_config.sta.ssid, config->ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, config->password, sizeof(wifi_config.sta.password) - 1);

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Connecting to SSID: %s", config->ssid);

    /* 等待连接或失败 */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdTRUE,
                                           pdFALSE,
                                           portMAX_DELAY);

    /* 清除事件位 */
    xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to SSID: %s", config->ssid);
        return ESP_OK;
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGE(TAG, "Failed to connect to SSID: %s", config->ssid);
        return ESP_FAIL;
    } else {
        ESP_LOGE(TAG, "Unexpected event");
        return ESP_FAIL;
    }
}

esp_err_t bsp_wifi_disconnect(void)
{
    if (!s_wifi_initialized) {
        ESP_LOGE(TAG, "WiFi not initialized");
        return ESP_FAIL;
    }

    esp_err_t ret = esp_wifi_disconnect();
    if (ret == ESP_OK) {
        s_wifi_connected = false;
        ESP_LOGI(TAG, "WiFi disconnected");
    }

    return ret;
}

esp_err_t bsp_wifi_scan(bsp_wifi_ap_record_t *ap_records, uint16_t *ap_count)
{
    if (!s_wifi_initialized) {
        ESP_LOGE(TAG, "WiFi not initialized");
        return ESP_FAIL;
    }

    if (ap_records == NULL || ap_count == NULL) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_ERR_INVALID_ARG;
    }

    /* 确保WiFi已启动 */
    esp_err_t ret = esp_wifi_start();
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_STATE) {
        ESP_LOGE(TAG, "Failed to start WiFi for scan");
        return ret;
    }

    /* 执行扫描 */
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
    };

    ret = esp_wifi_scan_start(&scan_config, true);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start WiFi scan: %s", esp_err_to_name(ret));
        return ret;
    }

    /* 获取扫描结果 */
    uint16_t scan_ap_num = *ap_count;
    wifi_ap_record_t *wifi_ap_records = malloc(scan_ap_num * sizeof(wifi_ap_record_t));
    if (wifi_ap_records == NULL) {
        ESP_LOGE(TAG, "Failed to allocate memory for scan results");
        return ESP_ERR_NO_MEM;
    }

    ret = esp_wifi_scan_get_ap_records(&scan_ap_num, wifi_ap_records);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get scan results: %s", esp_err_to_name(ret));
        free(wifi_ap_records);
        return ret;
    }

    /* 转换为BSP格式 */
    *ap_count = scan_ap_num;
    for (int i = 0; i < scan_ap_num; i++) {
        strncpy(ap_records[i].ssid, (char *)wifi_ap_records[i].ssid, sizeof(ap_records[i].ssid) - 1);
        ap_records[i].ssid[sizeof(ap_records[i].ssid) - 1] = '\0';
        ap_records[i].rssi = wifi_ap_records[i].rssi;
        ap_records[i].channel = wifi_ap_records[i].primary;
        ap_records[i].authmode = wifi_ap_records[i].authmode;
    }

    free(wifi_ap_records);
    ESP_LOGI(TAG, "WiFi scan completed, found %d APs", scan_ap_num);

    return ESP_OK;
}

bool bsp_wifi_is_connected(void)
{
    return s_wifi_connected;
}

esp_err_t bsp_wifi_get_ip(char *ip_str, size_t max_len)
{
    if (ip_str == NULL || max_len < 16) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_ERR_INVALID_ARG;
    }

    if (!s_wifi_connected || s_sta_netif == NULL) {
        ESP_LOGE(TAG, "WiFi not connected");
        return ESP_FAIL;
    }

    esp_netif_ip_info_t ip_info;
    esp_err_t ret = esp_netif_get_ip_info(s_sta_netif, &ip_info);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get IP info");
        return ret;
    }

    snprintf(ip_str, max_len, IPSTR, IP2STR(&ip_info.ip));
    return ESP_OK;
}

esp_err_t bsp_wifi_deinit(void)
{
    if (!s_wifi_initialized) {
        ESP_LOGW(TAG, "WiFi not initialized");
        return ESP_OK;
    }

#ifdef CONFIG_BSP_WIFI_NTP_ENABLE
    /* 停止SNTP */
    esp_sntp_stop();
#endif

    /* 停止WiFi */
    esp_wifi_stop();
    esp_wifi_deinit();

    /* 注销事件处理程序 */
    esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler);
    esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler);

    /* 清理资源 */
    if (s_sta_netif) {
        esp_netif_destroy(s_sta_netif);
        s_sta_netif = NULL;
    }

    if (s_wifi_event_group) {
        vEventGroupDelete(s_wifi_event_group);
        s_wifi_event_group = NULL;
    }

    s_wifi_initialized = false;
    s_wifi_connected = false;
    ESP_LOGI(TAG, "WiFi deinitialized");

    return ESP_OK;
}

#endif  // CONFIG_BSP_WIFI_SUPPORT

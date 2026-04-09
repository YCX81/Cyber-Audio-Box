/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "sdkconfig.h"

#ifdef CONFIG_BSP_BLE_SUPPORT

#include <string.h>
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs_flash.h"

/* NimBLE头文件 */
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "bsp/cyber_audio_box_bsp.h"

/* 日志标签 */
static const char *TAG = "bsp_ble";

/* UUID定义（示例测试服务） */
/* 自定义服务UUID: 6E400001-B5A3-F393-E0A9-E50E24DCCA9E (Nordic UART Service) */
static const ble_uuid128_t gatt_svr_svc_uuid =
    BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
                     0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e);

/* 特征UUID (TX): 6E400003-B5A3-F393-E0A9-E50E24DCCA9E */
static const ble_uuid128_t gatt_svr_chr_uuid =
    BLE_UUID128_INIT(0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
                     0x93, 0xf3, 0xa3, 0xb5, 0x03, 0x00, 0x40, 0x6e);

/* 静态变量 */
static bool s_ble_initialized = false;
static bool s_advertising = false;
static SemaphoreHandle_t s_scan_sem = NULL;
static bsp_ble_device_t *s_scan_devices = NULL;
static uint16_t s_scan_max_count = 0;
static uint16_t s_scan_count = 0;

/* GATT服务器回调函数 */
static int gatt_svr_chr_access(uint16_t conn_handle, uint16_t attr_handle,
                               struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    /* 简单的读写处理 */
    switch (ctxt->op) {
    case BLE_GATT_ACCESS_OP_READ_CHR:
        ESP_LOGI(TAG, "GATT characteristic read");
        return 0;

    case BLE_GATT_ACCESS_OP_WRITE_CHR:
        ESP_LOGI(TAG, "GATT characteristic write");
        return 0;

    default:
        ESP_LOGW(TAG, "Unexpected GATT operation: %d", ctxt->op);
        return BLE_ATT_ERR_UNLIKELY;
    }
}

/* GATT服务定义 */
static const struct ble_gatt_svc_def gatt_svr_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &gatt_svr_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[])
        {
            {
                .uuid = &gatt_svr_chr_uuid.u,
                .access_cb = gatt_svr_chr_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE,
            }, {
                0, /* 结束标记 */
            }
        },
    },
    {
        0, /* 结束标记 */
    },
};

/* GAP事件处理 */
static int ble_gap_event(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        ESP_LOGI(TAG, "Connection %s; status=%d",
                 event->connect.status == 0 ? "established" : "failed",
                 event->connect.status);
        break;

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "Disconnect; reason=%d", event->disconnect.reason);
        /* 自动重新开始广播 */
        if (s_advertising) {
            bsp_ble_start_advertising();
        }
        break;

    case BLE_GAP_EVENT_ADV_COMPLETE:
        ESP_LOGI(TAG, "Advertising complete");
        break;

    case BLE_GAP_EVENT_DISC:
        /* 扫描到设备 */
        if (s_scan_devices != NULL && s_scan_count < s_scan_max_count) {
            /* 保存MAC地址 */
            memcpy(s_scan_devices[s_scan_count].address, event->disc.addr.val, 6);

            /* 提取设备名称 */
            struct ble_hs_adv_fields fields;
            int rc = ble_hs_adv_parse_fields(&fields, event->disc.data, event->disc.length_data);
            if (rc == 0 && fields.name != NULL && fields.name_len > 0) {
                size_t copy_len = fields.name_len < (sizeof(s_scan_devices[s_scan_count].name) - 1)
                                  ? fields.name_len
                                  : (sizeof(s_scan_devices[s_scan_count].name) - 1);
                memcpy(s_scan_devices[s_scan_count].name, fields.name, copy_len);
                s_scan_devices[s_scan_count].name[copy_len] = '\0';
            } else {
                strcpy(s_scan_devices[s_scan_count].name, "Unknown");
            }

            /* 保存RSSI */
            s_scan_devices[s_scan_count].rssi = event->disc.rssi;

            s_scan_count++;
        }
        break;

    case BLE_GAP_EVENT_DISC_COMPLETE:
        ESP_LOGI(TAG, "Scan complete, found %d devices", s_scan_count);
        if (s_scan_sem != NULL) {
            xSemaphoreGive(s_scan_sem);
        }
        break;

    default:
        break;
    }

    return 0;
}

/* NimBLE主机任务 */
static void ble_host_task(void *param)
{
    ESP_LOGI(TAG, "BLE Host Task Started");
    nimble_port_run();
    nimble_port_freertos_deinit();
}

/* BLE栈同步回调 */
static void ble_on_sync(void)
{
    ESP_LOGI(TAG, "BLE stack synchronized");

    /* 确保使用公共地址 */
    ble_hs_id_infer_auto(0, NULL);

    /* 获取并打印BLE地址 */
    uint8_t addr[6] = {0};
    int rc = ble_hs_id_copy_addr(BLE_ADDR_PUBLIC, addr, NULL);
    if (rc == 0) {
        ESP_LOGI(TAG, "BLE Public Address: %02X:%02X:%02X:%02X:%02X:%02X",
                 addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);
    }
}

/* BLE栈重置回调 */
static void ble_on_reset(int reason)
{
    ESP_LOGE(TAG, "BLE stack reset, reason=%d", reason);
}

esp_err_t bsp_ble_init(void)
{
    if (s_ble_initialized) {
        ESP_LOGW(TAG, "BLE already initialized");
        return ESP_OK;
    }

    /* 初始化NVS（BLE需要） */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* 初始化NimBLE */
    ret = nimble_port_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize NimBLE: %s", esp_err_to_name(ret));
        return ret;
    }

    /* 初始化BLE主机配置 */
    ble_hs_cfg.sync_cb = ble_on_sync;
    ble_hs_cfg.reset_cb = ble_on_reset;

    /* 初始化GATT服务 */
    int rc = ble_gatts_count_cfg(gatt_svr_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to count GATT services: %d", rc);
        return ESP_FAIL;
    }

    rc = ble_gatts_add_svcs(gatt_svr_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to add GATT services: %d", rc);
        return ESP_FAIL;
    }

    /* 设置设备名称 */
    rc = ble_svc_gap_device_name_set(CONFIG_BSP_BLE_DEVICE_NAME);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to set device name: %d", rc);
        return ESP_FAIL;
    }

    /* 创建扫描信号量 */
    s_scan_sem = xSemaphoreCreateBinary();
    if (s_scan_sem == NULL) {
        ESP_LOGE(TAG, "Failed to create scan semaphore");
        return ESP_FAIL;
    }

    /* 启动BLE主机任务 */
    nimble_port_freertos_init(ble_host_task);

    s_ble_initialized = true;
    ESP_LOGI(TAG, "BLE initialized");

    return ESP_OK;
}

esp_err_t bsp_ble_start_advertising(void)
{
    if (!s_ble_initialized) {
        ESP_LOGE(TAG, "BLE not initialized");
        return ESP_FAIL;
    }

    /* 配置广播参数 */
    struct ble_gap_adv_params adv_params = {0};
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;  /* 可连接 */
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;  /* 可发现 */

    /* 配置广播数据 */
    struct ble_hs_adv_fields fields = {0};
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (uint8_t *)CONFIG_BSP_BLE_DEVICE_NAME;
    fields.name_len = strlen(CONFIG_BSP_BLE_DEVICE_NAME);
    fields.name_is_complete = 1;

    int rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to set advertising data: %d", rc);
        return ESP_FAIL;
    }

    /* 开始广播 */
    rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER,
                           &adv_params, ble_gap_event, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to start advertising: %d", rc);
        return ESP_FAIL;
    }

    s_advertising = true;
    ESP_LOGI(TAG, "BLE advertising started");

    return ESP_OK;
}

esp_err_t bsp_ble_stop_advertising(void)
{
    if (!s_ble_initialized) {
        ESP_LOGE(TAG, "BLE not initialized");
        return ESP_FAIL;
    }

    int rc = ble_gap_adv_stop();
    if (rc != 0 && rc != BLE_HS_EALREADY) {
        ESP_LOGE(TAG, "Failed to stop advertising: %d", rc);
        return ESP_FAIL;
    }

    s_advertising = false;
    ESP_LOGI(TAG, "BLE advertising stopped");

    return ESP_OK;
}

esp_err_t bsp_ble_scan(bsp_ble_device_t *devices, uint16_t *device_count, uint8_t scan_duration_sec)
{
    if (!s_ble_initialized) {
        ESP_LOGE(TAG, "BLE not initialized");
        return ESP_FAIL;
    }

    if (devices == NULL || device_count == NULL) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_ERR_INVALID_ARG;
    }

    /* 设置扫描参数 */
    s_scan_devices = devices;
    s_scan_max_count = *device_count;
    s_scan_count = 0;

    /* 配置扫描参数 */
    struct ble_gap_disc_params disc_params = {0};
    disc_params.filter_duplicates = 1;  /* 过滤重复设备 */
    disc_params.passive = 0;             /* 主动扫描 */
    disc_params.itvl = 0;                /* 使用默认间隔 */
    disc_params.window = 0;              /* 使用默认窗口 */
    disc_params.filter_policy = 0;       /* 无过滤 */
    disc_params.limited = 0;             /* 通用发现 */

    /* 开始扫描 */
    int rc = ble_gap_disc(BLE_OWN_ADDR_PUBLIC, scan_duration_sec * 1000,
                          &disc_params, ble_gap_event, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to start scan: %d", rc);
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "BLE scan started, duration: %d seconds", scan_duration_sec);

    /* 等待扫描完成 */
    if (xSemaphoreTake(s_scan_sem, pdMS_TO_TICKS((scan_duration_sec + 2) * 1000)) != pdTRUE) {
        ESP_LOGW(TAG, "Scan timeout");
        ble_gap_disc_cancel();
    }

    /* 返回扫描结果数量 */
    *device_count = s_scan_count;

    /* 清理 */
    s_scan_devices = NULL;
    s_scan_max_count = 0;
    s_scan_count = 0;

    return ESP_OK;
}

esp_err_t bsp_ble_get_mac(uint8_t *mac)
{
    if (!s_ble_initialized) {
        ESP_LOGE(TAG, "BLE not initialized");
        return ESP_FAIL;
    }

    if (mac == NULL) {
        ESP_LOGE(TAG, "Invalid parameter");
        return ESP_ERR_INVALID_ARG;
    }

    /* 获取BLE公共地址 */
    int rc = ble_hs_id_copy_addr(BLE_ADDR_PUBLIC, mac, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to get BLE address: %d", rc);
        return ESP_FAIL;
    }

    return ESP_OK;
}

esp_err_t bsp_ble_deinit(void)
{
    if (!s_ble_initialized) {
        ESP_LOGW(TAG, "BLE not initialized");
        return ESP_OK;
    }

    /* 停止广播 */
    if (s_advertising) {
        bsp_ble_stop_advertising();
    }

    /* 反初始化NimBLE */
    int rc = nimble_port_stop();
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to stop NimBLE: %d", rc);
    }

    nimble_port_deinit();

    /* 清理资源 */
    if (s_scan_sem != NULL) {
        vSemaphoreDelete(s_scan_sem);
        s_scan_sem = NULL;
    }

    s_ble_initialized = false;
    s_advertising = false;
    ESP_LOGI(TAG, "BLE deinitialized");

    return ESP_OK;
}

#endif  // CONFIG_BSP_BLE_SUPPORT

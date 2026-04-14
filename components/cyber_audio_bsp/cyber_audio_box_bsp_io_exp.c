/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp_priv.h"
#include "driver/i2c_master.h"
#include "pca9557.h"

static const char* TAG = "BSP_IO_EXP";

static i2c_master_dev_handle_t pca9557_handle = NULL;
static bool pca9557_initialized = false;

esp_err_t bsp_io_expander_init(void)
{
    if (pca9557_initialized) {
        return ESP_OK;
    }

    i2c_device_config_t* pca9557_dev_cfg =
        PCA9557_I2C_CreateDeviceConfig(PCA9557_I2C_ADDR);
    if (pca9557_dev_cfg == NULL) {
        ESP_LOGE(TAG, "PCA9557 create config failed");
        return ESP_FAIL;
    }

    pca9557_handle =
        PCA9557_I2C_MasterBusAddDevice(bsp_i2c_get_handle(), pca9557_dev_cfg);
    if (pca9557_handle == NULL) {
        ESP_LOGE(TAG, "PCA9557 add device failed");
        return ESP_FAIL;
    }

    PCA9557_Init(pca9557_handle);

    PCA9557_SetPinMode(pca9557_handle, PCA9557_GPIO_PIN0,
                       PCA9557_GPIO_MODE_OUTPUT);  // LCD_CS
    PCA9557_SetPinMode(pca9557_handle, PCA9557_GPIO_PIN1,
                       PCA9557_GPIO_MODE_OUTPUT);  // PA_EN
    PCA9557_SetPinMode(pca9557_handle, PCA9557_GPIO_PIN2,
                       PCA9557_GPIO_MODE_OUTPUT);  // DVP_PWDN

    PCA9557_WritePin(pca9557_handle, PCA9557_GPIO_PIN0,
                     PCA9557_GPIO_VALUE_HIGH);  // LCD_CS=1
    PCA9557_WritePin(pca9557_handle, PCA9557_GPIO_PIN1,
                     PCA9557_GPIO_VALUE_LOW);  // PA_EN=0
    PCA9557_WritePin(pca9557_handle, PCA9557_GPIO_PIN2,
                     PCA9557_GPIO_VALUE_HIGH);  // DVP_PWDN=1

    pca9557_initialized = true;
    return ESP_OK;
}

esp_err_t bsp_io_expander_set_lcd_cs(uint8_t level)
{
    if (!pca9557_initialized) {
        ESP_LOGE(TAG, "PCA9557 not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    PCA9557_WritePin(pca9557_handle, PCA9557_GPIO_PIN0,
                     level ? PCA9557_GPIO_VALUE_HIGH : PCA9557_GPIO_VALUE_LOW);
    return ESP_OK;
}

esp_err_t bsp_io_expander_set_pa_en(uint8_t level)
{
    if (!pca9557_initialized) {
        ESP_LOGE(TAG, "PCA9557 not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    PCA9557_WritePin(pca9557_handle, PCA9557_GPIO_PIN1,
                     level ? PCA9557_GPIO_VALUE_HIGH : PCA9557_GPIO_VALUE_LOW);
    return ESP_OK;
}

esp_err_t bsp_io_expander_set_dvp_pwdn(uint8_t level)
{
    if (!pca9557_initialized) {
        ESP_LOGE(TAG, "PCA9557 not initialized");
        return ESP_ERR_INVALID_STATE;
    }
    PCA9557_WritePin(pca9557_handle, PCA9557_GPIO_PIN2,
                     level ? PCA9557_GPIO_VALUE_HIGH : PCA9557_GPIO_VALUE_LOW);
    return ESP_OK;
}

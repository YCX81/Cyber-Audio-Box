/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp_priv.h"
#include "driver/i2c_master.h"

static const char* TAG = "CYBER_AUDIO_BOX";

static i2c_master_bus_handle_t i2c_bus_handle = NULL;
static bool i2c_initialized = false;

esp_err_t bsp_i2c_init(void)
{
    if (i2c_initialized) {
        return ESP_OK;
    }

    i2c_master_bus_config_t i2c_bus_cfg = {.i2c_port = BSP_I2C_NUM,
                                           .sda_io_num = BSP_I2C_SDA,
                                           .scl_io_num = BSP_I2C_SCL,
                                           .clk_source = I2C_CLK_SRC_DEFAULT,
                                           .glitch_ignore_cnt = 7,
                                           .flags.enable_internal_pullup = false
                                          };

    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus_handle), TAG,
                        "I2C master bus initial error");
    i2c_initialized = true;

    return ESP_OK;
}

esp_err_t bsp_i2c_deinit(void)
{
    if (!i2c_initialized || i2c_bus_handle == NULL) {
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(i2c_del_master_bus(i2c_bus_handle), TAG,
                        "I2C master bus delete error");
    i2c_bus_handle = NULL;
    i2c_initialized = false;

    return ESP_OK;
}

i2c_master_bus_handle_t bsp_i2c_get_handle(void)
{
    return i2c_bus_handle;
}

esp_err_t bsp_board_init(void)
{
    ESP_RETURN_ON_ERROR(bsp_i2c_init(), TAG, "I2C init failed");
    // TODO: add subsystem init calls in dependency order
    return ESP_OK;
}

/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp/cyber_audio_box_bsp.h"

#include <string.h>

#include "PCA9557.h" // IO Expander (zqxy/pca9557 - compatible with I2C master API)
#include "bsp/display.h"
#include "bsp/touch.h"
#include "bsp_err_check.h"
#include "button_gpio.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_codec_dev_defaults.h"
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_touch_ft5x06.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "esp_vfs_fat.h"
#include "iot_button.h"
#include "qmi8658.h" // IMU Sensor

static const char *TAG = "CYBER_AUDIO_BOX";

/** @cond */
_Static_assert(CONFIG_ESP_LCD_TOUCH_MAX_BUTTONS > 0,
               "Touch buttons must be supported for this BSP");
/** @endcond */

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
static lv_display_t *disp;
static lv_indev_t *disp_indev = NULL;
static esp_lcd_panel_handle_t panel_handle = NULL;
static esp_lcd_panel_io_handle_t panel_io_handle = NULL;

// Display rotation configuration state
typedef struct {
    bool swap_xy;
    bool mirror_x;
    bool mirror_y;
} bsp_display_rotation_config_t;

// Current rotation configuration (default: landscape 320x240)
static bsp_display_rotation_config_t current_rotation = {
    .swap_xy = true, // Swap XY: 240x320 鈫?320x240
    .mirror_x = true,
    .mirror_y = false
};
#endif // (BSP_CONFIG_NO_GRAPHIC_LIB == 0)

static esp_lcd_touch_handle_t tp;       // LCD touch handle
static sdmmc_card_t *bsp_sdcard = NULL; // Global uSD card handler
static bool spi_sd_initialized = false;

/**
 * @brief I2C handle for BSP usage
 *
 * In IDF v5.4 you can call i2c_master_get_bus_handle(BSP_I2C_NUM,
 * i2c_master_bus_handle_t *ret_handle) from #include
 * "esp_private/i2c_platform.h" to get this handle
 *
 * For IDF 5.2 and 5.3 you must call bsp_i2c_get_handle()
 */
static i2c_master_bus_handle_t i2c_handle = NULL;
static bool i2c_initialized = false;

// PCA9557 IO Expander handle (zqxy/pca9557 - uses I2C master API)
static i2c_master_dev_handle_t pca9557_handle = NULL;
static bool pca9557_initialized = false;

// QMI8658 IMU sensor handle
static qmi8658_dev_t qmi8658_dev = {0};
static bool qmi8658_initialized = false;

// This is just a wrapper to get function signature for espressif/button API
// NOTE: Button support disabled for now - button API v3 has different structure
// All button-related code commented out until proper v3 API migration
/*
// callback
static uint8_t bsp_get_main_button(void* button_driver);

typedef enum { BSP_BUTTON_TYPE_GPIO, BSP_BUTTON_TYPE_CUSTOM } bsp_button_type_t;

typedef struct {
  bsp_button_type_t type;
  union {
    button_gpio_config_t gpio;
    button_driver_t custom;
  } cfg;
} bsp_button_config_t;

// Cyber Audio Box only has touch screen buttons, no physical buttons
static const bsp_button_config_t bsp_button_config[BSP_BUTTON_NUM] = {
    {.type = BSP_BUTTON_TYPE_CUSTOM,
     .cfg.custom = {.enable_power_save = false,
                    .get_key_level = bsp_get_main_button,
                    .enter_power_save = NULL,
                    .del = NULL}}};
*/

esp_err_t bsp_i2c_init(void)
{
    /* I2C was initialized before */
    if (i2c_initialized) {
        return ESP_OK;
    }

    const i2c_master_bus_config_t i2c_config = {
        .i2c_port = BSP_I2C_NUM,
        .sda_io_num = BSP_I2C_SDA,
        .scl_io_num = BSP_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
    };
    BSP_ERROR_CHECK_RETURN_ERR(i2c_new_master_bus(&i2c_config, &i2c_handle));

    i2c_initialized = true;
    return ESP_OK;
}

esp_err_t bsp_i2c_deinit(void)
{
    BSP_ERROR_CHECK_RETURN_ERR(i2c_del_master_bus(i2c_handle));
    i2c_initialized = false;
    return ESP_OK;
}

i2c_master_bus_handle_t bsp_i2c_get_handle(void)
{
    bsp_i2c_init();
    return i2c_handle;
}

// Unused helper function - commented out to avoid warnings
/*
static esp_err_t bsp_i2c_device_probe(uint8_t addr) {
  return i2c_master_probe(i2c_handle, addr, 100);
}
*/

/******************************************************************************
 * Board Initialization - One-call setup for all peripherals
 *****************************************************************************/

esp_err_t bsp_board_init(void)
{
    esp_err_t ret = ESP_OK;

    ESP_LOGI(TAG, "Initializing Cyber Audio Box board peripherals...");

    /* Step 1: Initialize I2C bus (shared by all I2C devices) */
    ret = bsp_i2c_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C initialization failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "I2C bus initialized");

    /* Step 2: Initialize IO Expander (required for LCD CS, PA EN, Camera control)
     */
    ret = bsp_io_expander_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "IO Expander initialization failed: %s",
                 esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "PCA9557 IO Expander initialized");

    /* Step 3: Initialize IMU Sensor (optional, continue if fails) */
    ret = bsp_imu_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "IMU initialization failed (optional): %s",
                 esp_err_to_name(ret));
        // Don't return error - IMU is optional
    } else {
        ESP_LOGI(TAG, "QMI8658 IMU Sensor initialized");
    }

    ESP_LOGI(TAG, "Board initialization completed successfully");
    return ESP_OK;
}

esp_err_t bsp_spiffs_mount(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = CONFIG_BSP_SPIFFS_MOUNT_POINT,
        .partition_label = CONFIG_BSP_SPIFFS_PARTITION_LABEL,
        .max_files = CONFIG_BSP_SPIFFS_MAX_FILES,
#ifdef CONFIG_BSP_SPIFFS_FORMAT_ON_MOUNT_FAIL
        .format_if_mount_failed = true,
#else
        .format_if_mount_failed = false,
#endif
    };

    esp_err_t ret_val = esp_vfs_spiffs_register(&conf);

    BSP_ERROR_CHECK_RETURN_ERR(ret_val);

    size_t total = 0, used = 0;
    ret_val = esp_spiffs_info(conf.partition_label, &total, &used);
    if (ret_val != ESP_OK) {
        ESP_LOGE(TAG, "Failed to get SPIFFS partition information (%s)",
                 esp_err_to_name(ret_val));
    } else {
        ESP_LOGI(TAG, "Partition size: total: %d, used: %d", total, used);
    }

    return ret_val;
}

esp_err_t bsp_spiffs_unmount(void)
{
    return esp_vfs_spiffs_unregister(CONFIG_BSP_SPIFFS_PARTITION_LABEL);
}

sdmmc_card_t *bsp_sdcard_get_handle(void)
{
    return bsp_sdcard;
}

void bsp_sdcard_get_sdmmc_host(const int slot, sdmmc_host_t *config)
{
    assert(config);

    sdmmc_host_t host_config = SDMMC_HOST_DEFAULT();

    memcpy(config, &host_config, sizeof(sdmmc_host_t));
}

void bsp_sdcard_get_sdspi_host(const int slot, sdmmc_host_t *config)
{
    assert(config);

    sdmmc_host_t host_config = SDSPI_HOST_DEFAULT();
    host_config.slot = slot;

    memcpy(config, &host_config, sizeof(sdmmc_host_t));
}

void bsp_sdcard_sdmmc_get_slot(const int slot, sdmmc_slot_config_t *config)
{
    assert(config);
    memset(config, 0, sizeof(sdmmc_slot_config_t));

    /* SD card uses 1-bit SDMMC mode */
    config->cd = SDMMC_SLOT_NO_CD;
    config->wp = SDMMC_SLOT_NO_WP;
    config->cmd = BSP_SD_CMD;
    config->clk = BSP_SD_CLK;
    config->d0 = BSP_SD_D0;
    config->width = 1; // 1-bit mode
    config->flags = SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
}

void bsp_sdcard_sdspi_get_slot(const spi_host_device_t spi_host,
                               sdspi_device_config_t *config)
{
    assert(config);
    memset(config, 0, sizeof(sdspi_device_config_t));

    config->gpio_cs = BSP_SD_SPI_CS;
    config->gpio_cd = SDSPI_SLOT_NO_CD;
    config->gpio_wp = SDSPI_SLOT_NO_WP;
    config->gpio_int = GPIO_NUM_NC;
    config->host_id = spi_host;
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 0)
    config->gpio_wp_polarity = SDSPI_IO_ACTIVE_LOW;
#endif
}

esp_err_t bsp_sdcard_sdmmc_mount(bsp_sdcard_cfg_t *cfg)
{
    sdmmc_host_t sdhost = {0};
    sdmmc_slot_config_t sdslot = {0};
    const esp_vfs_fat_sdmmc_mount_config_t mount_config = {
#ifdef CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL
        .format_if_mount_failed = true,
#else
        .format_if_mount_failed = false,
#endif
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };
    assert(cfg);

    /* Cyber Audio Box: No SD power control pin */

    if (!cfg->mount) {
        cfg->mount = &mount_config;
    }

    if (!cfg->host) {
        bsp_sdcard_get_sdmmc_host(SDMMC_HOST_SLOT_0, &sdhost);
        cfg->host = &sdhost;
    }

    if (!cfg->slot.sdmmc) {
        bsp_sdcard_sdmmc_get_slot(SDMMC_HOST_SLOT_0, &sdslot);
        cfg->slot.sdmmc = &sdslot;
    }

#if !CONFIG_FATFS_LONG_FILENAMES
    ESP_LOGW(TAG,
             "Warning: Long filenames on SD card are disabled in menuconfig!");
#endif

    return esp_vfs_fat_sdmmc_mount(BSP_SD_MOUNT_POINT, cfg->host, cfg->slot.sdmmc,
                                   cfg->mount, &bsp_sdcard);
}

esp_err_t bsp_sdcard_sdspi_mount(bsp_sdcard_cfg_t *cfg)
{
    sdmmc_host_t sdhost = {0};
    sdspi_device_config_t sdslot = {0};
    const esp_vfs_fat_sdmmc_mount_config_t mount_config = {
#ifdef CONFIG_BSP_SD_FORMAT_ON_MOUNT_FAIL
        .format_if_mount_failed = true,
#else
        .format_if_mount_failed = false,
#endif
        .max_files = 5,
        .allocation_unit_size = 16 * 1024
    };
    assert(cfg);

    /* Cyber Audio Box: No SD power control pin */

    ESP_LOGD(TAG, "Initialize SPI bus");
    const spi_bus_config_t buscfg = {
        .sclk_io_num = BSP_SD_SPI_CLK,
        .mosi_io_num = BSP_SD_SPI_MOSI,
        .miso_io_num = BSP_SD_SPI_MISO,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = 4000,
    };
    ESP_RETURN_ON_ERROR(
        spi_bus_initialize(BSP_SDSPI_HOST, &buscfg, SPI_DMA_CH_AUTO), TAG,
        "SPI init failed");
    spi_sd_initialized = true;

    if (!cfg->mount) {
        cfg->mount = &mount_config;
    }

    if (!cfg->host) {
        bsp_sdcard_get_sdspi_host(SDMMC_HOST_SLOT_0, &sdhost);
        cfg->host = &sdhost;
    }

    if (!cfg->slot.sdspi) {
        bsp_sdcard_sdspi_get_slot(BSP_SDSPI_HOST, &sdslot);
        cfg->slot.sdspi = &sdslot;
    }

#if !CONFIG_FATFS_LONG_FILENAMES
    ESP_LOGW(TAG,
             "Warning: Long filenames on SD card are disabled in menuconfig!");
#endif

    return esp_vfs_fat_sdspi_mount(BSP_SD_MOUNT_POINT, cfg->host, cfg->slot.sdspi,
                                   cfg->mount, &bsp_sdcard);
}

esp_err_t bsp_sdcard_mount(void)
{
    bsp_sdcard_cfg_t cfg = {0};
    return bsp_sdcard_sdmmc_mount(&cfg);
}

esp_err_t bsp_sdcard_unmount(void)
{
    esp_err_t ret = ESP_OK;

    ret |= esp_vfs_fat_sdcard_unmount(BSP_SD_MOUNT_POINT, bsp_sdcard);
    bsp_sdcard = NULL;

    if (spi_sd_initialized) {
        ret |= spi_bus_free(BSP_SDSPI_HOST);
        spi_sd_initialized = false;
    }

    /* Cyber Audio Box: No SD power control pin */

    return ret;
}

esp_codec_dev_handle_t bsp_audio_codec_speaker_init(void)
{
    const audio_codec_data_if_t *i2s_data_if = bsp_audio_get_codec_itf();
    if (i2s_data_if == NULL) {
        /* Initialize I2C */
        if (bsp_i2c_init() != ESP_OK) {
            return NULL;
        }
        /* Configure I2S peripheral and Power Amplifier */
        if (bsp_audio_init(NULL) != ESP_OK) {
            return NULL;
        }
        i2s_data_if = bsp_audio_get_codec_itf();
    }
    assert(i2s_data_if);

    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();

    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = BSP_I2C_NUM,
        .addr = ES8311_CODEC_DEFAULT_ADDR,
        .bus_handle = i2c_handle,
    };
    const audio_codec_ctrl_if_t *i2c_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    BSP_NULL_CHECK(i2c_ctrl_if, NULL);

    esp_codec_dev_hw_gain_t gain = {
        .pa_voltage = 5.0,
        .codec_dac_voltage = 3.3,
    };

    es8311_codec_cfg_t es8311_cfg = {
        .ctrl_if = i2c_ctrl_if,
        .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = BSP_POWER_AMP_IO,
        .pa_reverted = false,
        .master_mode = false,
        .use_mclk = true,
        .digital_mic = false,
        .invert_mclk = false,
        .invert_sclk = false,
        .hw_gain = gain,
    };
    const audio_codec_if_t *es8311_dev = es8311_codec_new(&es8311_cfg);
    BSP_NULL_CHECK(es8311_dev, NULL);

    esp_codec_dev_cfg_t codec_dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
        .codec_if = es8311_dev,
        .data_if = i2s_data_if,
    };
    return esp_codec_dev_new(&codec_dev_cfg);
}

esp_codec_dev_handle_t bsp_audio_codec_microphone_init(void)
{
    const audio_codec_data_if_t *i2s_data_if = bsp_audio_get_codec_itf();
    if (i2s_data_if == NULL) {
        /* Initialize I2C */
        if (bsp_i2c_init() != ESP_OK) {
            return NULL;
        }
        /* Configure I2S peripheral and Power Amplifier */
        if (bsp_audio_init(NULL) != ESP_OK) {
            return NULL;
        }
        i2s_data_if = bsp_audio_get_codec_itf();
    }
    assert(i2s_data_if);

    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = BSP_I2C_NUM,
        .addr = BSP_ES7210_I2C_ADDR, // Hardware-specific ES7210 address (ADDR pin tied high)
        .bus_handle = i2c_handle,
    };
    const audio_codec_ctrl_if_t *i2c_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    BSP_NULL_CHECK(i2c_ctrl_if, NULL);

    es7210_codec_cfg_t es7210_cfg = {
        .ctrl_if = i2c_ctrl_if,
        .mic_selected =
        ES7210_SEL_MIC1 | ES7210_SEL_MIC2 | ES7210_SEL_MIC3 | ES7210_SEL_MIC4,
    };
    const audio_codec_if_t *es7210_dev = es7210_codec_new(&es7210_cfg);
    // ES7210 microphone may not be populated on all boards - return NULL
    // gracefully
    if (es7210_dev == NULL) {
        ESP_LOGW(TAG,
                 "ES7210 microphone codec initialization failed - hardware may not "
                 "be populated");
        return NULL;
    }

    esp_codec_dev_cfg_t codec_es7210_dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_IN,
        .codec_if = es7210_dev,
        .data_if = i2s_data_if,
    };
    return esp_codec_dev_new(&codec_es7210_dev_cfg);
}

// Bit number used to represent command and parameter
#define BSP_LCD_CMD_BITS 8
#define BSP_LCD_PARAM_BITS 8
#define BSP_LCD_LEDC_CH CONFIG_BSP_DISPLAY_BRIGHTNESS_LEDC_CH

// PCA9557 IO Expander internal configuration
#define BSP_PCA9557_INITIAL_OUTPUT_STATE 0x05 // LCD_CS=1(H), PA_EN=0(L), DVP_PWDN=1(H)
#define BSP_PCA9557_PIN_CONFIG           0xF8 // IO0-2 as outputs, others as inputs

esp_err_t bsp_display_brightness_init(void)
{
    static bool backlight_initialized = false;

    // Prevent duplicate initialization
    if (backlight_initialized) {
        ESP_LOGD(TAG, "Backlight already initialized, skipping");
        return ESP_OK;
    }

    // Setup LEDC peripheral for PWM backlight control
    const ledc_channel_config_t LCD_backlight_channel = {
        .gpio_num = BSP_LCD_BACKLIGHT,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = BSP_LCD_LEDC_CH,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = 0, // Use Timer 0 (standard configuration)
        .duty = 0,
        .hpoint = 0,
        .flags.output_invert = true // Critical for correct backlight control
    };
    const ledc_timer_config_t LCD_backlight_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = 0, // Use Timer 0 (standard configuration)
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK
    };

    BSP_ERROR_CHECK_RETURN_ERR(ledc_timer_config(&LCD_backlight_timer));
    BSP_ERROR_CHECK_RETURN_ERR(ledc_channel_config(&LCD_backlight_channel));

    backlight_initialized = true;
    ESP_LOGI(TAG, "LCD backlight initialized");

    return ESP_OK;
}

esp_err_t bsp_display_brightness_set(int brightness_percent)
{
    if (brightness_percent > 100) {
        brightness_percent = 100;
    }
    if (brightness_percent < 0) {
        brightness_percent = 0;
    }

    ESP_LOGI(TAG, "Setting LCD backlight: %d%%", brightness_percent);
    uint32_t duty_cycle = (1023 * brightness_percent) /
                          100; // LEDC resolution set to 10bits, thus: 100% = 1023
    BSP_ERROR_CHECK_RETURN_ERR(
        ledc_set_duty(LEDC_LOW_SPEED_MODE, BSP_LCD_LEDC_CH, duty_cycle));
    BSP_ERROR_CHECK_RETURN_ERR(
        ledc_update_duty(LEDC_LOW_SPEED_MODE, BSP_LCD_LEDC_CH));

    return ESP_OK;
}

esp_err_t bsp_display_backlight_off(void)
{
    return bsp_display_brightness_set(0);
}

esp_err_t bsp_display_backlight_on(void)
{
    return bsp_display_brightness_set(100);
}

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
static esp_err_t bsp_lcd_enter_sleep(void)
{
    assert(panel_handle);
    return esp_lcd_panel_disp_on_off(panel_handle, false);
}

static esp_err_t bsp_lcd_exit_sleep(void)
{
    assert(panel_handle);
    return esp_lcd_panel_disp_on_off(panel_handle, true);
}
#endif // (BSP_CONFIG_NO_GRAPHIC_LIB == 0)

esp_err_t bsp_display_new(const bsp_display_config_t *config,
                          esp_lcd_panel_handle_t *ret_panel,
                          esp_lcd_panel_io_handle_t *ret_io)
{
    esp_err_t ret = ESP_OK;
    assert(config != NULL && config->max_transfer_sz > 0);

    ESP_RETURN_ON_ERROR(bsp_display_brightness_init(), TAG,
                        "Brightness init failed");

    /* Initialize I2C */
    BSP_ERROR_CHECK_RETURN_ERR(bsp_i2c_init());

    /* Initialize IO Expander (required for LCD CS control) */
    ESP_RETURN_ON_ERROR(bsp_io_expander_init(), TAG, "IO Expander init failed");

    ESP_LOGD(TAG, "Initialize SPI bus");
    const spi_bus_config_t buscfg = {
        .sclk_io_num = BSP_LCD_PCLK,
        .mosi_io_num = BSP_LCD_DATA0,
        .miso_io_num = GPIO_NUM_NC,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = config->max_transfer_sz,
    };
    ESP_RETURN_ON_ERROR(
        spi_bus_initialize(BSP_LCD_SPI_NUM, &buscfg, SPI_DMA_CH_AUTO), TAG,
        "SPI init failed");

    ESP_LOGD(TAG, "Install panel IO");
    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = BSP_LCD_DC,
        .cs_gpio_num = BSP_LCD_CS,
        .pclk_hz = BSP_LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits = BSP_LCD_CMD_BITS,
        .lcd_param_bits = BSP_LCD_PARAM_BITS,
        .spi_mode = 2, // ST7789 requires SPI mode 2 (CPOL=1, CPHA=0)
        .trans_queue_depth = 10,
    };
    ESP_GOTO_ON_ERROR(
        esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)BSP_LCD_SPI_NUM,
                                 &io_config, ret_io),
        err, TAG, "New panel IO failed");

    ESP_LOGD(TAG, "Install ST7789 LCD driver");

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BSP_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB, // ST7789 requires RGB order
        .data_endian = LCD_RGB_DATA_ENDIAN_BIG,
        .bits_per_pixel = BSP_LCD_BITS_PER_PIXEL,
    };

    /* Fixed ST7789 LCD driver */
    ESP_GOTO_ON_ERROR(esp_lcd_new_panel_st7789(
                          *ret_io,
                          (const esp_lcd_panel_dev_config_t *)&panel_config,
                          ret_panel),
                      err, TAG, "New ST7789 panel failed");

    /* IMPORTANT: Reset LCD first with CS HIGH, then pull CS LOW
     * ST7789 datasheet requires CS to be HIGH during reset sequence */
    esp_lcd_panel_reset(*ret_panel);

    /* After reset completes, pull CS LOW to select LCD on SPI bus
     * Note: CS is controlled by PCA9557 IO expander
     * Keep CS LOW permanently since this SPI bus is dedicated to LCD */
    ESP_GOTO_ON_ERROR(bsp_io_expander_set_lcd_cs(0), err, TAG,
                      "Failed to enable LCD CS");
    ESP_LOGI(TAG, "LCD CS enabled (pulled LOW after reset)");

    /* Now send initialization commands to LCD */
    esp_lcd_panel_init(*ret_panel);
    /* ST7789 requires color inversion for correct display*/
    esp_lcd_panel_invert_color(*ret_panel, true);

    /* Apply current rotation configuration (controlled by current_rotation) */
#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
    ESP_LOGI(TAG, "Applying LCD rotation: swap_xy=%d, mirror_x=%d, mirror_y=%d",
             current_rotation.swap_xy, current_rotation.mirror_x,
             current_rotation.mirror_y);
    esp_lcd_panel_swap_xy(*ret_panel, current_rotation.swap_xy);
    esp_lcd_panel_mirror(*ret_panel, current_rotation.mirror_x,
                         current_rotation.mirror_y);
#else
    /* Default configuration if graphics library is disabled */
    esp_lcd_panel_swap_xy(*ret_panel, true);
    esp_lcd_panel_mirror(*ret_panel, true, false);
#endif

    return ret;

err:
    if (*ret_panel) {
        esp_lcd_panel_del(*ret_panel);
    }
    if (*ret_io) {
        esp_lcd_panel_io_del(*ret_io);
    }
    spi_bus_free(BSP_LCD_SPI_NUM);
    return ret;
}

/******************************************************************************
 * LCD Helper Functions
 *****************************************************************************/

/**
 * @brief Fill entire LCD screen with a solid color
 *
 * @param color RGB565 color value
 *
 * @note This function must be called after bsp_display_new() and before
 *       esp_lcd_panel_disp_on_off() to ensure the display has valid data
 *       in its frame buffer before turning on.
 */
static void bsp_lcd_set_color(uint16_t color)
{
    uint16_t *buffer = (uint16_t *)heap_caps_malloc(
                           BSP_LCD_H_RES * sizeof(uint16_t), MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    if (NULL == buffer) {
        ESP_LOGE(TAG, "Memory for bitmap is not enough");
        return;
    }

    // Fill buffer with color
    for (size_t i = 0; i < BSP_LCD_H_RES; i++) {
        buffer[i] = color;
    }

    // Draw line by line to fill entire screen
    for (int y = 0; y < BSP_LCD_V_RES; y++) {
        esp_lcd_panel_draw_bitmap(panel_handle, 0, y, BSP_LCD_H_RES, y + 1, buffer);
    }

    free(buffer);
    ESP_LOGI(TAG, "LCD filled with color 0x%04X", color);
}

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
static lv_display_t *bsp_display_lcd_init(const bsp_display_cfg_t *cfg)
{
    assert(cfg != NULL);

    /* Initialize LCD panel using standard BSP API */
    const bsp_display_config_t disp_config = {
        .max_transfer_sz = BSP_LCD_H_RES * BSP_LCD_V_RES * sizeof(uint16_t)
    };
    BSP_ERROR_CHECK_RETURN_NULL(
        bsp_display_new(&disp_config, &panel_handle, &panel_io_handle));

    /* Fill screen with black before turning on display
     * ST7789 requires valid data in frame buffer before disp_on
     * Using black (0x0000) to avoid flash during boot */
    bsp_lcd_set_color(0x0000);

    esp_lcd_panel_disp_on_off(panel_handle, true);

    /* Register LCD display with esp_lvgl_adapter */
    ESP_LOGD(TAG, "Register LCD display with esp_lvgl_adapter (beta v0.1.0)");

    /* For SPI LCD with PSRAM available, use SPI_WITH_PSRAM config
     * Note: LVGL display buffers still use DRAM due to SPI DMA limitations,
     * but camera/image buffers can use PSRAM */
    esp_lv_adapter_display_config_t disp_cfg =
        ESP_LV_ADAPTER_DISPLAY_SPI_WITH_PSRAM_DEFAULT_CONFIG(
            panel_handle, panel_io_handle,
            BSP_LCD_H_RES,          // 320
            BSP_LCD_V_RES,          // 240
            ESP_LV_ADAPTER_ROTATE_0 // SPI interface: rotation handled at LCD
            // driver layer (swap_xy=true)
        );

    /* Override buffer height if specified (0 = use default from macro)
     * Default for SPI_WITH_PSRAM is full screen height (240)
     * We reduce to save DRAM for SPI DMA limitation */
    if (cfg->buffer_height > 0) {
        disp_cfg.profile.buffer_height = cfg->buffer_height;
    }

    /* Force DRAM buffer for SPI DMA compatibility
     * Beta API uses profile.use_psram instead of flags.buff_spiram */
    disp_cfg.profile.use_psram = false; // Must use DRAM for SPI DMA

    /* Configure double buffer if requested
     * Beta API uses profile.require_double_buffer */
    disp_cfg.profile.require_double_buffer = cfg->double_buffer;

    lv_display_t *display = esp_lv_adapter_register_display(&disp_cfg);
    if (display == NULL) {
        ESP_LOGE(TAG, "Failed to register display with esp_lvgl_adapter");
    }

    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);

    return display;
}

__attribute__((weak)) esp_err_t
esp_lcd_touch_enter_sleep(esp_lcd_touch_handle_t tp)
{
    ESP_LOGE(TAG, "Sleep mode not supported!");
    return ESP_FAIL;
}

__attribute__((weak)) esp_err_t
esp_lcd_touch_exit_sleep(esp_lcd_touch_handle_t tp)
{
    ESP_LOGE(TAG, "Sleep mode not supported!");
    return ESP_FAIL;
}

static esp_err_t bsp_touch_enter_sleep(void)
{
    assert(tp);
    return esp_lcd_touch_enter_sleep(tp);
}

static esp_err_t bsp_touch_exit_sleep(void)
{
    assert(tp);
    return esp_lcd_touch_exit_sleep(tp);
}
#endif // (BSP_CONFIG_NO_GRAPHIC_LIB == 0)

esp_err_t bsp_touch_new(const bsp_touch_config_t *config,
                        esp_lcd_touch_handle_t *ret_touch)
{
    /* Initialize I2C */
    BSP_ERROR_CHECK_RETURN_ERR(bsp_i2c_init());

    /* Initialize touch */
    esp_lcd_touch_config_t tp_cfg = {
        /* IMPORTANT: x_max/y_max are BEFORE swap_xy transformation
         * Physical touch panel: 240(x) x 320(y)
         * After swap_xy: 320(x) x 240(y) -> matches LCD */
        .x_max = BSP_LCD_V_RES,      // 240 (before swap)
        .y_max = BSP_LCD_H_RES,      // 320 (before swap)
        .rst_gpio_num = GPIO_NUM_NC, // Shared with LCD reset
        .int_gpio_num = BSP_LCD_TOUCH_INT,
        .levels =
        {
            .reset = 0,
            .interrupt = 0,
        },
        .flags =
        {
            /* Touch coordinates must match LCD rotation/mirror settings
             * LCD: swap_xy=true, mirror_x=true, mirror_y=false */
            .swap_xy = 1,
            .mirror_x = 1,
            .mirror_y = 0,
        },
    };
    esp_lcd_panel_io_handle_t tp_io_handle = NULL;

    /* Fixed FT5x06 touch controller */
    ESP_LOGD(TAG, "Install FT5x06 touch driver");

    esp_lcd_panel_io_i2c_config_t tp_io_config =
        ESP_LCD_TOUCH_IO_I2C_FT5x06_CONFIG();
    tp_io_config.scl_speed_hz =
        CONFIG_BSP_I2C_CLK_SPEED_HZ; // This parameter was introduced together
    // with I2C Driver-NG in IDF v5.2

    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_io_i2c(i2c_handle, &tp_io_config, &tp_io_handle), TAG,
        "New FT5x06 panel IO failed");

    ESP_RETURN_ON_ERROR(
        esp_lcd_touch_new_i2c_ft5x06(tp_io_handle, &tp_cfg, ret_touch), TAG,
        "New FT5x06 failed");

    return ESP_OK;
}

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
static lv_indev_t *bsp_display_indev_init(lv_display_t *disp)
{
    BSP_ERROR_CHECK_RETURN_NULL(bsp_touch_new(NULL, &tp));
    assert(tp);

    /* Register touch input with esp_lvgl_adapter */
    esp_lv_adapter_touch_config_t touch_cfg =
        ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(disp, tp);

    lv_indev_t *touch_indev = esp_lv_adapter_register_touch(&touch_cfg);
    if (touch_indev == NULL) {
        ESP_LOGE(TAG, "Failed to register touch with esp_lvgl_adapter");
    }

    return touch_indev;
}

lv_display_t *bsp_display_start(void)
{
    bsp_display_cfg_t cfg = {
        // Note: Must use internal DRAM (not PSRAM) for SPI DMA compatibility
        .buffer_height = 20, // 20 lines instead of full screen (240)
#if CONFIG_BSP_LCD_DRAW_BUF_DOUBLE
        .double_buffer = 1,
#else
        .double_buffer = 0,
#endif
        .flags = {
            .buff_dma = true,
            .buff_spiram = false, // Must use DRAM for SPI DMA (PSRAM causes "spi
            // transmit failed")
        }
    };
    return bsp_display_start_with_config(&cfg);
}

lv_display_t *bsp_display_start_with_config(const bsp_display_cfg_t *cfg)
{
    assert(cfg != NULL);

    /* Initialize esp_lvgl_adapter */
    esp_lv_adapter_config_t adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    adapter_cfg.stack_in_psram =
        true; // Put LVGL task stack in PSRAM to save DRAM
    BSP_ERROR_CHECK_RETURN_NULL(esp_lv_adapter_init(&adapter_cfg));

    BSP_ERROR_CHECK_RETURN_NULL(bsp_display_brightness_init());

    BSP_NULL_CHECK(disp = bsp_display_lcd_init(cfg), NULL);

    BSP_NULL_CHECK(disp_indev = bsp_display_indev_init(disp), NULL);

    /* Start the esp_lvgl_adapter task */
    BSP_ERROR_CHECK_RETURN_NULL(esp_lv_adapter_start());

    return disp;
}

lv_indev_t *bsp_display_get_input_dev(void)
{
    return disp_indev;
}

esp_lcd_panel_handle_t bsp_display_get_panel(void)
{
    return panel_handle;
}

/**
 * @brief Reinitialize LCD with new rotation configuration
 *
 * WARNING: This function is a simplified implementation that requires UI
 * recreation after successful reinitialization. Complete implementation would
 * be more complex.
 *
 * @param rotation LVGL rotation angle (0/90/180/270)
 * @return esp_err_t
 */
esp_err_t bsp_display_reinit_with_rotation(lv_disp_rotation_t rotation)
{
    ESP_LOGI(TAG, "LCD reinit not fully implemented yet - rotation not applied");
    ESP_LOGW(TAG,
             "SPI interface requires LCD driver-level rotation configuration");
    ESP_LOGW(TAG,
             "Runtime rotation change requires complex display reinitialization");
    return ESP_ERR_NOT_SUPPORTED;
}

void bsp_display_rotate(lv_display_t *disp, lv_disp_rotation_t rotation)
{
    // DEPRECATED: lv_disp_set_rotation does not work correctly for SPI interface
    // SPI interface requires LCD driver-level rotation (swap_xy/mirror)
    ESP_LOGW(TAG, "bsp_display_rotate() deprecated for SPI interface");
    ESP_LOGW(
        TAG,
        "Use bsp_display_reinit_with_rotation() instead (not fully implemented)");
}

bool bsp_display_lock(uint32_t timeout_ms)
{
    return esp_lv_adapter_lock(timeout_ms) == ESP_OK;
}

void bsp_display_unlock(void)
{
    esp_lv_adapter_unlock();
}

esp_err_t bsp_display_enter_sleep(void)
{
    BSP_ERROR_CHECK_RETURN_ERR(bsp_lcd_enter_sleep());
    BSP_ERROR_CHECK_RETURN_ERR(bsp_display_backlight_off());
    BSP_ERROR_CHECK_RETURN_ERR(bsp_touch_enter_sleep());
    return ESP_OK;
}

esp_err_t bsp_display_exit_sleep(void)
{
    BSP_ERROR_CHECK_RETURN_ERR(bsp_lcd_exit_sleep());
    BSP_ERROR_CHECK_RETURN_ERR(bsp_display_backlight_on());
    BSP_ERROR_CHECK_RETURN_ERR(bsp_touch_exit_sleep());
    return ESP_OK;
}
#endif // (BSP_CONFIG_NO_GRAPHIC_LIB == 0)

esp_err_t bsp_iot_button_create(button_handle_t btn_array[], int *btn_cnt,
                                int btn_array_size)
{
    ESP_LOGW(TAG, "Button support not implemented yet for button v3 API");
    if (btn_cnt) {
        *btn_cnt = 0;
    }
    return ESP_ERR_NOT_SUPPORTED;
}

/******************************************************************************
 * PCA9557 IO Expander Implementation
 *****************************************************************************/

esp_err_t bsp_io_expander_init(void)
{
    if (pca9557_initialized) {
        return ESP_OK;
    }

    /* Get I2C bus handle (shared with other I2C devices) */
    i2c_master_bus_handle_t bus_handle = bsp_i2c_get_handle();
    if (bus_handle == NULL) {
        ESP_LOGE(TAG, "Failed to get I2C bus handle");
        return ESP_FAIL;
    }

    /* Create PCA9557 device configuration */
    i2c_device_config_t *dev_cfg =
        PCA9557_I2C_CreateDeviceConfig(BSP_PCA9557_I2C_ADDR);
    if (dev_cfg == NULL) {
        ESP_LOGE(TAG, "PCA9557 CreateDeviceConfig failed");
        return ESP_FAIL;
    }

    /* Add PCA9557 device to I2C bus */
    pca9557_handle = PCA9557_I2C_MasterBusAddDevice(bus_handle, dev_cfg);
    if (pca9557_handle == NULL) {
        ESP_LOGE(TAG, "PCA9557 MasterBusAddDevice failed");
        return ESP_FAIL;
    }

    /* Initialize PCA9557 - set output values BEFORE configuring as outputs
     * This is critical: set OUTPUT_PORT register first, then set
     * CONFIGURATION_PORT This ensures correct values are latched when pins switch
     * from input to output mode */

    /* IMPORTANT: Use library init to set up device handle properly */
    PCA9557_Init(pca9557_handle);

    /* Step 1: Write OUTPUT_PORT (0x01) with desired initial values (0x05 =
     * 0b00000101) bit0 (LCD_CS)    = 1 (HIGH - inactive) bit1 (PA_EN)     = 0
     * (LOW - disabled) bit2 (DVP_PWDN)  = 1 (HIGH - camera powered down) */
    PCA9557_WriteReg(pca9557_handle, PCA9557_REG_OUTPUT, BSP_PCA9557_INITIAL_OUTPUT_STATE);
    ESP_LOGI(TAG,
             "PCA9557 OUTPUT_PORT set to 0x05 (LCD_CS=1, PA_EN=0, DVP_PWDN=1)");

    /* Step 2: Write CONFIGURATION_PORT (0x03) to set pins as outputs (0xf8 =
     * 0b11111000) bit0-2 = 0 (output), bit3-7 = 1 (input - default) */
    PCA9557_WriteReg(pca9557_handle, PCA9557_REG_CONFIG, BSP_PCA9557_PIN_CONFIG);
    ESP_LOGI(TAG, "PCA9557 CONFIGURATION_PORT set to 0xf8 (IO0-2 as outputs)");

    pca9557_initialized = true;
    ESP_LOGI(TAG, "PCA9557 IO Expander initialized successfully");
    return ESP_OK;
}

esp_err_t bsp_io_expander_set_lcd_cs(uint8_t level)
{
    if (!pca9557_initialized) {
        ESP_LOGE(TAG, "PCA9557 not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    /* CRITICAL FIX: PCA9557_WritePin() expects bit mask (0x01, 0x02, 0x04), not
     * bit number (0, 1, 2) Convert bit number to bit mask using (1 << bit_number)
     */
    PCA9557_WritePin(pca9557_handle, (1 << BSP_PCA9557_LCD_CS_BIT),
                     level ? PCA9557_GPIO_VALUE_HIGH : PCA9557_GPIO_VALUE_LOW);
    return ESP_OK;
}

esp_err_t bsp_io_expander_set_pa_en(uint8_t level)
{
    if (!pca9557_initialized) {
        ESP_LOGE(TAG, "PCA9557 not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    /* Convert bit number to bit mask */
    PCA9557_WritePin(pca9557_handle, (1 << BSP_PCA9557_PA_EN_BIT),
                     level ? PCA9557_GPIO_VALUE_HIGH : PCA9557_GPIO_VALUE_LOW);
    return ESP_OK;
}

esp_err_t bsp_io_expander_set_dvp_pwdn(uint8_t level)
{
    if (!pca9557_initialized) {
        ESP_LOGE(TAG, "PCA9557 not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    /* Convert bit number to bit mask */
    PCA9557_WritePin(pca9557_handle, (1 << BSP_PCA9557_DVP_PWDN_BIT),
                     level ? PCA9557_GPIO_VALUE_HIGH : PCA9557_GPIO_VALUE_LOW);
    return ESP_OK;
}

/******************************************************************************
 * QMI8658 IMU Sensor Implementation
 *****************************************************************************/

esp_err_t bsp_imu_init(void)
{
    if (qmi8658_initialized) {
        return ESP_OK;
    }

    esp_err_t ret;
    i2c_master_bus_handle_t i2c_bus_handle = bsp_i2c_get_handle();
    if (i2c_bus_handle == NULL) {
        ESP_LOGE(TAG, "I2C bus not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    /* Initialize QMI8658 device using waveshare component API */
    memset(&qmi8658_dev, 0, sizeof(qmi8658_dev));
    ret = qmi8658_init(&qmi8658_dev, i2c_bus_handle, BSP_QMI8658_I2C_ADDR);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Configure accelerometer: 卤2g range, 250Hz ODR */
    ret = qmi8658_set_accel_range(&qmi8658_dev, QMI8658_ACCEL_RANGE_2G);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 set_accel_range failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = qmi8658_set_accel_odr(&qmi8658_dev, QMI8658_ACCEL_ODR_250HZ);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 set_accel_odr failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Configure gyroscope: 卤512掳/s range, 250Hz ODR */
    ret = qmi8658_set_gyro_range(&qmi8658_dev, QMI8658_GYRO_RANGE_512DPS);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 set_gyro_range failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = qmi8658_set_gyro_odr(&qmi8658_dev, QMI8658_GYRO_ODR_250HZ);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 set_gyro_odr failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Enable accelerometer and gyroscope */
    ret = qmi8658_enable_sensors(&qmi8658_dev,
                                 QMI8658_ENABLE_ACCEL | QMI8658_ENABLE_GYRO);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 enable_sensors failed: %s", esp_err_to_name(ret));
        return ret;
    }

    qmi8658_initialized = true;
    ESP_LOGI(TAG, "QMI8658 IMU Sensor initialized successfully");
    return ESP_OK;
}

esp_err_t bsp_imu_read(bsp_imu_data_t *data)
{
    if (!qmi8658_initialized) {
        ESP_LOGE(TAG, "QMI8658 not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    if (data == NULL) {
        ESP_LOGE(TAG, "Invalid data pointer");
        return ESP_ERR_INVALID_ARG;
    }

    /* Read accelerometer data using waveshare component API */
    esp_err_t ret = qmi8658_read_accel(&qmi8658_dev, &data->acc_x, &data->acc_y,
                                       &data->acc_z);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 read_accel failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Read gyroscope data using waveshare component API */
    ret = qmi8658_read_gyro(&qmi8658_dev, &data->gyro_x, &data->gyro_y,
                            &data->gyro_z);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "QMI8658 read_gyro failed: %s", esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}

/******************************************************************************
 * Camera Implementation
 *****************************************************************************/

#ifdef CONFIG_BSP_CAMERA_SUPPORT
esp_err_t bsp_camera_init(void)
{
    /* Initialize I2C if not already done */
    BSP_ERROR_CHECK_RETURN_ERR(bsp_i2c_init());

    /* Initialize IO Expander for camera power control */
    BSP_ERROR_CHECK_RETURN_ERR(bsp_io_expander_init());

    /* Enable camera power by pulling DVP_PWDN LOW */
    BSP_ERROR_CHECK_RETURN_ERR(bsp_io_expander_set_dvp_pwdn(0));

    /* Wait for camera to stabilize after power-on */
    vTaskDelay(pdMS_TO_TICKS(10));

    /* Configure camera using esp32-camera component */
    camera_config_t camera_config = {
        .pin_pwdn = GPIO_NUM_NC,  // Power controlled by PCA9557
        .pin_reset = GPIO_NUM_NC, // No dedicated reset pin
        .pin_xclk = BSP_CAMERA_XCLK,
        .pin_sccb_sda = GPIO_NUM_NC, // -1: Reuse BSP I2C bus (don't create new)
        .pin_sccb_scl = GPIO_NUM_NC, // -1: Reuse BSP I2C bus (don't create new)
        .pin_d7 = BSP_CAMERA_D7,
        .pin_d6 = BSP_CAMERA_D6,
        .pin_d5 = BSP_CAMERA_D5,
        .pin_d4 = BSP_CAMERA_D4,
        .pin_d3 = BSP_CAMERA_D3,
        .pin_d2 = BSP_CAMERA_D2,
        .pin_d1 = BSP_CAMERA_D1,
        .pin_d0 = BSP_CAMERA_D0,
        .pin_vsync = BSP_CAMERA_VSYNC,
        .pin_href = BSP_CAMERA_HREF,
        .pin_pclk = BSP_CAMERA_PCLK,

        .sccb_i2c_port = BSP_I2C_NUM, // Use BSP's shared I2C bus

        .xclk_freq_hz = 20000000, // 20MHz XCLK
        .ledc_timer = LEDC_TIMER_0,
        .ledc_channel = LEDC_CHANNEL_0,

        .pixel_format = PIXFORMAT_RGB565, // RGB565 for LCD display
        .frame_size = FRAMESIZE_QVGA, // 320x240 resolution (full resolution for
        // canvas display)
        .jpeg_quality = 12, // JPEG quality (0-63, lower is higher quality)
        .fb_count = 2,      // Double buffering
        .fb_location = CAMERA_FB_IN_PSRAM,  // Use PSRAM for frame buffers
        .grab_mode = CAMERA_GRAB_WHEN_EMPTY // Grab frames when buffer is empty
    };

    /* Initialize camera using esp32-camera component */
    esp_err_t ret = esp_camera_init(&camera_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Camera init failed: %s", esp_err_to_name(ret));
        /* Disable camera power on failure */
        bsp_io_expander_set_dvp_pwdn(1);
        return ret;
    }

    ESP_LOGI(TAG, "Camera initialized successfully");
    return ESP_OK;
}
#endif // CONFIG_BSP_CAMERA_SUPPORT

/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ESP BSP: CYBER_AUDIO_BOX
 */

#pragma once

#include "bsp/config.h"
#include "bsp/display.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "driver/sdmmc_host.h"
#include "driver/sdspi_host.h"
#include "esp_codec_dev.h"
#include "esp_vfs_fat.h"
#include "iot_button.h"
#include "pca9557.h"  // IO Expander
#include "qmi8658.h"  // IMU Sensor
#include "sdkconfig.h"

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
#include "esp_lv_adapter.h"
#include "lvgl.h"
#endif  // BSP_CONFIG_NO_GRAPHIC_LIB == 0

#ifdef CONFIG_BSP_CAMERA_SUPPORT
#include "esp_camera.h"
#endif  // CONFIG_BSP_CAMERA_SUPPORT

/**************************************************************************************************
 *  BSP Board Name
 **************************************************************************************************/

/** @defgroup boardname Board Name
 *  @brief BSP Board Name
 *  @{
 */
#define BSP_BOARD_CYBER_AUDIO_BOX
/** @} */  // end of boardname

/**************************************************************************************************
 *  BSP Capabilities
 **************************************************************************************************/

/** @defgroup capabilities Capabilities
 *  @brief BSP Capabilities
 *  @{
 */
#define BSP_CAPS_DISPLAY 1
#define BSP_CAPS_TOUCH 1
#define BSP_CAPS_BUTTONS 1
#define BSP_CAPS_AUDIO 1
#define BSP_CAPS_AUDIO_SPEAKER 1
#define BSP_CAPS_AUDIO_MIC 1
#define BSP_CAPS_SDCARD 1
#define BSP_CAPS_IMU 1
/** @} */  // end of capabilities

/**************************************************************************************************
 *  Cyber Audio Box ESP32-S3 pinout
 **************************************************************************************************/

/** @defgroup g01_i2c I2C
 *  @brief I2C BSP API
 *  @note I2C bus is shared with codec (ES8311, ES7210), IO expander (PCA9557)
 * and IMU (QMI8658)
 *  @{
 */
#define BSP_I2C_SCL (GPIO_NUM_2)
#define BSP_I2C_SDA (GPIO_NUM_1)
/** @} */  // end of i2c

/** @defgroup g03_audio Audio
 *  @brief Audio BSP API
 *  @note Power amplifier is controlled via PCA9557 IO expander
 *  @{
 */
#define BSP_ES7210_I2C_ADDR (0x82)       // Hardware-specific I2C address for ES7210
#define BSP_I2S_SCLK (GPIO_NUM_14)
#define BSP_I2S_MCLK (GPIO_NUM_38)
#define BSP_I2S_LCLK (GPIO_NUM_13)
#define BSP_I2S_DOUT (GPIO_NUM_45)      // To Codec ES8311
#define BSP_I2S_DSIN (GPIO_NUM_12)      // From ADC ES7210 (4-channel)
#define BSP_POWER_AMP_IO (GPIO_NUM_NC)  // Controlled by PCA9557
#define BSP_MUTE_STATUS (GPIO_NUM_NC)
/** @} */  // end of audio

/** @defgroup g04_display Display and Touch
 *  @brief Display BSP API
 *  @note LCD: ST7789 320x240 SPI interface, Touch: FT5x06 I2C interface
 *  @note LCD CS is controlled via PCA9557 IO expander
 *  @{
 */
#define BSP_LCD_DATA0 (GPIO_NUM_40)  // SPI MOSI
#define BSP_LCD_PCLK (GPIO_NUM_41)   // SPI CLK
#define BSP_LCD_CS (GPIO_NUM_NC)     // Controlled by PCA9557
#define BSP_LCD_DC (GPIO_NUM_39)
#define BSP_LCD_RST (GPIO_NUM_NC)

#define BSP_LCD_BACKLIGHT (GPIO_NUM_42)
#define BSP_LCD_TOUCH_INT (GPIO_NUM_NC)
/** @} */  // end of display

/** @defgroup g02_storage SD Card and SPIFFS
 *  @brief SPIFFS and SD card BSP API
 *  @{
 */
/* uSD card - 1-bit SDMMC mode */
#define BSP_SD_D0 (GPIO_NUM_21)
#define BSP_SD_D1 (GPIO_NUM_NC)
#define BSP_SD_D2 (GPIO_NUM_NC)
#define BSP_SD_D3 (GPIO_NUM_NC)
#define BSP_SD_CMD (GPIO_NUM_48)
#define BSP_SD_CLK (GPIO_NUM_47)
#define BSP_SD_DET (GPIO_NUM_NC)
#define BSP_SD_POWER (GPIO_NUM_NC)

/* uSD card SPI (not used) */
#define BSP_SD_SPI_MISO (GPIO_NUM_21)
#define BSP_SD_SPI_CS (GPIO_NUM_NC)
#define BSP_SD_SPI_MOSI (GPIO_NUM_48)
#define BSP_SD_SPI_CLK (GPIO_NUM_47)
/** @} */  // end of storage

/** @defgroup g06_io_expander PCA9557 IO Expander
 *  @brief PCA9557 IO Expander BSP API
 *  @note PCA9557 controls LCD CS, Power Amplifier Enable, and Camera Power
 *  @{
 */
#define BSP_PCA9557_I2C_ADDR (0x19)

/* PCA9557 GPIO bit definitions */
#define BSP_PCA9557_LCD_CS_BIT    (0)  // Bit 0: LCD CS control
#define BSP_PCA9557_PA_EN_BIT     (1)  // Bit 1: Power Amplifier Enable
#define BSP_PCA9557_DVP_PWDN_BIT  (2)  // Bit 2: Camera Power Down

/**
 * @brief Initialize PCA9557 IO Expander
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_io_expander_init(void);

/**
 * @brief Set LCD CS pin level
 *
 * @param level 0 for low, 1 for high
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_io_expander_set_lcd_cs(uint8_t level);

/**
 * @brief Set Power Amplifier enable pin level
 *
 * @param level 0 for disabled, 1 for enabled
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_io_expander_set_pa_en(uint8_t level);

/**
 * @brief Set Camera power down pin level
 *
 * @param level 0 for powered on, 1 for powered down
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_io_expander_set_dvp_pwdn(uint8_t level);
/** @} */  // end of io_expander

/** @defgroup g07_imu QMI8658 IMU Sensor
 *  @brief QMI8658 6-axis IMU Sensor BSP API
 *  @note Includes 3-axis accelerometer and 3-axis gyroscope
 *  @{
 */
#define BSP_QMI8658_I2C_ADDR (0x6A)

/**
 * @brief IMU data structure
 */
typedef struct {
    float acc_x;   /*!< Accelerometer X-axis (g) */
    float acc_y;   /*!< Accelerometer Y-axis (g) */
    float acc_z;   /*!< Accelerometer Z-axis (g) */
    float gyro_x;  /*!< Gyroscope X-axis (dps) */
    float gyro_y;  /*!< Gyroscope Y-axis (dps) */
    float gyro_z;  /*!< Gyroscope Z-axis (dps) */
} bsp_imu_data_t;

/**
 * @brief Initialize QMI8658 IMU sensor
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_imu_init(void);

/**
 * @brief Read IMU data (accelerometer and gyroscope)
 *
 * @param[out] data Pointer to IMU data structure
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_imu_read(bsp_imu_data_t* data);
/** @} */  // end of imu

#ifdef CONFIG_BSP_WIFI_SUPPORT
/** @defgroup g09_wifi WiFi
 *  @brief WiFi BSP API (Station mode)
 *  @{
 */

/**
 * @brief WiFi连接事件回调函数类型
 *
 * @param event WiFi事件类型
 * @param data 事件数据（可选）
 */
typedef void (*bsp_wifi_event_cb_t)(uint32_t event, void* data);

/**
 * @brief WiFi配置结构
 */
typedef struct {
    char ssid[32];                    /*!< WiFi SSID */
    char password[64];                /*!< WiFi密码 */
    bsp_wifi_event_cb_t event_cb;     /*!< 事件回调函数（可选） */
} bsp_wifi_config_t;

/**
 * @brief WiFi扫描结果结构
 */
typedef struct {
    char ssid[33];       /*!< SSID */
    int8_t rssi;         /*!< 信号强度 (dBm) */
    uint8_t channel;     /*!< 信道 */
    uint8_t authmode;    /*!< 加密模式 */
} bsp_wifi_ap_record_t;

/**
 * @brief 初始化WiFi驱动（Station模式）
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_wifi_init(void);

/**
 * @brief 连接到WiFi接入点
 *
 * @param config WiFi配置（SSID和密码）
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on connection error
 */
esp_err_t bsp_wifi_connect(const bsp_wifi_config_t* config);

/**
 * @brief 断开WiFi连接
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_wifi_disconnect(void);

/**
 * @brief 扫描周围WiFi接入点
 *
 * @param[out] ap_records 扫描结果数组
 * @param[in,out] ap_count 输入：数组大小；输出：实际扫描到的AP数量
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on scan error
 */
esp_err_t bsp_wifi_scan(bsp_wifi_ap_record_t* ap_records, uint16_t* ap_count);

/**
 * @brief 获取WiFi连接状态
 *
 * @return true if connected, false otherwise
 */
bool bsp_wifi_is_connected(void);

/**
 * @brief 获取分配的IP地址
 *
 * @param[out] ip_str IP地址字符串（格式："192.168.1.100"）
 * @param[in] max_len 缓冲区大小（建议16字节）
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL if not connected
 */
esp_err_t bsp_wifi_get_ip(char* ip_str, size_t max_len);

/**
 * @brief 反初始化WiFi驱动
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_wifi_deinit(void);

/** @} */  // end of wifi
#endif  // CONFIG_BSP_WIFI_SUPPORT

#ifdef CONFIG_BSP_BLE_SUPPORT
/** @defgroup g10_bluetooth Bluetooth
 *  @brief BLE BSP API (GATT Server mode)
 *  @{
 */

/**
 * @brief BLE扫描结果结构
 */
typedef struct {
    uint8_t address[6];    /*!< MAC地址 */
    char name[32];         /*!< 设备名称 */
    int8_t rssi;           /*!< 信号强度 (dBm) */
} bsp_ble_device_t;

/**
 * @brief BLE事件回调函数类型
 *
 * @param event BLE事件类型
 * @param data 事件数据
 */
typedef void (*bsp_ble_event_cb_t)(uint32_t event, void* data);

/**
 * @brief 初始化BLE（GATT服务器模式）
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_ble_init(void);

/**
 * @brief 启动BLE广播
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_ble_start_advertising(void);

/**
 * @brief 停止BLE广播
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_ble_stop_advertising(void);

/**
 * @brief 扫描周围BLE设备
 *
 * @param[out] devices 扫描结果数组
 * @param[in,out] device_count 输入：数组大小；输出：扫描到的设备数量
 * @param[in] scan_duration_sec 扫描持续时间（秒）
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on scan error
 */
esp_err_t bsp_ble_scan(bsp_ble_device_t* devices, uint16_t* device_count, uint8_t scan_duration_sec);

/**
 * @brief 获取BLE MAC地址
 *
 * @param[out] mac 6字节MAC地址数组
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_ble_get_mac(uint8_t* mac);

/**
 * @brief 反初始化BLE
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_ble_deinit(void);

/** @} */  // end of bluetooth
#endif  // CONFIG_BSP_BLE_SUPPORT

#ifdef CONFIG_BSP_CAMERA_SUPPORT
/** @defgroup g08_camera Camera
 *  @brief Camera BSP API
 *  @note Camera power is controlled via PCA9557 IO expander
 *  @{
 */
#define BSP_CAMERA_XCLK    (GPIO_NUM_5)
#define BSP_CAMERA_PCLK    (GPIO_NUM_7)
#define BSP_CAMERA_VSYNC   (GPIO_NUM_3)
#define BSP_CAMERA_HREF    (GPIO_NUM_46)
#define BSP_CAMERA_D0      (GPIO_NUM_16)
#define BSP_CAMERA_D1      (GPIO_NUM_18)
#define BSP_CAMERA_D2      (GPIO_NUM_8)
#define BSP_CAMERA_D3      (GPIO_NUM_17)
#define BSP_CAMERA_D4      (GPIO_NUM_15)
#define BSP_CAMERA_D5      (GPIO_NUM_6)
#define BSP_CAMERA_D6      (GPIO_NUM_4)
#define BSP_CAMERA_D7      (GPIO_NUM_9)

/**
 * @brief Initialize camera
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_FAIL on error
 */
esp_err_t bsp_camera_init(void);
/** @} */  // end of camera
#endif  // CONFIG_BSP_CAMERA_SUPPORT

/** \addtogroup g05_buttons
 *  @brief BSP Buttons
 *  @note This board has no physical buttons (touchscreen only)
 *  @{
 */
typedef enum {
    BSP_BUTTON_MAIN = 0,  // Touchscreen button
    BSP_BUTTON_NUM = 1
} bsp_button_t;
/** @} */  // end of buttons

#ifdef __cplusplus
extern "C" {
#endif

/** \addtogroup g03_audio
 *  @{
 */

/**************************************************************************************************
 *
 * I2S audio interface
 *
 * There are two devices connected to the I2S peripheral:
 *  - Codec ES8311 for output (playback) path
 *  - ADC ES7210 for input (recording) path
 *
 * For speaker initialization use bsp_audio_codec_speaker_init() which is inside
 * initialize I2S with bsp_audio_init(). For microphone initialization use
 * bsp_audio_codec_microphone_init() which is inside initialize I2S with
 * bsp_audio_init(). After speaker or microphone initialization, use functions
 * from esp_codec_dev for play/record audio. Example audio play:
 * \code{.c}
 * esp_codec_dev_set_out_vol(spk_codec_dev, DEFAULT_VOLUME);
 * esp_codec_dev_open(spk_codec_dev, &fs);
 * esp_codec_dev_write(spk_codec_dev, wav_bytes, bytes_read_from_spiffs);
 * esp_codec_dev_close(spk_codec_dev);
 * \endcode
 **************************************************************************************************/

/**
 * @brief Init audio
 *
 * @note There is no deinit audio function. Users can free audio resources by
 * calling i2s_del_channel()
 * @param[in]  i2s_config I2S configuration. Pass NULL to use default values
 * (Mono, duplex, 16bit, 22050 Hz)
 * @return
 *      - ESP_OK                On success
 *      - ESP_ERR_NOT_SUPPORTED The communication mode is not supported on the
 * current chip
 *      - ESP_ERR_INVALID_ARG   NULL pointer or invalid configuration
 *      - ESP_ERR_NOT_FOUND     No available I2S channel found
 *      - ESP_ERR_NO_MEM        No memory for storing the channel information
 *      - ESP_ERR_INVALID_STATE This channel has not initialized or already
 * started
 */
esp_err_t bsp_audio_init(const i2s_std_config_t* i2s_config);

/**
 * @brief Get codec I2S interface (initialized in bsp_audio_init)
 *
 * @return
 *      - Pointer to codec I2S interface handle or NULL when error occurred
 */
const audio_codec_data_if_t* bsp_audio_get_codec_itf(void);

/**
 * @brief Initialize speaker codec device
 *
 * @return Pointer to codec device handle or NULL when error occurred
 */
esp_codec_dev_handle_t bsp_audio_codec_speaker_init(void);

/**
 * @brief Initialize microphone codec device
 *
 * @return Pointer to codec device handle or NULL when error occurred
 */
esp_codec_dev_handle_t bsp_audio_codec_microphone_init(void);

/** @} */  // end of audio

/** \addtogroup g01_i2c
 *  @{
 */

/**************************************************************************************************
 *
 * I2C interface
 *
 * There are multiple devices connected to I2C peripheral:
 *  - Codec ES8311 (configuration only)
 *  - ADC ES7210 (configuration only)
 *  - Encryption chip ATECC608A (NOT populated on most boards)
 *  - LCD Touch controller
 *  - Inertial Measurement Unit ICM-42607-P
 **************************************************************************************************/
#define BSP_I2C_NUM CONFIG_BSP_I2C_NUM

/**
 * @brief Init I2C driver
 *
 * @return
 *      - ESP_OK                On success
 *      - ESP_ERR_INVALID_ARG   I2C parameter error
 *      - ESP_FAIL              I2C driver installation error
 *
 */
esp_err_t bsp_i2c_init(void);

/**
 * @brief Deinit I2C driver and free its resources
 *
 * @return
 *      - ESP_OK                On success
 *      - ESP_ERR_INVALID_ARG   I2C parameter error
 *
 */
esp_err_t bsp_i2c_deinit(void);

/**
 * @brief Get I2C driver handle
 *
 * @return
 *      - I2C handle
 */
i2c_master_bus_handle_t bsp_i2c_get_handle(void);

/**
 * @brief Initialize board peripherals in correct order
 *
 * This function initializes I2C bus, IO Expander, and IMU sensor in the
 * correct dependency order. This is the recommended one-call initialization
 * for basic board functionality.
 *
 * After calling this function, you can safely call:
 * - bsp_display_start() for LCD and touch
 * - bsp_audio_codec_speaker_init() for audio output
 * - bsp_audio_codec_microphone_init() for audio input
 * - bsp_sdcard_mount() for SD card access
 *
 * @note IMU initialization failure will not cause this function to fail,
 *       as the IMU is optional for basic board operation.
 *
 * @return
 *      - ESP_OK                On success
 *      - ESP_ERR_INVALID_ARG   I2C parameter error
 *      - ESP_FAIL              I2C or IO Expander initialization failed
 */
esp_err_t bsp_board_init(void);

/** @} */  // end of i2c

/** \addtogroup g02_storage
 *  @{
 */

/**************************************************************************************************
 *
 * SPIFFS
 *
 * After mounting the SPIFFS, it can be accessed with stdio functions ie.:
 * \code{.c}
 * FILE* f = fopen(BSP_SPIFFS_MOUNT_POINT"/hello.txt", "w");
 * fprintf(f, "Hello World!\n");
 * fclose(f);
 * \endcode
 **************************************************************************************************/
#define BSP_SPIFFS_MOUNT_POINT CONFIG_BSP_SPIFFS_MOUNT_POINT

/**
 * @brief Mount SPIFFS to virtual file system
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_INVALID_STATE if esp_vfs_spiffs_register was already called
 *      - ESP_ERR_NO_MEM if memory can not be allocated
 *      - ESP_FAIL if partition can not be mounted
 *      - other error codes
 */
esp_err_t bsp_spiffs_mount(void);

/**
 * @brief Unmount SPIFFS from virtual file system
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_NOT_FOUND if the partition table does not contain SPIFFS
 * partition with given label
 *      - ESP_ERR_INVALID_STATE if esp_vfs_spiffs_unregister was already called
 *      - ESP_ERR_NO_MEM if memory can not be allocated
 *      - ESP_FAIL if partition can not be mounted
 *      - other error codes
 */
esp_err_t bsp_spiffs_unmount(void);

/**************************************************************************************************
 *
 * SD card
 *
 * After mounting the SD card, it can be accessed with stdio functions ie.:
 * \code{.c}
 * FILE* f = fopen(BSP_SD_MOUNT_POINT"/hello.txt", "w");
 * fprintf(f, "Hello %s!\n", bsp_sdcard->cid.name);
 * fclose(f);
 * \endcode
 *
 * @attention IO2 is also routed to RGB LED and push button
 **************************************************************************************************/
#define BSP_SD_MOUNT_POINT CONFIG_BSP_SD_MOUNT_POINT
#define BSP_SDSPI_HOST (SPI2_HOST)

/**
 * @brief BSP SD card configuration structure
 */
typedef struct {
    const esp_vfs_fat_sdmmc_mount_config_t* mount;
    sdmmc_host_t* host;
    union {
        const sdmmc_slot_config_t* sdmmc;
        const sdspi_device_config_t* sdspi;
    } slot;
} bsp_sdcard_cfg_t;

/**
 * @brief Mount microSD card to virtual file system
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_INVALID_STATE if esp_vfs_fat_sdmmc_mount was already called
 *      - ESP_ERR_NO_MEM if memory can not be allocated
 *      - ESP_FAIL if partition can not be mounted
 *      - other error codes from SDMMC or SPI drivers, SDMMC protocol, or FATFS
 * drivers
 */
esp_err_t bsp_sdcard_mount(void);

/**
 * @brief Unmount micorSD card from virtual file system
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_NOT_FOUND if the partition table does not contain FATFS
 * partition with given label
 *      - ESP_ERR_INVALID_STATE if esp_vfs_fat_spiflash_mount was already called
 *      - ESP_ERR_NO_MEM if memory can not be allocated
 *      - ESP_FAIL if partition can not be mounted
 *      - other error codes from wear levelling library, SPI flash driver, or
 * FATFS drivers
 */
esp_err_t bsp_sdcard_unmount(void);

/**
 * @brief Get SD card handle
 *
 * @return SD card handle
 */
sdmmc_card_t* bsp_sdcard_get_handle(void);

/**
 * @brief Get SD card MMC host config
 *
 * @param slot SD card slot
 * @param config Structure which will be filled
 */
void bsp_sdcard_get_sdmmc_host(const int slot, sdmmc_host_t* config);

/**
 * @brief Get SD card SPI host config
 *
 * @param slot SD card slot
 * @param config Structure which will be filled
 */
void bsp_sdcard_get_sdspi_host(const int slot, sdmmc_host_t* config);

/**
 * @brief Get SD card MMC slot config
 *
 * @param slot SD card slot
 * @param config Structure which will be filled
 */
void bsp_sdcard_sdmmc_get_slot(const int slot, sdmmc_slot_config_t* config);

/**
 * @brief Get SD card SPI slot config
 *
 * @param spi_host SPI host ID
 * @param config Structure which will be filled
 */
void bsp_sdcard_sdspi_get_slot(const spi_host_device_t spi_host,
                               sdspi_device_config_t* config);

/**
 * @brief Mount microSD card to virtual file system (MMC mode)
 *
 * @param cfg SD card configuration
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_INVALID_STATE if esp_vfs_fat_sdmmc_mount was already called
 *      - ESP_ERR_NO_MEM if memory cannot be allocated
 *      - ESP_FAIL if partition cannot be mounted
 *      - other error codes from SDMMC or SPI drivers, SDMMC protocol, or FATFS
 * drivers
 */
esp_err_t bsp_sdcard_sdmmc_mount(bsp_sdcard_cfg_t* cfg);

/**
 * @brief Mount microSD card to virtual file system (SPI mode)
 *
 * @param cfg SD card configuration
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_INVALID_STATE if esp_vfs_fat_sdmmc_mount was already called
 *      - ESP_ERR_NO_MEM if memory cannot be allocated
 *      - ESP_FAIL if partition cannot be mounted
 *      - other error codes from SDMMC or SPI drivers, SDMMC protocol, or FATFS
 * drivers
 */
esp_err_t bsp_sdcard_sdspi_mount(bsp_sdcard_cfg_t* cfg);

/** @} */  // end of storage

/** \addtogroup g04_display
 *  @{
 */

/**************************************************************************************************
 *
 * LCD interface
 *
 * ESP-BOX is shipped with 2.4inch ST7789 display controller.
 * It features 16-bit colors, 320x240 resolution and capacitive touch
 * controller.
 *
 * LVGL is used as graphics library. LVGL is NOT thread safe, therefore the user
 * must take LVGL mutex by calling bsp_display_lock() before calling and LVGL
 * API (lv_...) and then give the mutex with bsp_display_unlock().
 *
 * Display's backlight must be enabled explicitly by calling
 * bsp_display_backlight_on()
 **************************************************************************************************/
#define BSP_LCD_PIXEL_CLOCK_HZ (40 * 1000 * 1000)
#define BSP_LCD_SPI_NUM (SPI3_HOST)

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)

/**
 * @brief BSP display configuration structure
 * @note Simplified for esp_lvgl_adapter - most config is in adapter defaults
 */
typedef struct {
    uint32_t buffer_height; /*!< Height of buffer in lines (0 = use full screen height) */
    bool double_buffer;     /*!< True, if should be allocated two buffers */
    struct {
        unsigned int buff_dma : 1;    /*!< Allocated LVGL buffer will be DMA capable */
        unsigned int buff_spiram : 1; /*!< Allocated LVGL buffer will be in PSRAM */
    } flags;
} bsp_display_cfg_t;

/**
 * @brief Initialize display
 *
 * This function initializes SPI, display controller and starts LVGL handling
 * task. LCD backlight must be enabled separately by calling
 * bsp_display_brightness_set()
 *
 * @return Pointer to LVGL display or NULL when error occurred
 */
lv_display_t* bsp_display_start(void);

/**
 * @brief Initialize display
 *
 * This function initializes SPI, display controller and starts LVGL handling
 * task. LCD backlight must be enabled separately by calling
 * bsp_display_brightness_set()
 *
 * @param cfg display configuration
 *
 * @return Pointer to LVGL display or NULL when error occurred
 */
lv_display_t* bsp_display_start_with_config(const bsp_display_cfg_t* cfg);

/**
 * @brief Get pointer to input device (touch, buttons, ...)
 *
 * @note The LVGL input device is initialized in bsp_display_start() function.
 *
 * @return Pointer to LVGL input device or NULL when not initialized
 */
lv_indev_t* bsp_display_get_input_dev(void);

/**
 * @brief Get pointer to LCD panel handle
 *
 * @note For direct LCD operations like esp_lcd_panel_draw_bitmap()
 *
 * @return Pointer to LCD panel handle or NULL when not initialized
 */
esp_lcd_panel_handle_t bsp_display_get_panel(void);

/**
 * @brief Take LVGL mutex
 *
 * @param timeout_ms Timeout in [ms]. 0 will block indefinitely.
 * @return true  Mutex was taken
 * @return false Mutex was NOT taken
 */
bool bsp_display_lock(uint32_t timeout_ms);

/**
 * @brief Give LVGL mutex
 *
 */
void bsp_display_unlock(void);

/**
 * @brief Set display enter sleep mode
 *
 * All the display (LCD, backlight, touch) will enter sleep mode.
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_NOT_SUPPORTED if this function is not supported by the panel
 */
esp_err_t bsp_display_enter_sleep(void);

/**
 * @brief Set display exit sleep mode
 *
 * All the display (LCD, backlight, touch) will exit sleep mode.
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_NOT_SUPPORTED if this function is not supported by the panel
 */
esp_err_t bsp_display_exit_sleep(void);

/**
 * @brief Rotate screen (DEPRECATED for SPI interface)
 *
 * Display must be already initialized by calling bsp_display_start()
 *
 * WARNING: This function does not work correctly for SPI interface.
 * SPI requires LCD driver-level rotation configuration.
 *
 * @param[in] disp Pointer to LVGL display
 * @param[in] rotation Angle of the display rotation
 */
void bsp_display_rotate(lv_display_t* disp, lv_disp_rotation_t rotation);

/**
 * @brief Reinitialize LCD with new rotation configuration
 *
 * WARNING: Not fully implemented. Requires complex display reinitialization.
 *
 * @param[in] rotation LVGL rotation angle (0/90/180/270)
 * @return
 *      - ESP_OK: Success
 *      - ESP_ERR_NOT_SUPPORTED: Not yet implemented
 */
esp_err_t bsp_display_reinit_with_rotation(lv_disp_rotation_t rotation);
#endif  // BSP_CONFIG_NO_GRAPHIC_LIB == 0

/** @} */  // end of display

/** \addtogroup g05_buttons
 *  @{
 */

/**************************************************************************************************
 *
 * Button
 *
 * There are three buttons on ESP-BOX:
 *  - Reset:  Not programmable
 *  - Config: Controls boot mode during reset. Can be programmed after
 * application starts
 *  - Mute:   This button is wired to Logic Gates and its result is mapped to
 * GPIO_NUM_1
 **************************************************************************************************/

/**
 * @brief Initialize all buttons
 *
 * Returned button handlers must be used with espressif/button component API
 *
 * @note For LCD panel button which is defined as BSP_BUTTON_MAIN,
 * bsp_display_start should be called before call this function.
 *
 * @param[out] btn_array      Output button array
 * @param[out] btn_cnt        Number of button handlers saved to btn_array, can
 * be NULL
 * @param[in]  btn_array_size Size of output button array. Must be at least
 * BSP_BUTTON_NUM
 * @return
 *     - ESP_OK               All buttons initialized
 *     - ESP_ERR_INVALID_ARG  btn_array is too small or NULL
 *     - ESP_FAIL             Underlying iot_button_create failed
 */
esp_err_t bsp_iot_button_create(button_handle_t btn_array[], int* btn_cnt,
                                int btn_array_size);

/** @} */  // end of buttons

#ifdef __cplusplus
}
#endif

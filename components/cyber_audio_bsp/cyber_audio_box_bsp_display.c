#include "bsp_priv.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_touch_ft5x06.h"
#include "esp_lv_adapter_display.h"

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
#include "bsp/display.h"
#include "bsp/touch.h"
#include "lvgl.h"
#endif

static const char* TAG = "BSP_DISPLAY";

static esp_lcd_touch_handle_t tp = NULL;

#if (BSP_CONFIG_NO_GRAPHIC_LIB == 0)
static lv_display_t* disp = NULL;
static lv_indev_t* disp_indev = NULL;
static esp_lcd_panel_handle_t panel_handle = NULL;
static esp_lcd_panel_io_handle_t panel_io_handle = NULL;
#endif

esp_err_t bsp_display_new(const bsp_display_config_t* config,
                          esp_lcd_panel_handle_t* ret_panel,
                          esp_lcd_panel_io_handle_t* ret_io)
{
    if (config == NULL || ret_panel == NULL || ret_io == NULL) {
        return ESP_FAIL;
    }
    ESP_RETURN_ON_ERROR(bsp_display_backlight_off(), TAG,
                        "Turn off display backlight fail");
    spi_bus_config_t buscfg = {
        .sclk_io_num = BSP_LCD_CLK,
        .mosi_io_num = BSP_LCD_MOSI,
        .max_transfer_sz = config->max_transfer_sz,
    };
    ESP_RETURN_ON_ERROR(
        spi_bus_initialize(BSP_LCD_SPI_NUM, &buscfg, SPI_DMA_CH_AUTO), TAG,
        "LCD SPI bus initial fail");

    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = BSP_LCD_DC,
        .cs_gpio_num = GPIO_NUM_NC,
        .pclk_hz = BSP_LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    // Attach the LCD to the SPI bus
    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_io_spi(BSP_LCD_SPI_NUM, &io_config, &panel_io_handle),
        TAG, "Bind LCD to SPI fail");

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BSP_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_LOGI(TAG, "Install ST7789 panel driver");
    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_st7789(panel_io_handle, &panel_config, &panel_handle),
        TAG, "ST7789 panel create failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel_handle), TAG,
                        "Panel reset failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel_handle), TAG,
                        "Panel init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_swap_xy(panel_handle, true), TAG,
                        "Panel swap XY failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(panel_handle, true, false), TAG,
                        "Panel mirror failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel_handle, true), TAG,
                        "Panel display on failed");

    *ret_panel = panel_handle;
    *ret_io = panel_io_handle;

    return ESP_OK;
}

esp_err_t bsp_display_brightness_init(void)
{
    static bool backlight_initialized = false;
    if (backlight_initialized) {
        return ESP_OK;
    }

    const ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&ledc_timer), TAG,
                        "Backlight timer config failed");

    const ledc_channel_config_t ledc_channel = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .gpio_num = BSP_LCD_BACKLIGHT,
        .duty = 0,
        .hpoint = 0,
        .flags.output_invert = true,  // Backlight is active low
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&ledc_channel), TAG,
                        "Backlight channel config failed");

    backlight_initialized = true;
    return ESP_OK;
}

esp_err_t bsp_display_brightness_set(uint16_t brightness_percent)
{
    if (brightness_percent > 100) {
        brightness_percent = 100;
    }
    // 10-bit resolution: 100% = 1023
    uint32_t duty = (1023 * brightness_percent) / 100;
    ESP_RETURN_ON_ERROR(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty),
                        TAG, "Set backlight duty failed");
    ESP_RETURN_ON_ERROR(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0),
                        TAG, "Update backlight duty failed");
    return ESP_OK;
}

esp_err_t bsp_display_backlight_on(void)
{
    return bsp_display_brightness_set(100);
}

esp_err_t bsp_display_backlight_off(void)
{
    return bsp_display_brightness_set(0);
}

esp_err_t bsp_touch_new(const bsp_touch_config_t* config,
                        esp_lcd_touch_handle_t* ret_touch)
{
    esp_lcd_panel_io_handle_t tp_io_handle = NULL;
    const esp_lcd_panel_io_i2c_config_t tp_io_config =
        ESP_LCD_TOUCH_IO_I2C_FT5x06_CONFIG();

    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(bsp_i2c_get_handle(),
                                                 &tp_io_config, &tp_io_handle),
                        TAG, "Touch panel IO create failed");

    const esp_lcd_touch_config_t tp_cfg = {
        .x_max = BSP_LCD_H_RES,
        .y_max = BSP_LCD_V_RES,
        .rst_gpio_num = GPIO_NUM_NC,
        .int_gpio_num = BSP_LCD_TOUCH_INT,
    };
    ESP_RETURN_ON_ERROR(
        esp_lcd_touch_new_i2c_ft5x06(tp_io_handle, &tp_cfg, ret_touch), TAG,
        "FT5x06 touch create failed");

    return ESP_OK;
}

lv_display_t* bsp_display_start(void)
{
    bsp_display_cfg_t cfg = {
        .buffer_height = 20,
        .double_buffer = false,
        .flags = {.buff_dma = true, .buff_spiram = false},
    };
    return bsp_display_start_with_config(&cfg);
}

lv_display_t* bsp_display_start_with_config(const bsp_display_cfg_t* cfg)
{
    /* 1. Init LVGL adapter*/
    esp_lv_adapter_config_t adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    adapter_cfg.stack_in_psram = true;
    BSP_ERROR_CHECK_RETURN_NULL(esp_lv_adapter_init(&adapter_cfg));

    /* 2. Init backlight */
    BSP_ERROR_CHECK_RETURN_NULL(bsp_display_brightness_init());

    /* 3. Create LCD panel */
    const bsp_display_config_t bsp_disp_cfg = {
        .max_transfer_sz = BSP_LCD_H_RES * BSP_LCD_V_RES * sizeof(uint16_t)
    };
    BSP_ERROR_CHECK_RETURN_NULL(
        bsp_display_new(&bsp_disp_cfg, &panel_handle, &panel_io_handle));

    /* 4. Register display with LVGL adapter */
    esp_lv_adapter_display_config_t lv_adapter_disp_cfg = {
        ESP_LV_ADAPTER_DISPLAY_SPI_WITH_PSRAM_DEFAULT_CONFIG(
            panel_handle, panel_io_handle, BSP_LCD_H_RES, BSP_LCD_V_RES,
            ESP_LV_ADAPTER_ROTATE_0)
    };
    lv_adapter_disp_cfg.profile.buffer_height =
        cfg->buffer_height > 0 ? cfg->buffer_height : 20;
    lv_adapter_disp_cfg.profile.use_psram = false;  // SPI DMA needs DRAM
    lv_adapter_disp_cfg.profile.require_double_buffer = cfg->double_buffer;

    disp = esp_lv_adapter_register_display(&lv_adapter_disp_cfg);
    BSP_NULL_CHECK(disp, NULL);

    /* 5. Create touch and register with LVGL adapter */
    BSP_ERROR_CHECK_RETURN_NULL(bsp_touch_new(NULL, &tp));
    esp_lv_adapter_touch_config_t touch_cfg =
        ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(disp, tp);
    disp_indev = esp_lv_adapter_register_touch(&touch_cfg);

    /* 6. Start LVGL task */
    BSP_ERROR_CHECK_RETURN_NULL(esp_lv_adapter_start());

    /* 7. Turn on backlight */
    bsp_display_backlight_on();

    return disp;
}

lv_indev_t* bsp_display_get_input_dev(void)
{
    return disp_indev;
}

esp_lcd_panel_handle_t bsp_display_get_panel(void)
{
    return panel_handle;
}

bool bsp_display_lock(uint32_t timeout_ms)
{
    return esp_lv_adapter_lock(timeout_ms);
}

void bsp_display_unlock(void)
{
    return esp_lv_adapter_unlock();
}

esp_err_t bsp_display_enter_sleep(void)
{
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel_handle, false), TAG,
                        "Display off failed");
    ESP_RETURN_ON_ERROR(bsp_display_backlight_off(), TAG, "Backlight off failed");
    return ESP_OK;
}

esp_err_t bsp_display_exit_sleep(void)
{
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel_handle, true), TAG,
                        "Display on failed");
    ESP_RETURN_ON_ERROR(bsp_display_backlight_on(), TAG, "Backlight on failed");
    return ESP_OK;
}

void bsp_display_rotate(lv_display_t* disp, lv_disp_rotation_t rotation)
{
    switch (rotation) {
    case LV_DISP_ROTATION_0:  // Portrait
        esp_lcd_panel_swap_xy(panel_handle, false);
        esp_lcd_panel_mirror(panel_handle, false, false);
        lv_display_set_resolution(disp, BSP_LCD_V_RES, BSP_LCD_H_RES);  // 240x320
        break;
    case LV_DISP_ROTATION_90:  // Landscape
        esp_lcd_panel_swap_xy(panel_handle, true);
        esp_lcd_panel_mirror(panel_handle, true, false);
        lv_display_set_resolution(disp, BSP_LCD_H_RES, BSP_LCD_V_RES);  // 320x240
        break;
    case LV_DISP_ROTATION_180:
        esp_lcd_panel_swap_xy(panel_handle, false);
        esp_lcd_panel_mirror(panel_handle, true, true);
        lv_display_set_resolution(disp, BSP_LCD_V_RES, BSP_LCD_H_RES);
        break;
    case LV_DISP_ROTATION_270:
        esp_lcd_panel_swap_xy(panel_handle, true);
        esp_lcd_panel_mirror(panel_handle, false, true);
        lv_display_set_resolution(disp, BSP_LCD_H_RES, BSP_LCD_V_RES);
        break;
    }
}

esp_err_t bsp_display_reinit_with_rotation(lv_disp_rotation_t rotation)
{
    ESP_LOGW(TAG, "Use bsp_display_rotate() instead");
    return ESP_ERR_NOT_SUPPORTED;
}

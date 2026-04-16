#ifdef CONFIG_BSP_CAMERA_SUPPORT

#include "bsp_priv.h"
#include "esp_cam_ctlr_dvp.h"
#include "esp_video_init.h"

static const char* TAG = "BSP_CAMERA";
static bool camera_initialized = false;

esp_err_t bsp_camera_init(void)
{
    if (camera_initialized) {
        return ESP_OK;
    }

    // 1. Power on camera by PCA9557 IO expander
    bsp_io_expander_set_dvp_pwdn(0);

    // 2. Configure DVP
    esp_video_init_dvp_config_t dvp_cfg = {
        .sccb_config =
        {
            .init_sccb = false,  // I2C is already initialized
            .i2c_handle = bsp_i2c_get_handle(),
            .freq = 100000,
        },
        .reset_pin = -1,  // No hardware reset
        .pwdn_pin = -1,   // Controlled by PCA9557 IO expander
        .dvp_pin =
        {
            .data_io =
            {
                BSP_CAMERA_D0,
                BSP_CAMERA_D1,
                BSP_CAMERA_D2,
                BSP_CAMERA_D3,
                BSP_CAMERA_D4,
                BSP_CAMERA_D5,
                BSP_CAMERA_D6,
                BSP_CAMERA_D7,
            },
            .data_width = CAM_CTLR_DATA_WIDTH_8,
            .vsync_io = BSP_CAMERA_VSYNC,
            .de_io = BSP_CAMERA_HREF,  // HREF is DE (data enable)
            .pclk_io = BSP_CAMERA_PCLK,
            .xclk_io = BSP_CAMERA_XCLK,
        },
        .xclk_freq = 20000000,  // 20MHz
    };

    // 3. perform esp_video_init
    esp_video_init_config_t cam_cfg = {
        .dvp = &dvp_cfg,
    };

    ESP_RETURN_ON_ERROR(esp_video_init(&cam_cfg), TAG, "Video init failed");

    camera_initialized = true;

    return ESP_OK;
}

#endif

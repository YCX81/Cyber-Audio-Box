#include <string.h>

#include "bsp_priv.h"
#include "driver/sdmmc_host.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "esp_spiffs.h"
#include "esp_vfs_fat.h"

static const char* TAG = "BSP_STORAGE";

static sdmmc_card_t* bsp_sdcard = NULL;
static bool spi_sd_initialized = false;

esp_err_t bsp_spiffs_mount(void)
{
    esp_vfs_spiffs_conf_t conf = {
        .base_path = CONFIG_BSP_SPIFFS_MOUNT_POINT,
        .partition_label = CONFIG_BSP_SPIFFS_PARTITION_LABEL,  // Partition label
        .max_files = CONFIG_BSP_SPIFFS_MAX_FILES,  // Max amount of files
        .format_if_mount_failed = false,           // Not format if mount failed
    };
    return esp_vfs_spiffs_register(&conf);
}

esp_err_t bsp_spiffs_unmount(void)
{
    return esp_vfs_spiffs_unregister(CONFIG_BSP_SPIFFS_PARTITION_LABEL);
}

esp_err_t bsp_sdcard_mount(void)
{
    bsp_sdcard_cfg_t cfg = {0};
    return bsp_sdcard_sdmmc_mount(&cfg);
}

esp_err_t bsp_sdcard_unmount(void)
{
    esp_err_t ret = esp_vfs_fat_sdcard_unmount(BSP_SD_MOUNT_POINT, bsp_sdcard);
    bsp_sdcard = NULL;
    return ret;
}

sdmmc_card_t* bsp_sdcard_get_handle(void)
{
    return bsp_sdcard;
}

esp_err_t bsp_sdcard_get_sdmmc_host(const int slot, sdmmc_host_t* config)
{
    if (config == NULL) {
        return ESP_FAIL;
    }
    *config = SDMMC_HOST_DEFAULT();
    return ESP_OK;
}

esp_err_t bsp_sdcard_sdmmc_get_slot(const int slot,
                                    sdmmc_slot_config_t* config)
{
    if (config == NULL) {
        return ESP_FAIL;
    }
    memset(config, 0, sizeof(sdmmc_slot_config_t));
    config->clk = BSP_SD_CLK;       // GPIO 47
    config->cmd = BSP_SD_CMD;       // GPIO 48
    config->d0 = BSP_SD_D0;         // GPIO 21
    config->width = 1;              // 1-bit mode
    config->cd = SDMMC_SLOT_NO_CD;  // no card detect pin
    config->wp = SDMMC_SLOT_NO_WP;  // no write protect pin
    config->flags = SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    return ESP_OK;
}

esp_err_t bsp_sdcard_sdmmc_mount(bsp_sdcard_cfg_t* cfg)
{
    if (cfg == NULL) {
        return ESP_FAIL;
    }

    // Default mount config
    const esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files = 5,
        .allocation_unit_size = 16 * 1024,
    };

    // Fill defaults if caller didn't provide
    sdmmc_host_t sdhost = {0};
    sdmmc_slot_config_t sdslot = {0};

    if (!cfg->mount) {
        cfg->mount = &mount_config;
    }
    if (!cfg->host) {
        bsp_sdcard_get_sdmmc_host(SDMMC_HOST_SLOT_0, &sdhost);
        cfg->host = &sdhost;
    }
    if (!cfg->sdmmc) {
        bsp_sdcard_sdmmc_get_slot(SDMMC_HOST_SLOT_0, &sdslot);
        cfg->sdmmc = &sdslot;
    }

    return esp_vfs_fat_sdmmc_mount(BSP_SD_MOUNT_POINT, cfg->host, cfg->sdmmc,
                                   cfg->mount, &bsp_sdcard);
}

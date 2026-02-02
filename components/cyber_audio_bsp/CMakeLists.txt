if("${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR}" VERSION_GREATER_EQUAL "5.3")
    set(BASE_REQ esp_driver_i2c esp_driver_gpio esp_driver_i2s esp_driver_sdmmc esp_driver_sdspi)
    set(BASE_PRIV_REQ esp_driver_spi esp_driver_ledc)
else()
    set(BASE_REQ driver)
    set(BASE_PRIV_REQ "")
endif()

# Build source file list - WiFi/BLE files included unconditionally
# (they use #ifdef internally, Kconfig options may not be available during CMake)
set(SRCS
    "cyber_audio_box_bsp.c"
    "cyber_audio_box_bsp_idf5.c"
    "cyber_audio_box_bsp_wifi.c"
    "cyber_audio_box_bsp_ble.c"
)

# Requirements - include WiFi/BLE deps unconditionally
# (Kconfig options from this component may not be available during first CMake pass)
set(REQ ${BASE_REQ} fatfs nvs_flash esp_wifi esp_netif esp_event bt)
set(PRIV_REQ ${BASE_PRIV_REQ} esp_lcd spiffs esp_psram lwip)

idf_component_register(
    SRCS ${SRCS}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "priv_include"
    REQUIRES ${REQ}
    PRIV_REQUIRES ${PRIV_REQ}
)

# Find all test files in the BSP component
file(GLOB BSP_TEST_SRCS "../../../components/cyber_audio_bsp/test/*.c")

idf_component_register(
    SRCS "test_main.c" ${BSP_TEST_SRCS}
    INCLUDE_DIRS "."
    REQUIRES unity cyber_audio_bsp nvs_flash esp_timer sdmmc esp_wifi esp_netif bt
)

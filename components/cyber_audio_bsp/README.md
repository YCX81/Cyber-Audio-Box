# BSP: CYBER_AUDIO_BOX

| [HW Reference](https://github.com/espressif/esp-box/tree/master/hardware) | [HOW TO USE API](API.md) | [EXAMPLES](#compatible-bsp-examples) | [![Component Registry](https://components.espressif.com/components/espressif/cyber_audio_box/badge.svg)](https://components.espressif.com/components/espressif/cyber_audio_box) | ![maintenance-status](https://img.shields.io/badge/maintenance-actively--developed-brightgreen.svg) |
| --- | --- | --- | --- | --- |

## Overview

<table>
<tr><td>

Cyber Audio Box is an audio development kit based on Espressif's ESP32-S3 Wi-Fi + Bluetooth 5 (LE) SoC. In addition to ESP32-S3's 512KB SRAM, it comes with QSPI flash and Octal PSRAM.

Cyber Audio Box is equipped with a variety of peripherals, including:
- 2.4-inch ST7789 LCD display (320x240 resolution)
- FT5x06 capacitive touch screen
- Dual microphones (ES7210 codec)
- Speaker with ES8311 codec
- QMI8658 6-axis IMU sensor
- OV2640 camera
- SD card slot
- USB Type-C connector for power, serial, and JTAG debugging

</td><td width="200" valign="top">
  <img src="doc/cyber_audio_box.webp">
</td></tr>
</table>

![image](doc/pic.png)

## Capabilities and dependencies

<div align="center">
<!-- START_DEPENDENCIES -->

|     Available    |       Capability       |Controller/Codec|                                                                                                          Component                                                                                                          |     Version    |
|------------------|------------------------|----------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|----------------|
|:heavy_check_mark:|     :pager: DISPLAY    | ST7789         |                                                          idf                                                         |>=5.3|
|:heavy_check_mark:|:black_circle: LVGL_PORT|                |                                                                [espressif/esp_lvgl_port](https://components.espressif.com/components/espressif/esp_lvgl_port)                                                               |       ^2       |
|:heavy_check_mark:|    :point_up: TOUCH    | FT5x06         |[espressif/esp_lcd_touch_ft5x06](https://components.espressif.com/components/espressif/esp_lcd_touch_ft5x06)|    ^1   |
|:heavy_check_mark:| :radio_button: BUTTONS |                |                                                                       [espressif/button](https://components.espressif.com/components/espressif/button)                                                                      |       ^3       |
|:heavy_check_mark:|  :musical_note: AUDIO  |                |                                                                [espressif/esp_codec_dev](https://components.espressif.com/components/espressif/esp_codec_dev)                                                               |      ~1.5      |
|:heavy_check_mark:| :speaker: AUDIO_SPEAKER|     ES8311     |                                                                                                                                                                                                                             |                |
|:heavy_check_mark:| :microphone: AUDIO_MIC |     ES7210     |                                                                                                                                                                                                                             |                |
|:heavy_check_mark:|  :floppy_disk: SDCARD  |                |                                                                                                             idf                                                                                                             |      >=5.3     |
|:heavy_check_mark:|    :video_game: IMU    | QMI8658        |                                                                     [waveshare/qmi8658](https://components.espressif.com/components/waveshare/qmi8658)                                                                    |     ^1.0.1     |
|:heavy_check_mark:|    :camera: CAMERA     | OV2640         |                                                                     [espressif/esp32-camera](https://components.espressif.com/components/espressif/esp32-camera)                                                                    |     ^2.0.13     |
|:heavy_check_mark:|    :gear: IO_EXPANDER  | PCA9557        |                                                                     [zqxy/pca9557](https://components.espressif.com/components/zqxy/pca9557)                                                                    |     ^1.0.0     |

<!-- END_DEPENDENCIES -->
</div>

## Compatible BSP Examples

<div align="center">
<!-- START_EXAMPLES -->

| Example | Description | Try with ESP Launchpad |
| ------- | ----------- | ---------------------- |
| [Display Example](https://github.com/espressif/esp-bsp/tree/master/examples/display) | Show an image on the screen with a simple startup animation (LVGL) | [Flash Example](https://espressif.github.io/esp-launchpad/?flashConfigURL=https://espressif.github.io/esp-bsp/config.toml&app=display-) |
| [Display, Audio and Photo Example](https://github.com/espressif/esp-bsp/tree/master/examples/display_audio_photo) | Complex demo: browse files from filesystem and play/display JPEG, WAV, or TXT files (LVGL) | [Flash Example](https://espressif.github.io/esp-launchpad/?flashConfigURL=https://espressif.github.io/esp-bsp/config.toml&app=display_audio_photo-) |
| [LVGL Benchmark Example](https://github.com/espressif/esp-bsp/tree/master/examples/display_lvgl_benchmark) | Run LVGL benchmark tests | - |
| [LVGL Demos Example](https://github.com/espressif/esp-bsp/tree/master/examples/display_lvgl_demos) | Run the LVGL demo player - all LVGL examples are included (LVGL) | [Flash Example](https://espressif.github.io/esp-launchpad/?flashConfigURL=https://espressif.github.io/esp-bsp/config.toml&app=display_lvgl_demos-) |
| [Display Rotation Example](https://github.com/espressif/esp-bsp/tree/master/examples/display_rotation) | Rotate screen using buttons or an accelerometer (`BSP_CAPS_IMU`, if available) | [Flash Example](https://espressif.github.io/esp-launchpad/?flashConfigURL=https://espressif.github.io/esp-bsp/config.toml&app=display_rotation-) |

<!-- END_EXAMPLES -->
</div>

<!-- START_BENCHMARK -->

## LVGL Benchmark

**DATE:** 01.10.2025 13:12

**LVGL version:** 9.3.0

| Name | Avg. CPU | Avg. FPS | Avg. time | render time | flush time |
| ---- | :------: | :------: | :-------: | :---------: | :--------: |
| Empty screen | 94%  | 26  | 33  | 3  | 30  |
| Moving wallpaper | 97%  | 25  | 36  | 6  | 30  |
| Single rectangle | 10%  | 91  | 0  | 0  | 0  |
| Multiple rectangles | 91%  | 50  | 16  | 2  | 14  |
| Multiple RGB images | 17%  | 90  | 0  | 0  | 0  |
| Multiple ARGB images | 18%  | 87  | 2  | 2  | 0  |
| Rotated ARGB images | 73%  | 56  | 18  | 12  | 6  |
| Multiple labels | 89%  | 79  | 9  | 3  | 6  |
| Screen sized text | 97%  | 15  | 59  | 28  | 31  |
| Multiple arcs | 19%  | 91  | 0  | 0  | 0  |
| Containers | 33%  | 72  | 15  | 4  | 11  |
| Containers with overlay | 89%  | 20  | 45  | 14  | 31  |
| Containers with opa | 49%  | 70  | 19  | 7  | 12  |
| Containers with opa_layer | 60%  | 53  | 27  | 16  | 11  |
| Containers with scrolling | 95%  | 20  | 44  | 14  | 30  |
| Widgets demo | 97%  | 25  | 25  | 11  | 14  |
| All scenes avg. | 64%  | 54  | 21  | 7  | 14  |



<!-- END_BENCHMARK -->

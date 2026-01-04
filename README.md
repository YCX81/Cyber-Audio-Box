# Cyber Audio Box

[![Build Status](https://img.shields.io/badge/build-passing-brightgreen.svg)](https://github.com)
[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.3+-blue.svg)](https://github.com/espressif/esp-idf)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-ESP32--S3-green.svg)](https://www.espressif.com/en/products/socs/esp32-s3)

基于 ESP32-S3 的全功能音频多媒体开发板 BSP (Board Support Package)，集成显示、音频、摄像头、IMU 传感器等功能。

[English](README_EN.md) | 简体中文

---

## 目录

- [功能特性](#功能特性)
- [硬件规格](#硬件规格)
- [快速开始](#快速开始)
- [编译烧录](#编译烧录)
- [API 使用](#api-使用)
- [测试](#测试)
- [项目结构](#项目结构)
- [贡献指南](#贡献指南)
- [许可证](#许可证)
- [支持](#支持)

---

## 功能特性

### 核心能力

- **显示系统**
  - 2.4 寸 ST7789 LCD (320x240 分辨率)
  - LVGL 9.x 图形库支持
  - 硬件加速双缓冲
  - 可调节背光亮度控制

- **触摸输入**
  - FT5x06 电容触摸屏
  - 多点触控支持
  - LVGL 输入设备集成

- **音频系统**
  - **扬声器**: ES8311 DAC 编解码器
  - **麦克风**: ES7210 ADC 双麦克风阵列
  - 录音和播放功能
  - 音频流处理支持

- **图像采集**
  - OV2640 摄像头模块
  - 多种分辨率 (最高 1600x1200)
  - JPEG 编码输出
  - 实时预览

- **运动感知**
  - QMI8658 6 轴 IMU (加速度计 + 陀螺仪)
  - 运动检测和方向感知
  - 低功耗模式

- **存储扩展**
  - SD 卡 (FAT32, 最大 32GB)
  - SPIFFS 内部闪存文件系统
  - 文件浏览和管理

- **扩展接口**
  - PCA9557 IO 扩展器
  - USB Type-C (供电 + UART + JTAG 调试)
  - 16MB Flash + 8MB Octal PSRAM

### 开发特性

- 完整的 BSP API：易用的硬件抽象层
- Unity 单元测试：完整的测试覆盖
- Pytest 自动化：CI/CD 就绪的测试框架
- Pre-commit Hooks：自动代码格式化和检查
- 示例代码：丰富的参考示例
- 详细文档：API 文档和快速入门指南

---

## 硬件规格

### 主控制器

| 组件 | 规格 |
|------|------|
| **SoC** | ESP32-S3 (Xtensa 双核 32-bit LX7, 240MHz) |
| **Flash** | 16 MB QSPI |
| **PSRAM** | 8 MB Octal SPI |
| **WiFi** | 802.11 b/g/n (2.4 GHz) |
| **蓝牙** | BLE 5.0 |

### 外设列表

| 外设 | 型号/接口 | 说明 |
|------|-----------|------|
| **显示屏** | ST7789 | 2.4 寸 LCD, 320x240, SPI |
| **触摸** | FT5x06 | 电容触摸, I2C |
| **音频输出** | ES8311 | DAC 编解码器, I2S |
| **音频输入** | ES7210 | 双麦克风 ADC, I2S |
| **摄像头** | OV2640 | 200 万像素, DVP 接口 |
| **IMU** | QMI8658 | 6 轴加速度计+陀螺仪, I2C |
| **IO 扩展** | PCA9557 | 8-bit, I2C |
| **存储** | microSD | FAT32 支持 |
| **接口** | USB Type-C | 供电 + UART + JTAG |

### 引脚分配

详见 [`components/cyber_audio_bsp/include/bsp/config.h`](components/cyber_audio_bsp/include/bsp/config.h)

---

## 快速开始

### 环境准备

#### 1. 安装 ESP-IDF

```bash
# 克隆 ESP-IDF (推荐 v5.3 或更高版本)
git clone -b v5.3 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3

# 激活环境
. ./export.sh
```

#### 2. 克隆本项目

```bash
git clone https://github.com/your-username/Cyber_Audio_Box.git
cd Cyber_Audio_Box
```

### 最简示例

创建 `main/app_main.c`:

```c
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"

static const char *TAG = "app_main";

void app_main(void)
{
    // 初始化 NVS
    nvs_flash_init();

    // 一行代码初始化开发板
    ESP_ERROR_CHECK(bsp_board_init());
    ESP_LOGI(TAG, "开发板初始化完成");

    // 启动显示系统
    lv_display_t *display = bsp_display_start();
    bsp_display_brightness_set(80);
    ESP_LOGI(TAG, "显示系统已启动");

    // 创建简单的 LVGL UI
    lv_obj_t *label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Hello Cyber Audio Box!");
    lv_obj_center(label);

    ESP_LOGI(TAG, "应用程序就绪!");
}
```

---

## 编译烧录

### 配置项目

```bash
# 设置目标芯片
idf.py set-target esp32s3

# 打开配置菜单 (可选)
idf.py menuconfig
```

### 编译

```bash
# 完整编译
idf.py build

# 查看固件大小
idf.py size
```

### 烧录和监控

```bash
# 烧录固件
idf.py flash

# 监控串口输出
idf.py monitor

# 一键操作: 编译 + 烧录 + 监控
idf.py build flash monitor
```

### 配置选项

在 `idf.py menuconfig` 中:

- `Component config -> Cyber Audio Box BSP`
  - 禁用未使用的外设
  - 调整显示缓冲区大小
  - 配置音频参数
  - 设置摄像头分辨率

---

## API 使用

### 基础初始化

```c
#include "bsp/cyber_audio_box_bsp.h"

// 初始化板载外设 (I2C, IO 扩展器)
bsp_board_init();

// 单独初始化各外设
bsp_i2c_init();              // I2C 总线
bsp_io_expander_init();      // IO 扩展器
```

### 显示和触摸

```c
// 启动显示系统
lv_display_t *display = bsp_display_start();

// 获取触摸输入设备
lv_indev_t *touch = bsp_display_get_input_dev();

// 背光控制
bsp_display_brightness_set(80);     // 0-100%
bsp_display_backlight_on();
bsp_display_backlight_off();

// 锁定 LVGL (多线程环境)
bsp_display_lock(0);
// ... LVGL 操作 ...
bsp_display_unlock();
```

### 音频

```c
// 初始化扬声器
esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();
esp_codec_dev_open(speaker, NULL);
esp_codec_dev_set_out_vol(speaker, 60);  // 音量 0-100

// 播放音频
uint8_t audio_buffer[1024];
esp_codec_dev_write(speaker, audio_buffer, sizeof(audio_buffer));

// 初始化麦克风
esp_codec_dev_handle_t mic = bsp_audio_codec_microphone_init();
esp_codec_dev_open(mic, NULL);

// 录制音频
uint8_t record_buffer[1024];
esp_codec_dev_read(mic, record_buffer, sizeof(record_buffer));
```

### IMU 传感器

```c
// 初始化 IMU
bsp_imu_init();

// 读取 IMU 数据
bsp_imu_data_t imu_data;
bsp_imu_read(&imu_data);
printf("加速度: X=%.2f Y=%.2f Z=%.2f\n", imu_data.acc_x, imu_data.acc_y, imu_data.acc_z);
```

### 存储

```c
// 挂载 SD 卡
esp_err_t ret = bsp_sdcard_mount();
if (ret == ESP_OK) {
    // 使用 POSIX API 进行文件操作
    FILE *f = fopen("/sdcard/test.txt", "w");
    fprintf(f, "Hello SD Card!\n");
    fclose(f);
}

// 卸载 SD 卡
bsp_sdcard_unmount();
```

### 完整 API 文档

详见 [`components/cyber_audio_bsp/API.md`](components/cyber_audio_bsp/API.md)

---

## 测试

### 单元测试

项目包含完整的 Unity 单元测试框架。

#### 运行测试

```bash
# 进入测试应用目录
cd test-apps/unit-test-app

# 编译测试
idf.py build

# 烧录并运行
idf.py flash monitor

# 在串口监控中:
# - 按 Enter 显示测试菜单
# - 输入 '*' 运行所有测试
# - 输入测试编号运行特定测试
```

#### 自动化测试 (Pytest)

```bash
# 安装依赖
pip install -r test-apps/unit-test-app/requirements.txt

# 运行 pytest
cd test-apps/unit-test-app
pytest --target esp32s3 --port /dev/ttyUSB0
```

---

## 项目结构

```
Cyber_Audio_Box/
├── components/
│   └── cyber_audio_bsp/              # BSP 组件
│       ├── cyber_audio_box_bsp.c     # BSP 实现
│       ├── include/bsp/              # 公共头文件
│       │   ├── cyber_audio_box_bsp.h
│       │   ├── display.h
│       │   └── touch.h
│       ├── test/                     # 组件单元测试
│       ├── API.md                    # API 文档
│       └── README.md                 # BSP 说明
│
├── docs/                             # 项目文档
│   └── ESP_BSP_STYLE_GUIDE.md        # 编码规范
│
├── main/
│   ├── bsp_test_main.c               # 主应用示例
│   └── CMakeLists.txt
│
├── test-apps/
│   └── unit-test-app/                # 独立测试应用
│
├── .pre-commit-config.yaml           # Pre-commit 配置
├── CMakeLists.txt                    # 主 CMake 配置
├── sdkconfig.defaults                # 默认配置
├── README.md                         # 本文件 (中文)
├── README_EN.md                      # 英文 README
└── CLAUDE.md                         # Claude 项目说明
```

---

## 贡献指南

欢迎贡献! 请遵循以下步骤:

### 1. Fork 并克隆

```bash
git clone https://github.com/your-username/Cyber_Audio_Box.git
cd Cyber_Audio_Box
```

### 2. 创建分支

```bash
git checkout -b feature/amazing-feature
```

### 3. 安装 Pre-commit Hooks

```bash
pip install pre-commit
pre-commit install
```

### 4. 提交更改

```bash
git add .
git commit -m "feat: add amazing feature"
```

Pre-commit 会自动运行:
- 代码格式化 (AStyle)
- 拼写检查
- 行尾检查
- CMake 格式检查

### 5. 推送并创建 PR

```bash
git push origin feature/amazing-feature
```

### 提交信息规范

遵循 [Conventional Commits](https://www.conventionalcommits.org/):

- `feat:` 新功能
- `fix:` Bug 修复
- `docs:` 文档
- `style:` 代码格式化
- `refactor:` 代码重构
- `test:` 测试
- `chore:` 构建/工具

### 代码风格

- 遵循 [ESP-BSP 编码规范](docs/ESP_BSP_STYLE_GUIDE.md)
- 使用 AStyle 自动格式化 (集成在 pre-commit 中)
- 所有公共 API 必须有文档注释

---

## 许可证

本项目采用 [Apache License 2.0](LICENSE) 许可证。

### 第三方组件

本项目依赖以下开源组件:

- [ESP-IDF](https://github.com/espressif/esp-idf) - Apache 2.0
- [LVGL](https://github.com/lvgl/lvgl) - MIT
- [ESP LCD Touch FT5x06](https://components.espressif.com/components/espressif/esp_lcd_touch_ft5x06) - Apache 2.0
- [QMI8658 Driver](https://components.espressif.com/components/waveshare/qmi8658) - Apache 2.0

详见 `idf_component.yml`

---

## 支持

### 获取帮助

- **文档**: 查看 [API 文档](components/cyber_audio_bsp/API.md)
- **示例**: 参考 `main/bsp_test_main.c`

### 报告问题

- **Bug 报告**: [创建 Issue](https://github.com/your-username/Cyber_Audio_Box/issues/new?template=bug_report.md)
- **功能请求**: [创建 Issue](https://github.com/your-username/Cyber_Audio_Box/issues/new?template=feature_request.md)

### 社区

- **ESP32 论坛**: https://esp32.com/
- **Espressif 社区**: https://www.espressif.com/

---

**基于 ESP-IDF 构建**

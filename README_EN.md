# Cyber Audio Box

[![Build Status](https://img.shields.io/badge/build-passing-brightgreen.svg)](https://github.com)
[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v5.3+-blue.svg)](https://github.com/espressif/esp-idf)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-ESP32--S3-green.svg)](https://www.espressif.com/en/products/socs/esp32-s3)

A full-featured ESP32-S3 audio multimedia development board BSP (Board Support Package) with integrated display, audio, camera, IMU sensor, and more.

English | [简体中文](README.md)

---

## 📖 Table of Contents

- [Features](#features)
- [Hardware Specifications](#hardware-specifications)
- [Quick Start](#quick-start)
- [Build & Flash](#build--flash)
- [API Usage](#api-usage)
- [Testing](#testing)
- [Project Structure](#project-structure)
- [Contributing](#contributing)
- [License](#license)
- [Support](#support)

---

## ✨ Features

### 🎯 Core Capabilities

- **📺 Display System**
  - 2.4" ST7789 LCD (320x240 resolution)
  - LVGL 9.x graphics library support
  - Hardware-accelerated double buffering
  - Adjustable backlight brightness control

- **👆 Touch Input**
  - FT5x06 capacitive touch screen
  - Multi-touch support
  - LVGL input device integration

- **🎵 Audio System**
  - **Speaker**: ES8311 DAC codec
  - **Microphone**: ES7210 ADC dual microphone array
  - Recording and playback capabilities
  - Audio stream processing support

- **📷 Image Capture**
  - OV2640 camera module
  - Multiple resolutions (up to 1600x1200)
  - JPEG encoding output
  - Real-time preview

- **🧭 Motion Sensing**
  - QMI8658 6-axis IMU (accelerometer + gyroscope)
  - Motion detection and orientation sensing
  - Low-power modes

- **💾 Storage Expansion**
  - SD card (FAT32, up to 32GB)
  - SPIFFS internal flash filesystem
  - File browsing and management

- **🔌 Expansion**
  - PCA9557 IO expander
  - USB Type-C (power + UART + JTAG debug)
  - 16MB Flash + 8MB Octal PSRAM

### 🛠️ Development Features

- ✅ **Complete BSP API**: Easy-to-use hardware abstraction layer
- ✅ **Unity Unit Tests**: Full test coverage
- ✅ **Pytest Automation**: CI/CD ready test framework
- ✅ **Pre-commit Hooks**: Automatic code formatting and checks
- ✅ **Example Code**: Rich reference examples
- ✅ **Detailed Documentation**: API docs and quick start guides

---

## 🔧 Hardware Specifications

### Main Controller

| Component | Specification |
|-----------|---------------|
| **SoC** | ESP32-S3 (Xtensa dual-core 32-bit LX7, 240MHz) |
| **Flash** | 16 MB QSPI |
| **PSRAM** | 8 MB Octal SPI |
| **WiFi** | 802.11 b/g/n (2.4 GHz) |
| **Bluetooth** | BLE 5.0 |

### Peripherals List

| Peripheral | Model/Interface | Description |
|------------|-----------------|-------------|
| **Display** | ST7789 | 2.4" LCD, 320x240, SPI |
| **Touch** | FT5x06 | Capacitive touch, I2C |
| **Audio Out** | ES8311 | DAC codec, I2S |
| **Audio In** | ES7210 | Dual microphone ADC, I2S |
| **Camera** | OV2640 | 2MP, DVP interface |
| **IMU** | QMI8658 | 6-axis accel+gyro, I2C |
| **IO Expander** | PCA9557 | 8-bit, I2C |
| **Storage** | microSD | FAT32 support |
| **Interface** | USB Type-C | Power + UART + JTAG |

### Pin Assignment

See [`components/cyber_audio_bsp/include/bsp/config.h`](components/cyber_audio_bsp/include/bsp/config.h) for detailed pin definitions.

---

## 🚀 Quick Start

### Prerequisites

#### 1. Install ESP-IDF

```bash
# Clone ESP-IDF (v5.3 or later recommended)
git clone -b v5.3 --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
./install.sh esp32s3

# Activate environment
. ./export.sh
```

#### 2. Clone This Project

```bash
git clone https://github.com/your-username/Cyber_Audio_Box.git
cd Cyber_Audio_Box
```

### Simplest Example

Create `main/app_main.c`:

```c
#include "bsp/cyber_audio_box_bsp.h"
#include "esp_log.h"

static const char *TAG = "app_main";

void app_main(void)
{
    // Initialize NVS
    nvs_flash_init();

    // One-line board initialization
    ESP_ERROR_CHECK(bsp_board_init());
    ESP_LOGI(TAG, "Board initialized");

    // Start display system
    lv_display_t *display = bsp_display_start();
    bsp_display_brightness_set(80);
    ESP_LOGI(TAG, "Display started");

    // Create simple LVGL UI
    lv_obj_t *label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "Hello Cyber Audio Box!");
    lv_obj_center(label);

    ESP_LOGI(TAG, "Application ready!");
}
```

---

## 🔨 Build & Flash

### Configure Project

```bash
# Set target chip
idf.py set-target esp32s3

# Open configuration menu (optional)
idf.py menuconfig
```

### Build

```bash
# Full build
idf.py build

# Check firmware size
idf.py size
```

### Flash & Monitor

```bash
# Flash firmware
idf.py flash

# Monitor serial output
idf.py monitor

# All-in-one: build + flash + monitor
idf.py build flash monitor
```

### Configuration Options

In `idf.py menuconfig`:

- `Component config → Cyber Audio Box BSP`
  - Disable unused peripherals
  - Adjust display buffer size
  - Configure audio parameters
  - Set camera resolution

---

## 📚 API Usage

### Basic Initialization

```c
#include "bsp/cyber_audio_box_bsp.h"

// Initialize board peripherals (I2C, IO expander)
bsp_board_init();

// Initialize individual peripherals
bsp_i2c_init();              // I2C bus
bsp_io_expander_init();      // IO expander
```

### Display and Touch

```c
// Start display system
lv_display_t *display = bsp_display_start();

// Get touch input device
lv_indev_t *touch = bsp_display_get_input_dev();

// Backlight control
bsp_display_brightness_set(80);     // 0-100%
bsp_display_backlight_on();
bsp_display_backlight_off();

// Screen rotation
bsp_display_rotate(display, LV_DISPLAY_ROTATION_90);

// Lock LVGL (multi-threading)
bsp_display_lock(0);
// ... LVGL operations ...
bsp_display_unlock();
```

### Audio

```c
// Initialize speaker
esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();
esp_codec_dev_open(speaker, NULL);
esp_codec_dev_set_out_vol(speaker, 60);  // Volume 0-100

// Play audio
uint8_t audio_buffer[1024];
esp_codec_dev_write(speaker, audio_buffer, sizeof(audio_buffer));

// Initialize microphone
esp_codec_dev_handle_t mic = bsp_audio_codec_microphone_init();
esp_codec_dev_open(mic, NULL);

// Record audio
uint8_t record_buffer[1024];
esp_codec_dev_read(mic, record_buffer, sizeof(record_buffer));
```

### IMU Sensor

```c
// Initialize IMU
bsp_imu_init();

// Read accelerometer
float accel_x, accel_y, accel_z;
bsp_imu_get_accel(&accel_x, &accel_y, &accel_z);

// Read gyroscope
float gyro_x, gyro_y, gyro_z;
bsp_imu_get_gyro(&gyro_x, &gyro_y, &gyro_z);
```

### Storage

```c
// Mount SD card
esp_err_t ret = bsp_sdcard_mount();
if (ret == ESP_OK) {
    // Use POSIX API for file operations
    FILE *f = fopen("/sdcard/test.txt", "w");
    fprintf(f, "Hello SD Card!\n");
    fclose(f);
}

// Unmount SD card
bsp_sdcard_unmount();

// Mount SPIFFS
bsp_spiffs_mount();
FILE *f = fopen("/spiffs/config.txt", "r");
// ...
bsp_spiffs_unmount();
```

### Camera

```c
#include "esp_camera.h"

// Initialize camera
esp_err_t ret = bsp_camera_init();

// Capture photo
camera_fb_t *fb = esp_camera_fb_get();
if (fb) {
    // Use image data: fb->buf, fb->len
    // ...

    // Return frame buffer
    esp_camera_fb_return(fb);
}
```

### Full API Documentation

See [`components/cyber_audio_bsp/API.md`](components/cyber_audio_bsp/API.md)

---

## 🧪 Testing

### Unit Tests

The project includes complete Unity unit test framework.

#### Run Tests

```bash
# Enter test app directory
cd test-apps/unit-test-app

# Build tests
idf.py build

# Flash and run
idf.py flash monitor

# In serial monitor:
# - Press Enter to show test menu
# - Type '*' to run all tests
# - Type test number to run specific test
```

#### Automated Testing (Pytest)

```bash
# Install dependencies
pip install -r test-apps/unit-test-app/requirements.txt

# Run pytest
cd test-apps/unit-test-app
pytest --target esp32s3 --port /dev/ttyUSB0
```

### Test Coverage

| Module | Test File | Status |
|--------|-----------|--------|
| BSP Init | `test_bsp_init.c` | ✅ |
| Display & Touch | `test_bsp_display.c` | ✅ |
| Storage | `test_bsp_storage.c` | ✅ |
| IMU Sensor | `test_bsp_imu.c` | ✅ |
| Power Management | `test_bsp_power.c` | ✅ |

Detailed testing guide: [`TESTING_GUIDE.md`](TESTING_GUIDE.md)

---

## 📁 Project Structure

```
Cyber_Audio_Box/
├── components/
│   └── cyber_audio_bsp/              # BSP component
│       ├── cyber_audio_box_bsp.c     # BSP implementation
│       ├── include/bsp/              # Public headers
│       │   ├── cyber_audio_box_bsp.h
│       │   ├── display.h
│       │   └── touch.h
│       ├── test/                     # Component unit tests
│       │   ├── test_bsp_init.c
│       │   ├── test_bsp_display.c
│       │   └── ...
│       ├── API.md                    # API documentation
│       └── README.md                 # BSP description
│
├── main/
│   ├── bsp_test_main.c               # Main app example
│   └── CMakeLists.txt
│
├── test-apps/
│   └── unit-test-app/                # Standalone test app
│       ├── main/
│       ├── pytest_unit_test.py       # Pytest script
│       ├── conftest.py               # Pytest config
│       └── requirements.txt          # Python dependencies
│
├── tools/
│   └── ci/
│       └── astyle-rules.yml          # Code style rules
│
├── .github/
│   └── workflows/                    # CI/CD config (optional)
│
├── .pre-commit-config.yaml           # Pre-commit config
├── CMakeLists.txt                    # Main CMake config
├── sdkconfig.defaults                # Default configuration
├── partitions.csv                    # Partition table
├── README.md                         # Chinese README
├── README_EN.md                      # This file
├── QUICK_START_GUIDE.md              # Quick start guide
├── TESTING_GUIDE.md                  # Testing guide
└── LICENSE                           # License
```

---

## 🤝 Contributing

Contributions are welcome! Please follow these steps:

### 1. Fork and Clone

```bash
git clone https://github.com/your-username/Cyber_Audio_Box.git
cd Cyber_Audio_Box
```

### 2. Create Branch

```bash
git checkout -b feature/amazing-feature
```

### 3. Install Pre-commit Hooks

```bash
pip install pre-commit
pre-commit install
```

### 4. Commit Changes

```bash
git add .
git commit -m "feat: add amazing feature"
```

Pre-commit will automatically run:
- Code formatting (AStyle)
- Spell checking
- Line ending checks
- CMake format checks

### 5. Push and Create PR

```bash
git push origin feature/amazing-feature
```

Then create a Pull Request on GitHub.

### Commit Message Convention

Follow [Conventional Commits](https://www.conventionalcommits.org/):

- `feat:` New feature
- `fix:` Bug fix
- `docs:` Documentation
- `style:` Code formatting
- `refactor:` Code refactoring
- `test:` Testing
- `chore:` Build/tooling

### Code Style

- Follow ESP-IDF official code style
- Use AStyle for automatic formatting (integrated in pre-commit)
- All public APIs must have documentation comments

---

## 📄 License

This project is licensed under [Apache License 2.0](LICENSE).

```
Copyright 2025 [YCX81]

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
```

### Third-Party Components

This project depends on the following open-source components:

- [ESP-IDF](https://github.com/espressif/esp-idf) - Apache 2.0
- [LVGL](https://github.com/lvgl/lvgl) - MIT
- [ESP LCD Touch FT5x06](https://components.espressif.com/components/espressif/esp_lcd_touch_ft5x06) - Apache 2.0
- [QMI8658 Driver](https://components.espressif.com/components/waveshare/qmi8658) - Apache 2.0
- See `idf_component.yml` for more components

---

## 💬 Support

### Get Help

- 📖 **Documentation**: Check [API Docs](components/cyber_audio_bsp/API.md) and [Quick Start](QUICK_START_GUIDE.md)
- 💡 **Examples**: Reference `main/bsp_test_main.c` for example code
- 🧪 **Testing**: Read [Testing Guide](TESTING_GUIDE.md)

### Report Issues

- 🐛 **Bug Report**: [Create Issue](https://github.com/your-username/Cyber_Audio_Box/issues/new?template=bug_report.md)
- ✨ **Feature Request**: [Create Issue](https://github.com/your-username/Cyber_Audio_Box/issues/new?template=feature_request.md)
- 💬 **Discussion**: [Discussions](https://github.com/your-username/Cyber_Audio_Box/discussions)

### Community

- 🌐 **ESP32 Forum**: https://esp32.com/
- 📱 **Espressif Community**: https://www.espressif.com/

---

## 🎯 Roadmap

- [x] Complete BSP support
- [x] Unity unit tests
- [x] Pytest automation
- [x] Pre-commit code checks
- [ ] CI/CD integration (GitHub Actions)
- [ ] More example applications
- [ ] Performance optimization
- [ ] Low-power mode support

---

## 🙏 Acknowledgments

- [Espressif Systems](https://www.espressif.com/) - For ESP32-S3 chip and ESP-IDF framework
- [LVGL](https://lvgl.io/) - For the excellent graphics library
- All contributors and community members

---

## ⭐ Star History

If this project helps you, please give it a Star ⭐!

---

**Built with ❤️ using ESP-IDF**

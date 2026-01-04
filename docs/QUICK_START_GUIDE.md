# Cyber Audio Box BSP 快速入门指南

## 🚀 最简单的开始方式

```c
#include "bsp/cyber_audio_box_bsp.h"

void app_main(void) {
    // 第一步：一键初始化板载外设
    ESP_ERROR_CHECK(bsp_board_init());

    // 第二步：启动显示屏
    lv_display_t *display = bsp_display_start();

    // 第三步：设置背光
    bsp_display_brightness_set(80);  // 80% 亮度

    // 完成！现在可以使用 LVGL 开发 UI 了
}
```

---

## 📋 完整功能示例

### 1. 初始化所有外设

```c
void app_main(void) {
    // 初始化 NVS（如果需要存储）
    nvs_flash_init();

    // 一键初始化：I2C + IO扩展器 + IMU
    bsp_board_init();

    // 启动显示和触摸
    lv_display_t *disp = bsp_display_start();
    bsp_display_brightness_set(80);

    // 初始化音频
    esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();
    esp_codec_dev_handle_t mic = bsp_audio_codec_microphone_init();

    // 挂载 SD 卡（可选）
    bsp_sdcard_mount();

    // 挂载 SPIFFS（可选）
    bsp_spiffs_mount();
}
```

### 2. 使用 IMU 传感器

```c
#include "bsp/cyber_audio_box_bsp.h"

void read_imu_task(void *arg) {
    bsp_imu_data_t imu_data;

    while (1) {
        if (bsp_imu_read(&imu_data) == ESP_OK) {
            printf("加速度: X=%.2f Y=%.2f Z=%.2f g\n",
                   imu_data.acc_x, imu_data.acc_y, imu_data.acc_z);
            printf("陀螺仪: X=%.2f Y=%.2f Z=%.2f dps\n",
                   imu_data.gyro_x, imu_data.gyro_y, imu_data.gyro_z);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));  // 每秒读取一次
    }
}

void app_main(void) {
    bsp_board_init();
    xTaskCreate(read_imu_task, "imu", 4096, NULL, 5, NULL);
}
```

### 3. 使用音频播放

```c
void play_audio(void) {
    // 初始化音频
    esp_codec_dev_handle_t speaker = bsp_audio_codec_speaker_init();

    // 配置采样参数
    esp_codec_dev_sample_info_t fs = {
        .sample_rate = 16000,
        .channel = 2,
        .bits_per_sample = 16,
    };
    esp_codec_dev_open(speaker, &fs);

    // 设置音量 (0-100)
    esp_codec_dev_set_out_vol(speaker, 60);

    // 播放音频数据
    esp_codec_dev_write(speaker, audio_buffer, buffer_size);

    // 关闭
    esp_codec_dev_close(speaker);
}
```

### 4. 使用 SD 卡读写文件

```c
void test_sdcard(void) {
    // 挂载 SD 卡
    if (bsp_sdcard_mount() == ESP_OK) {
        // 写文件
        FILE *f = fopen("/sdcard/test.txt", "w");
        fprintf(f, "Hello from Cyber Audio Box!\n");
        fclose(f);

        // 读文件
        f = fopen("/sdcard/test.txt", "r");
        char line[128];
        fgets(line, sizeof(line), f);
        printf("读取到: %s", line);
        fclose(f);

        // 卸载
        bsp_sdcard_unmount();
    }
}
```

### 5. 创建简单的 LVGL 界面

```c
void create_ui(void) {
    // 获取 LVGL 互斥锁
    bsp_display_lock(0);

    // 获取当前屏幕
    lv_obj_t *scr = lv_scr_act();

    // 创建标签
    lv_obj_t *label = lv_label_create(scr);
    lv_label_set_text(label, "Cyber Audio Box");
    lv_obj_center(label);

    // 创建按钮
    lv_obj_t *btn = lv_btn_create(scr);
    lv_obj_align(btn, LV_ALIGN_CENTER, 0, 50);

    lv_obj_t *btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, "Click Me");
    lv_obj_center(btn_label);

    // 释放互斥锁
    bsp_display_unlock();
}

void app_main(void) {
    bsp_board_init();
    bsp_display_start();
    bsp_display_brightness_set(80);

    create_ui();

    // LVGL 已在后台任务中运行，无需手动调用 lv_task_handler()
}
```

---

## 🎯 常用 API 速查表

### 板载初始化
| 函数 | 说明 |
|------|------|
| `bsp_board_init()` | 一键初始化 I2C、IO扩展器、IMU |
| `bsp_i2c_init()` | 仅初始化 I2C（通常不需要单独调用） |
| `bsp_io_expander_init()` | 仅初始化 IO 扩展器 |
| `bsp_imu_init()` | 仅初始化 IMU 传感器 |

### 显示和触摸
| 函数 | 说明 |
|------|------|
| `bsp_display_start()` | 启动显示和 LVGL |
| `bsp_display_brightness_set(percent)` | 设置背光亮度 (0-100) |
| `bsp_display_backlight_on()` | 打开背光 (100%) |
| `bsp_display_backlight_off()` | 关闭背光 (0%) |
| `bsp_display_lock(timeout_ms)` | 获取 LVGL 互斥锁 |
| `bsp_display_unlock()` | 释放 LVGL 互斥锁 |
| `bsp_display_get_input_dev()` | 获取触摸输入设备 |

### IMU 传感器
| 函数 | 说明 |
|------|------|
| `bsp_imu_read(data)` | 读取加速度计和陀螺仪数据 |

### 音频
| 函数 | 说明 |
|------|------|
| `bsp_audio_codec_speaker_init()` | 初始化扬声器（ES8311） |
| `bsp_audio_codec_microphone_init()` | 初始化麦克风（ES7210） |
| `bsp_audio_init(config)` | 初始化 I2S 接口（通常自动调用） |

### 存储
| 函数 | 说明 |
|------|------|
| `bsp_sdcard_mount()` | 挂载 SD 卡到 /sdcard |
| `bsp_sdcard_unmount()` | 卸载 SD 卡 |
| `bsp_spiffs_mount()` | 挂载 SPIFFS 到 /spiffs |
| `bsp_spiffs_unmount()` | 卸载 SPIFFS |

---

## ⚠️ 注意事项

### 1. LVGL 线程安全
LVGL 不是线程安全的，修改 UI 时必须获取互斥锁：

```c
// ✅ 正确
bsp_display_lock(0);
lv_label_set_text(label, "新文本");
bsp_display_unlock();

// ❌ 错误 - 可能导致崩溃
lv_label_set_text(label, "新文本");
```

### 2. 初始化顺序
使用 `bsp_board_init()` 会自动处理依赖关系。如果手动初始化，必须按顺序：

```c
// ✅ 正确顺序
bsp_i2c_init();
bsp_io_expander_init();
bsp_imu_init();
bsp_display_start();

// ❌ 错误 - 会失败
bsp_display_start();  // 此时 IO 扩展器未初始化，无法控制 LCD CS
```

### 3. 内存分配
显示缓冲默认使用 DMA 内存，确保有足够的内部 RAM：

```c
// 在 menuconfig 中配置
Component config → ESP32S3-Specific →
  Support for external RAM → Enable SPIRAM
```

---

## 🔧 常见问题

### Q1: 显示无输出？
1. 检查 `bsp_board_init()` 是否成功
2. 确认调用了 `bsp_display_brightness_set()` 设置亮度
3. 检查 LCD CS 引脚是否正确控制（通过 IO 扩展器）

### Q2: 触摸无响应？
1. 确认调用了 `bsp_display_start()` 而不是手动初始化
2. 检查触摸屏是否正确连接

### Q3: IMU 读取失败？
1. 确认 `bsp_board_init()` 返回成功
2. 检查 IMU 是否正确连接到 I2C 总线
3. 验证 I2C 地址是否正确（默认 0x6A）

### Q4: 音频无声音？
1. 检查功放使能：IO 扩展器控制 PA_EN 引脚
2. 确认音量设置：`esp_codec_dev_set_out_vol(speaker, 60)`
3. 验证音频格式和采样率配置

---

## 📚 更多资源

- **完整 API 文档**: 见 `components/cyber_audio_bsp/include/bsp/cyber_audio_box_bsp.h`
- **测试程序**: 见 `main/bsp_test_main.c`
- **修复说明**: 见 `BSP_FIX_SUMMARY.md`
- **ESP-IDF 文档**: https://docs.espressif.com/projects/esp-idf/

---

**祝开发顺利！** 🎉

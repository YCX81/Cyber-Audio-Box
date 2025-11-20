# Cyber Audio Box 单元测试应用

这是 Cyber Audio Box 项目的独立单元测试应用，基于 ESP-IDF Unity 测试框架。

## 目录

- [快速开始](#快速开始)
- [测试项目](#测试项目)
- [运行测试](#运行测试)
- [自动化测试](#自动化测试)
- [添加新测试](#添加新测试)

---

## 快速开始

### 1. 准备硬件

- Cyber Audio Box 开发板（ESP32-S3）
- USB 数据线
- （可选）SD 卡（用于存储测试）

### 2. 编译和烧录

```bash
cd test-apps/unit-test-app

# 配置项目（可选）
idf.py menuconfig

# 编译
idf.py build

# 烧录并打开串口监视器
idf.py flash monitor
```

### 3. 运行测试

烧录完成后，设备会重启并显示测试菜单：

```
========================================
  Cyber Audio Box Unit Test App
========================================

Here is the test menu, pick your combo:
(1)     "I2C bus init and deinit" [bsp][i2c]
(2)     "I2C bus multiple init" [bsp][i2c]
(3)     "IO Expander initialization" [bsp][io_expander]
(4)     "Board initialization" [bsp][board]
(5)     "Display initialization" [bsp][display]
...
```

**运行方式：**

- 输入数字 `1-N`：运行单个测试用例
- 输入标签 `[bsp]`：运行所有带 `[bsp]` 标签的测试
- 输入 `*`：运行所有测试
- 输入测试名称（带引号）：运行指定名称的测试

---

## 测试项目

### BSP 初始化测试（test_bsp_init.c）

| 测试用例 | 标签 | 说明 |
|---------|------|------|
| I2C bus init and deinit | `[bsp][i2c]` | 测试 I2C 总线的初始化和去初始化 |
| I2C bus multiple init | `[bsp][i2c]` | 测试多次初始化 I2C（应该不会失败） |
| IO Expander initialization | `[bsp][io_expander]` | 测试 PCA9557 IO 扩展器初始化 |
| Board initialization | `[bsp][board]` | 测试板级一次性初始化 |

### 显示和触摸测试（test_bsp_display.c）

| 测试用例 | 标签 | 说明 |
|---------|------|------|
| Display initialization | `[bsp][display]` | 测试显示和 LVGL 初始化 |
| Display backlight control | `[bsp][display]` | 测试背光开关控制 |
| Display brightness control | `[bsp][display]` | 测试背光亮度调节（10%-100%） |
| Display lock and unlock | `[bsp][display]` | 测试 LVGL 线程安全锁 |
| Touch input device get | `[bsp][display][touch]` | 测试触摸输入设备获取 |

### 存储测试（test_bsp_storage.c）

| 测试用例 | 标签 | 说明 |
|---------|------|------|
| SPIFFS mount and unmount | `[bsp][storage][spiffs]` | 测试 SPIFFS 挂载/卸载 |
| SPIFFS file read/write | `[bsp][storage][spiffs]` | 测试 SPIFFS 文件读写 |
| SD card mount and unmount | `[bsp][storage][sdcard]` | 测试 SD 卡挂载/卸载（需要插卡） |
| SD card file read/write | `[bsp][storage][sdcard]` | 测试 SD 卡文件读写（需要插卡） |

### IMU 传感器测试（test_bsp_imu.c）

| 测试用例 | 标签 | 说明 |
|---------|------|------|
| IMU sensor initialization | `[bsp][imu]` | 测试 QMI8658 IMU 传感器初始化 |
| IMU sensor data read | `[bsp][imu]` | 测试 IMU 数据读取和合理性验证 |
| IMU sensor continuous read | `[bsp][imu]` | 测试连续读取 10 个样本 |
| IMU gyro at rest | `[bsp][imu]` | 测试静止状态陀螺仪接近 0 |

### 电源管理测试（test_bsp_power.c）

| 测试用例 | 标签 | 说明 |
|---------|------|------|
| deep sleep wakeup test | `[bsp][power][multi_stage]` | 多阶段：深度睡眠 + 唤醒原因检查 |
| software reset test | `[bsp][power][multi_stage]` | 多阶段：软件重启 + 重启原因检查 |
| Light sleep test | `[bsp][power]` | 测试轻度睡眠（1秒） |

---

## 运行测试

### 方法 1：交互式运行

在串口监视器中：

```bash
# 运行所有 BSP 测试
[bsp]

# 运行所有显示相关测试
[display]

# 运行所有存储测试
[storage]

# 运行所有测试
*
```

### 方法 2：运行特定测试

```bash
# 运行第 5 个测试
5

# 运行特定名称的测试
"Display initialization"
```

### 方法 3：多阶段测试

对于多阶段测试（如深度睡眠测试），需要分两步运行：

```
Running deep sleep wakeup test...
deep sleep wakeup test
        (1)     "trigger_deepsleep"
        (2)     "check_deepsleep_reset_reason"

# 第一次运行：输入 1
1

# 设备会进入深度睡眠并自动唤醒
# 唤醒后重新选择该测试，然后输入 2
2
```

---

## 自动化测试

### 使用 pytest（推荐用于 CI/CD）

#### 安装依赖

```bash
pip install pytest pytest-embedded pytest-embedded-serial-esp pytest-embedded-idf
```

#### 运行测试

```bash
cd test-apps/unit-test-app

# 运行所有测试
pytest --target esp32s3

# 运行特定测试
pytest --target esp32s3 -k test_bsp_init_tests

# 详细日志输出
pytest --target esp32s3 -s
```

#### CI/CD 集成

在 `.github/workflows` 或 `.gitlab-ci.yml` 中：

```yaml
test-bsp:
  stage: test
  script:
    - cd test-apps/unit-test-app
    - idf.py build
    - pytest --target esp32s3 --junit-xml=test_results.xml
  artifacts:
    reports:
      junit: test-apps/unit-test-app/test_results.xml
```

---

## 添加新测试

### 1. 在组件中添加测试

在 `components/cyber_audio_bsp/test/` 目录下创建新的测试文件：

```c
// components/cyber_audio_bsp/test/test_new_feature.c

#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"

TEST_CASE("my new test", "[bsp][new_feature]")
{
    // 测试代码
    TEST_ASSERT_EQUAL(expected, actual);
}
```

### 2. 测试会自动被发现

Unity 框架会自动扫描所有 `TEST_CASE`，无需修改任何其他文件。

### 3. 重新编译

```bash
idf.py build flash monitor
```

新测试会出现在测试菜单中。

---

## 测试输出示例

### 成功的测试

```
Running I2C bus init and deinit...
I (1234) bsp_test_init: I2C bus initialized successfully
I (1240) bsp_test_init: I2C handle obtained: 0x3fca1234
I (1350) bsp_test_init: I2C bus deinitialized successfully

I2C bus init and deinit - PASS

Test ran in 150ms
```

### 跳过的测试

```
Running SD card mount and unmount...
W (2345) bsp_test_storage: SD card mount failed (is SD card inserted?): ESP_ERR_TIMEOUT

SD card mount and unmount - IGNORED
Reason: SD card not present or mount failed
```

### 失败的测试

```
Running IMU gyro at rest...
E (3456) bsp_test_imu: Gyro at rest: X=1.234, Y=0.123, Z=0.089 rad/s

ASSERTION FAILED: Expected 0.000 +/- 0.500, got 1.234
File: test_bsp_imu.c:123

IMU gyro at rest - FAIL

Test ran in 1050ms
```

---

## 硬件要求

某些测试需要特定硬件才能运行：

| 测试 | 硬件要求 | 不满足时的行为 |
|------|---------|--------------|
| Display tests | 连接显示屏 | 初始化失败，测试 FAIL |
| SD card tests | 插入 SD 卡 | 自动跳过（IGNORED） |
| IMU tests | IMU 传感器连接 | 自动跳过（IGNORED） |
| I2C tests | I2C 设备连接 | 部分测试可能失败 |

---

## 故障排除

### 问题：测试菜单不出现

- 检查串口连接和波特率（默认 115200）
- 尝试按 Enter 键触发菜单
- 检查设备是否正确烧录

### 问题：某些测试一直 FAIL

- 检查硬件连接（显示、SD 卡、IMU 等）
- 查看日志确定具体失败原因
- 某些测试可能需要特定硬件状态（如 IMU 需要静止）

### 问题：多阶段测试无法完成

- 确保按顺序运行所有阶段
- 设备重启后需要重新选择测试并运行下一阶段
- 查看日志确认每个阶段是否成功触发

---

## 更多信息

- [ESP-IDF Unity 测试指南](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/api-guides/unit-tests.html)
- [Cyber Audio Box BSP 文档](../../components/cyber_audio_bsp/README.md)
- [问题反馈](../../README.md#support)

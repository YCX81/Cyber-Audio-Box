# ESP-BSP 编码规范指南

本文档定义了 Cyber Audio Box BSP 组件的编码规范，遵循 [ESP-IDF 官方代码风格指南](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/contribute/style-guide.html) 和 [ESP-BSP 官方仓库](https://github.com/espressif/esp-bsp) 的编写风格。

---

## 1. 代码格式规范

### 1.1 缩进与行长度

| 规则 | 要求 |
|------|------|
| 缩进 | **4 个空格**，禁止使用 Tab |
| 行长度 | 最大 **120 字符** |
| 行尾 | Unix 风格 (**LF**)，禁止 CRLF |
| 尾随空格 | 禁止行尾空格 |

### 1.2 空格规则

```c
// 关键字后有空格
if (condition) {        // ✓ 正确
if(condition) {         // ✗ 错误

// 二元运算符周围有空格
int a = b + c;          // ✓ 正确
int a=b+c;              // ✗ 错误

// 乘除法空格可选
int a = b*c + d/e;      // ✓ 可接受
int a = b * c + d / e;  // ✓ 也可以

// 成员访问无空格
obj.member              // ✓ 正确
ptr->member             // ✓ 正确
obj . member            // ✗ 错误
```

### 1.3 大括号规则

```c
// 函数定义：左大括号单独一行
void function_name(void)
{
    // 函数体
}

// 控制结构：左大括号同一行
if (condition) {
    // 代码块
} else {
    // 代码块
}

for (int i = 0; i < n; i++) {
    // 代码块
}
```

### 1.4 垂直空行

```c
void function_a(void)
{
    // 函数开头无空行
    int x = 0;
    // ...
    // 函数结尾无空行
}
                            // 函数之间一个空行
void function_b(void)
{
    // ...
}
```

---

## 2. 命名规范

### 2.1 变量命名

| 类型 | 格式 | 示例 |
|------|------|------|
| 局部变量 | snake_case | `int buffer_size;` |
| 静态变量 | `s_` 前缀 | `static int s_count;` |
| 全局变量 | 组件前缀 | `esp_vfs_t g_vfs;` |

```c
// 静态变量必须使用 s_ 前缀
static i2c_master_bus_handle_t s_i2c_handle = NULL;
static bool s_initialized = false;
```

### 2.2 函数命名

| 类型 | 格式 | 示例 |
|------|------|------|
| 公共函数 | 组件前缀 | `bsp_i2c_init()`, `esp_vfs_register()` |
| 静态函数 | 无前缀或模块前缀 | `static void init_gpio(void)` |

```c
// 公共 API 必须有组件前缀
esp_err_t bsp_i2c_init(void);
esp_err_t bsp_display_start(void);

// 仅在单文件使用的函数必须声明为 static
static void configure_pins(void);
```

### 2.3 类型命名

| 类型 | 格式 | 示例 |
|------|------|------|
| typedef 结构体 | snake_case + `_t` | `bsp_imu_data_t` |
| typedef 枚举 | snake_case + `_t` | `bsp_button_t` |
| 枚举值 | 大写 + 模块前缀 | `BSP_BUTTON_MAIN` |

```c
// 枚举定义
typedef enum {
    BSP_BUTTON_MAIN = 0,
    BSP_BUTTON_BACK,
    BSP_BUTTON_NUM
} bsp_button_t;

// 结构体定义
typedef struct {
    float acc_x;
    float acc_y;
    float acc_z;
} bsp_imu_data_t;
```

### 2.4 宏命名

| 类型 | 格式 | 示例 |
|------|------|------|
| 能力宏 | `BSP_CAPS_<FEATURE>` | `BSP_CAPS_DISPLAY` |
| 引脚宏 | `BSP_<SUBSYSTEM>_<PIN>` | `BSP_I2C_SCL` |
| 配置宏 | `BSP_<SUBSYSTEM>_<CONFIG>` | `BSP_I2C_NUM` |

---

## 3. 头文件规范

### 3.1 Include 顺序（6 层）

```c
/* 1. C 标准库头文件（尖括号） */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

/* 2. POSIX 标准头文件 */
#include <sys/stat.h>

/* 3. ESP-IDF 通用头文件 */
#include "sdkconfig.h"
#include "esp_err.h"
#include "esp_log.h"

/* 4. ESP-IDF 驱动头文件 */
#include "driver/gpio.h"
#include "driver/i2c_master.h"

/* 5. 其他组件/第三方库头文件 */
#include "lvgl.h"
#include "esp_codec_dev.h"

/* 6. 本项目/组件私有头文件 */
#include "bsp/config.h"
#include "bsp/display.h"
```

### 3.2 头文件结构模板

```c
/*
 * SPDX-FileCopyrightText: 2022-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ESP BSP: CYBER_AUDIO_BOX
 */

#pragma once

/* ========== Includes ========== */
#include <stdint.h>
#include "sdkconfig.h"
#include "driver/gpio.h"
#include "bsp/config.h"

/* ========== 宏定义 ========== */
#define BSP_CAPS_DISPLAY 1
#define BSP_I2C_SCL (GPIO_NUM_2)

/* ========== C++ 兼容性 (关键位置!) ========== */
#ifdef __cplusplus
extern "C" {
#endif

/* ========== 类型定义 ========== */
typedef struct {
    float acc_x;
    float acc_y;
    float acc_z;
} bsp_imu_data_t;

/* ========== 函数声明 ========== */
esp_err_t bsp_i2c_init(void);

#ifdef __cplusplus
}
#endif
```

### 3.3 关键规则

| 规则 | 说明 |
|------|------|
| 头文件保护 | 使用 `#pragma once` |
| `extern "C"` 位置 | **必须** 在宏定义之后、类型/函数声明之前 |
| 尖括号 vs 引号 | 系统头文件用 `<>`，项目头文件用 `""` |

---

## 4. 注释规范

### 4.1 注释风格

```c
// 单行注释使用双斜杠（推荐）
int count = 0;  // 行尾注释

/*
 * 多行注释使用块注释
 * 每行以星号开头
 */
```

### 4.2 禁止事项

```c
// ✗ 禁止：作者和日期信息（使用 git 历史）
// Author: John Doe
// Date: 2025-01-01

// ✗ 禁止：用注释禁用代码（应删除或使用 TODO）
// old_function();

// ✓ 正确：使用 TODO 说明
// TODO: Remove this after refactoring (IDF-1234)
```

### 4.3 Doxygen 文档

```c
/**
 * @brief Initialize I2C driver
 *
 * This function initializes the I2C bus used by codec, touch controller,
 * IO expander and IMU sensor.
 *
 * @note Call this function before using any I2C-based peripheral.
 *
 * @param[in] config I2C configuration, NULL for defaults
 * @param[out] handle Pointer to store the bus handle
 *
 * @return
 *      - ESP_OK                On success
 *      - ESP_ERR_INVALID_ARG   Invalid argument
 *      - ESP_FAIL              Driver installation error
 */
esp_err_t bsp_i2c_init(const i2c_config_t *config, i2c_master_bus_handle_t *handle);
```

### 4.4 结构体成员注释

```c
typedef struct {
    float acc_x;   /*!< Accelerometer X-axis (g) */
    float acc_y;   /*!< Accelerometer Y-axis (g) */
    float acc_z;   /*!< Accelerometer Z-axis (g) */
} bsp_imu_data_t;
```

---

## 5. 断言与错误处理

### 5.1 assert 使用规则

```c
// ✓ 正确：用于不可恢复的逻辑错误
assert(ptr != NULL);
assert(index < ARRAY_SIZE);

// ✗ 错误：assert 中有副作用
assert(init_hardware() == ESP_OK);  // 副作用!

// ✓ 正确：分离操作和断言
esp_err_t ret = init_hardware();
assert(ret == ESP_OK);
```

### 5.2 错误处理宏

```c
#define BSP_ERROR_CHECK_RETURN_ERR(x) do {      \
    esp_err_t err = (x);                         \
    if (err != ESP_OK) {                         \
        return err;                              \
    }                                            \
} while(0)

#define BSP_ERROR_CHECK_RETURN_NULL(x) do {     \
    if ((x) != ESP_OK) {                         \
        return NULL;                             \
    }                                            \
} while(0)
```

### 5.3 避免未使用变量警告

```c
esp_err_t ret = some_function();
assert(ret == ESP_OK);
(void)ret;  // 防止 release 模式下的未使用警告
```

---

## 6. Doxygen 分组规范

### 6.1 分组定义

```c
/** @defgroup g01_i2c I2C
 *  @brief I2C BSP API
 *  @note I2C bus is shared with codec, IO expander and IMU
 *  @{
 */

#define BSP_I2C_SCL (GPIO_NUM_2)
#define BSP_I2C_SDA (GPIO_NUM_1)

esp_err_t bsp_i2c_init(void);
esp_err_t bsp_i2c_deinit(void);

/** @} */  // end of g01_i2c
```

### 6.2 分组编号

| 编号 | 子系统 |
|------|--------|
| g01 | I2C |
| g02 | Storage (SPIFFS, SD Card) |
| g03 | Audio |
| g04 | Display and Touch |
| g05 | Buttons |
| g06 | IO Expander |
| g07 | IMU Sensor |
| g08 | Camera |

---

## 7. CMake 规范

### 7.1 格式规则

| 规则 | 要求 |
|------|------|
| 缩进 | 4 个空格 |
| 行长度 | 最大 120 字符 |
| 命令/函数 | 小写 + 下划线 |
| 全局变量 | 大写 |

### 7.2 示例

```cmake
idf_component_register(
    SRCS
        "cyber_audio_box_bsp.c"
    INCLUDE_DIRS
        "include"
    REQUIRES
        driver
        esp_lcd
    PRIV_REQUIRES
        esp_timer
)
```

---

## 8. 常见错误

### 8.1 extern "C" 位置错误

```c
// ✗ 错误：函数声明在 extern "C" 之外
esp_err_t bsp_io_expander_init(void);

#ifdef __cplusplus
extern "C" {
#endif
// ...
#ifdef __cplusplus
}
#endif

// ✓ 正确：所有声明在 extern "C" 内部
#ifdef __cplusplus
extern "C" {
#endif

esp_err_t bsp_io_expander_init(void);
// ...

#ifdef __cplusplus
}
#endif
```

### 8.2 缩进错误

```c
// ✗ 错误：使用 Tab
if (condition) {
→   code;  // Tab 缩进
}

// ✓ 正确：使用 4 空格
if (condition) {
    code;  // 4 空格缩进
}
```

### 8.3 静态变量命名错误

```c
// ✗ 错误：缺少 s_ 前缀
static int count = 0;

// ✓ 正确：使用 s_ 前缀
static int s_count = 0;
```

---

## 9. 代码格式化工具

ESP-IDF 使用 **Astyle** 进行自动格式化。

### 配置文件

项目使用 `tools/ci/astyle-rules.yml` 配置。

### Pre-commit 集成

```bash
# 安装 pre-commit
pip install pre-commit
pre-commit install

# 手动运行格式化
pre-commit run --all-files
```

---

## 10. 参考资料

- [ESP-IDF 代码风格指南](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/contribute/style-guide.html)
- [ESP-IDF 代码文档规范](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/contribute/documenting-code.html)
- [ESP-BSP 官方仓库](https://github.com/espressif/esp-bsp)
- [Doxygen 手册](https://www.doxygen.nl/manual/)
- [Conventional Commits](https://www.conventionalcommits.org/)

# Cyber Audio Box 测试指南

本文档介绍如何为 Cyber Audio Box 项目编写和运行单元测试。

## 目录

- [测试架构](#测试架构)
- [快速开始](#快速开始)
- [组件级测试](#组件级测试)
- [独立测试应用](#独立测试应用)
- [编写测试用例](#编写测试用例)
- [高级测试技术](#高级测试技术)
- [CI/CD 集成](#cicd-集成)

---

## 测试架构

Cyber Audio Box 采用 **双层测试架构**：

### 1. 组件级测试（Component Tests）

- **位置**：`components/cyber_audio_bsp/test/`
- **目的**：测试 BSP 组件的各个功能模块
- **优势**：与组件代码在一起，便于维护
- **使用场景**：开发过程中快速验证组件功能

### 2. 独立测试应用（Test App）

- **位置**：`test-apps/unit-test-app/`
- **目的**：集成测试，验证组件间交互
- **优势**：独立配置，可用于 CI/CD
- **使用场景**：完整的系统测试，自动化测试

---

## 快速开始

### 运行独立测试应用（推荐）

```bash
# 1. 进入测试应用目录
cd test-apps/unit-test-app

# 2. 编译、烧录并监视输出
idf.py build flash monitor

# 3. 在串口监视器中运行测试
# 按 Enter 显示测试菜单
# 输入 '*' 运行所有测试
# 或输入测试编号/标签运行特定测试
```

### 在主应用中运行组件测试

```bash
# 1. 在项目根目录
cd /path/to/Cyber_Audio_Box

# 2. 配置启用测试
idf.py menuconfig
# 导航到 Component config -> Unity unit testing library -> Enable
# 或者确保 CONFIG_UNITY_ENABLE_IDF_TEST_RUNNER=y

# 3. 编译并运行
idf.py build flash monitor
```

---

## 组件级测试

### 测试文件结构

```
components/cyber_audio_bsp/
├── cyber_audio_box_bsp.c       # 源代码
├── include/
│   └── bsp/
│       └── cyber_audio_box_bsp.h
└── test/                       # 测试目录
    ├── CMakeLists.txt          # 测试组件配置
    ├── test_bsp_init.c         # BSP 初始化测试
    ├── test_bsp_display.c      # 显示测试
    ├── test_bsp_storage.c      # 存储测试
    ├── test_bsp_imu.c          # IMU 测试
    └── test_bsp_power.c        # 电源测试
```

### 测试用例分类

| 文件 | 功能模块 | 测试标签 |
|------|---------|---------|
| `test_bsp_init.c` | I2C、IO 扩展器、板级初始化 | `[bsp][i2c]` `[bsp][io_expander]` `[bsp][board]` |
| `test_bsp_display.c` | 显示、触摸、背光、LVGL | `[bsp][display]` `[bsp][touch]` |
| `test_bsp_storage.c` | SPIFFS、SD 卡 | `[bsp][storage][spiffs]` `[bsp][storage][sdcard]` |
| `test_bsp_imu.c` | IMU 传感器 | `[bsp][imu]` |
| `test_bsp_power.c` | 睡眠、重启、电源管理 | `[bsp][power]` `[bsp][power][multi_stage]` |

---

## 独立测试应用

详细信息请参阅 [test-apps/unit-test-app/README.md](test-apps/unit-test-app/README.md)

### 快速运行

```bash
cd test-apps/unit-test-app
idf.py build flash monitor
```

### 自动化测试

```bash
# 安装依赖
pip install pytest pytest-embedded pytest-embedded-serial-esp pytest-embedded-idf

# 运行测试
pytest --target esp32s3
```

---

## 编写测试用例

### 1. 常规测试用例

```c
#include "unity.h"
#include "bsp/cyber_audio_box_bsp.h"

TEST_CASE("测试名称", "[标签1][标签2]")
{
    // 准备
    esp_err_t ret;

    // 执行
    ret = bsp_i2c_init();

    // 验证
    TEST_ASSERT_EQUAL(ESP_OK, ret);

    // 清理
    bsp_i2c_deinit();
}
```

### 2. 多阶段测试用例

用于需要重启或睡眠的测试场景：

```c
#include "unity.h"
#include "esp_sleep.h"

// 第一阶段：触发动作
static void stage1_trigger_action(void)
{
    ESP_LOGI(TAG, "Triggering deep sleep");
    esp_sleep_enable_timer_wakeup(2 * 1000000);
    esp_deep_sleep_start();
}

// 第二阶段：验证结果
static void stage2_check_result(void)
{
    ESP_LOGI(TAG, "Checking wakeup reason");
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    TEST_ASSERT_EQUAL(ESP_SLEEP_WAKEUP_TIMER, cause);
}

// 注册多阶段测试
TEST_CASE_MULTIPLE_STAGES("deep sleep test", "[bsp][power][multi_stage]",
                          stage1_trigger_action,
                          stage2_check_result);
```

**运行方式：**
1. 选择测试，运行阶段 1
2. 设备重启/唤醒后，再次选择测试，运行阶段 2

### 3. 多设备测试用例

用于需要多个 ESP32 设备配合的测试：

```c
#include "unity.h"
#include "driver/gpio.h"

void master_test(void)
{
    gpio_set_direction(GPIO_NUM_5, GPIO_MODE_INPUT);
    unity_wait_for_signal("slave ready");
    int level = gpio_get_level(GPIO_NUM_5);
    TEST_ASSERT_EQUAL(1, level);
}

void slave_test(void)
{
    gpio_set_direction(GPIO_NUM_5, GPIO_MODE_OUTPUT);
    gpio_set_level(GPIO_NUM_5, 1);
    unity_send_signal("slave ready");
}

TEST_CASE_MULTIPLE_DEVICES("gpio communication test", "[gpio][multi_device]",
                           master_test,
                           slave_test);
```

### 4. Unity 断言宏

```c
// 相等性断言
TEST_ASSERT_EQUAL(expected, actual);
TEST_ASSERT_EQUAL_STRING("hello", str);
TEST_ASSERT_EQUAL_FLOAT(3.14, pi, 0.01);  // 允许误差 0.01

// 范围断言
TEST_ASSERT_INT_WITHIN(delta, expected, actual);
TEST_ASSERT_FLOAT_WITHIN(delta, expected, actual);

// 布尔断言
TEST_ASSERT_TRUE(condition);
TEST_ASSERT_FALSE(condition);

// 空指针断言
TEST_ASSERT_NOT_NULL(ptr);
TEST_ASSERT_NULL(ptr);

// 消息断言
TEST_ASSERT_MESSAGE(condition, "custom error message");

// 跳过测试
TEST_IGNORE_MESSAGE("Hardware not available");

// 失败
TEST_FAIL_MESSAGE("Should not reach here");
```

---

## 高级测试技术

### 1. 针对特定芯片的测试

```c
#if !TEMPORARY_DISABLED_FOR_TARGETS(ESP32, ESP8266)
TEST_CASE("ESP32-S3 specific test", "[bsp]")
{
    // 仅在非 ESP32/ESP8266 上运行
}
#endif

#if !DISABLED_FOR_TARGETS(ESP32C3)
TEST_CASE("test for chips with specific feature", "[bsp]")
{
    // 永久禁用 ESP32-C3
}
#endif
```

### 2. 条件编译测试

```c
#if BSP_CONFIG_NO_GRAPHIC_LIB == 0
TEST_CASE("display test", "[bsp][display]")
{
    // 仅在启用图形库时运行
}
#else
TEST_CASE("display test disabled", "[bsp][display]")
{
    TEST_IGNORE_MESSAGE("Display support is disabled");
}
#endif
```

### 3. 测试前后钩子

```c
void setUp(void)
{
    // 每个测试用例运行前执行
    ESP_LOGI(TAG, "Test setup");
}

void tearDown(void)
{
    // 每个测试用例运行后执行
    ESP_LOGI(TAG, "Test cleanup");
}
```

### 4. 测试超时

Unity 测试默认有 30 秒超时，可以在测试中使用：

```c
TEST_CASE("long running test", "[bsp][slow]")
{
    // 对于需要较长时间的测试
    for (int i = 0; i < 100; i++) {
        // 定期调用 vTaskDelay 避免看门狗超时
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
```

---

## CI/CD 集成

### GitHub Actions 示例

```yaml
name: Run Unit Tests

on: [push, pull_request]

jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v3

      - name: Setup ESP-IDF
        uses: espressif/esp-idf-ci-action@v1
        with:
          esp_idf_version: v5.3
          target: esp32s3

      - name: Build Test App
        run: |
          cd test-apps/unit-test-app
          idf.py build

      - name: Run Tests on Hardware
        run: |
          cd test-apps/unit-test-app
          pytest --target esp32s3 --junit-xml=test_results.xml

      - name: Publish Test Results
        uses: EnricoMi/publish-unit-test-result-action@v2
        if: always()
        with:
          files: test-apps/unit-test-app/test_results.xml
```

### GitLab CI 示例

```yaml
test:unit-tests:
  stage: test
  image: espressif/idf:v5.3
  tags:
    - esp32s3
  script:
    - cd test-apps/unit-test-app
    - idf.py build
    - pytest --target esp32s3 --junit-xml=test_results.xml
  artifacts:
    reports:
      junit: test-apps/unit-test-app/test_results.xml
    paths:
      - test-apps/unit-test-app/build/
    expire_in: 1 week
```

---

## 测试最佳实践

### 1. 测试命名

- ✅ 好的命名：`I2C bus init and deinit`
- ❌ 不好的命名：`test1`, `it works`

### 2. 测试标签

- 使用有意义的标签：`[bsp]`, `[display]`, `[storage]`
- 添加特殊标签：`[multi_stage]`, `[multi_device]`, `[slow]`
- 便于批量运行：`[bsp]` 运行所有 BSP 测试

### 3. 测试独立性

- 每个测试应该独立运行
- 不依赖其他测试的执行顺序
- 清理所有分配的资源

### 4. 硬件依赖

- 检测硬件是否存在，不存在时跳过测试
```c
if (ret != ESP_OK) {
    TEST_IGNORE_MESSAGE("Hardware not available");
    return;
}
```

### 5. 日志输出

- 使用 `ESP_LOGI/W/E` 输出测试信息
- 帮助调试和理解测试行为

---

## 故障排除

### 编译错误

```bash
# 确保 Unity 组件被包含
idf.py menuconfig
# Component config -> Unity unit testing library -> Enable
```

### 测试未被发现

- 检查测试文件是否在 `test/` 目录下
- 检查测试文件名是否以 `test_` 开头
- 检查 `CMakeLists.txt` 中的 `REQUIRES unity`

### 测试运行失败

- 查看详细日志确定失败原因
- 检查硬件连接
- 检查测试前提条件（如 SD 卡插入）

---

## 更多资源

- [ESP-IDF Unity 测试文档](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/api-guides/unit-tests.html)
- [Unity 测试框架](http://www.throwtheswitch.org/unity)
- [Pytest Embedded 文档](https://docs.espressif.com/projects/pytest-embedded/en/latest/)
- [测试应用 README](test-apps/unit-test-app/README.md)

---

## 贡献测试

欢迎贡献新的测试用例！请遵循以下步骤：

1. 在 `components/cyber_audio_bsp/test/` 中添加测试文件
2. 使用清晰的测试名称和标签
3. 添加必要的日志输出
4. 处理硬件不可用的情况
5. 提交 Pull Request

测试是保证代码质量的重要手段，感谢你的贡献！

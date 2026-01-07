---
name: commit
description: 提交代码更改，自动生成符合规范的提交信息
---

# Commit Skill

提交代码更改，自动生成符合规范的提交信息。

## 使用方法

- `/commit` - 自动分析更改并生成提交信息
- `/commit <描述>` - 使用提供的描述作为提交信息参考

## 提交规范

遵循 [Conventional Commits](https://www.conventionalcommits.org/) 规范：

### 提交类型

| 类型 | 说明 | 示例 |
|------|------|------|
| `feat` | 新功能 | `feat(display): add brightness control API` |
| `fix` | Bug 修复 | `fix(audio): resolve speaker init failure` |
| `docs` | 文档更新 | `docs: update API documentation` |
| `style` | 代码格式化 | `style: format code with astyle` |
| `refactor` | 代码重构 | `refactor(bsp): simplify I2C initialization` |
| `test` | 测试相关 | `test: add IMU sensor unit tests` |
| `chore` | 构建/工具 | `chore: update pre-commit config` |
| `perf` | 性能优化 | `perf(camera): optimize frame capture` |
| `remove` | 删除功能/文件 | `remove: delete unused legacy code` |

### 格式规范

```
<type>(<scope>): <description>

[optional body]

[optional footer]
```

### 规则

1. **类型必填**：必须是上述类型之一
2. **scope 可选**：模块名称，如 `display`, `audio`, `bsp`, `imu`, `camera`
3. **描述**：简短描述，使用英文，小写开头，不加句号
4. **正文**：详细说明（可选），解释 what 和 why
5. **禁止**：不包含 "Claude"、"AI"、"Generated" 等字样

### 示例

```
feat(bsp): add performance monitoring task

- Add CPU usage calculation per core
- Add memory statistics reporting
- Add task list with stack watermark
```

```
fix(audio): correct speaker init error handling

Replace BSP_ERROR_CHECK_RETURN_ERR with proper NULL return
for codec init functions that return handles.
```

## 执行流程

1. 运行 `git status` 查看更改
2. 运行 `git diff` 分析更改内容
3. 根据更改类型确定 commit type
4. 生成符合规范的提交信息
5. 执行 `git add -A && git commit`
6. 验证提交成功

## 注意事项

- 不要提交包含敏感信息的文件（.env, credentials 等）
- 大型更改应拆分为多个小提交
- 提交前确保代码通过 pre-commit 检查

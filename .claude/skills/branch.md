---
name: branch
description: 分支管理命令，遵循 ESP-IDF 官方工作流规范
---

# Branch Skill

分支管理命令，遵循 ESP-IDF 官方工作流规范。

## 使用方法

- `/branch` - 显示当前分支状态和最近提交
- `/branch new <type>/<name>` - 创建新功能分支
- `/branch merge` - 合并当前分支到 main
- `/branch delete` - 删除当前分支

## 分支类型

| 类型 | 用途 | 示例 |
|------|------|------|
| `feat` | 新功能 | `feat/camera-timer` |
| `fix` | Bug修复 | `fix/lvgl-lock` |
| `refactor` | 重构 | `refactor/lvgl-timer-camera` |
| `docs` | 文档 | `docs/api-guide` |
| `test` | 测试 | `test/camera-preview` |

## 执行流程

### `/branch` (查看状态)

```bash
git branch -v
git log --oneline -5
```

### `/branch new <type>/<name>`

1. 检查工作区是否干净
   ```bash
   git status --porcelain
   ```
2. 如有未提交更改，提示用户处理
3. 创建并切换到新分支
   ```bash
   git checkout -b <type>/<name>
   ```
4. 显示当前分支确认

### `/branch merge`

1. 确认当前不在 main 分支
2. 获取当前分支名
   ```bash
   git branch --show-current
   ```
3. 切换到 main
   ```bash
   git checkout main
   ```
4. 执行合并
   ```bash
   git merge <feature-branch> --no-ff
   ```
5. 验证合并结果
   ```bash
   git log --oneline -3
   ```

### `/branch delete`

1. 确认当前在 main 分支
2. 确认目标分支已合并
   ```bash
   git branch --merged
   ```
3. 删除分支
   ```bash
   git branch -d <branch-name>
   ```

## 注意事项

- 创建分支前确保工作区干净
- 合并前确保分支功能已测试
- 使用 `--no-ff` 保留合并记录
- 删除分支前确认已合并到 main
- 不要强制删除 (`-D`) 未合并的分支，除非确认不需要

## 紧急回滚

如果合并后发现问题：

```bash
# 方案 A: 取消合并（推荐，保留历史）
git revert -m 1 <merge_commit>

# 方案 B: 硬回滚（仅限本地未推送）
git reset --hard <commit_before_merge>
```

## 参考

- [ESP-IDF Contributions Guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/contribute/index.html)
- [ESP-IDF Git Workflow](https://espressif.github.io/esp32-c3-book-en/chapter_4/4.1/4.1.2.html)

# Git 工作流规范

本文档定义项目的 Git 分支管理和开发工作流，遵循 ESP-IDF 官方工作流规范。

## 概述

```
main (稳定主分支)
  │
  ├── feat/*      (功能开发分支)
  ├── fix/*       (Bug修复分支)
  ├── refactor/*  (重构分支)
  ├── docs/*      (文档分支)
  └── test/*      (测试分支)
```

## 分支策略

### 主分支 (main)

- 始终保持稳定可编译状态
- 所有功能分支最终合并到此
- 禁止直接在 main 上开发

### 功能分支

| 前缀 | 用途 | 示例 |
|------|------|------|
| `feat/` | 新功能开发 | `feat/camera-timer` |
| `fix/` | Bug 修复 | `fix/lvgl-lock-timeout` |
| `refactor/` | 代码重构 | `refactor/lvgl-timer-camera` |
| `docs/` | 文档更新 | `docs/api-reference` |
| `test/` | 测试相关 | `test/camera-preview` |

### 命名规范

```
<type>/<short-description>
```

- 使用小写字母
- 单词间用连字符 `-` 分隔
- 保持简短但有描述性

## 开发流程 SOP

### 1. 创建功能分支

```bash
# 确保工作区干净
git status

# 从 main 创建新分支
git checkout main
git checkout -b feat/my-feature
```

### 2. 开发与提交

```bash
# 进行开发...

# 提交更改（遵循 commit 规范）
git add -A
git commit -m "feat(scope): add feature description"
```

**提交规范**：遵循 [Conventional Commits](https://www.conventionalcommits.org/) 规范

### 3. 本地测试

在合并前确保：

- [ ] 代码编译通过
- [ ] 功能测试正常
- [ ] 无新增编译警告

### 4. 合并到 main

```bash
# 切换到 main
git checkout main

# 合并功能分支（保留合并记录）
git merge feat/my-feature --no-ff

# 验证合并结果
git log --oneline -5
```

### 5. 清理分支

```bash
# 删除已合并的功能分支
git branch -d feat/my-feature
```

## 紧急回滚流程

### 场景：合并后发现严重问题

#### 方案 A: Git Revert（推荐）

保留完整历史，安全回滚：

```bash
# 查找合并提交
git log --oneline

# 回滚合并（-m 1 表示保留 main 分支状态）
git revert -m 1 <merge_commit_hash>
```

#### 方案 B: Git Reset（谨慎使用）

仅限本地未推送的情况：

```bash
# 硬回滚到合并前
git reset --hard <commit_before_merge>
```

> **警告**：`git reset --hard` 会丢失未提交的更改！

## 常用命令速查

| 操作 | 命令 |
|------|------|
| 查看所有分支 | `git branch -a` |
| 查看当前分支 | `git branch --show-current` |
| 切换分支 | `git checkout <branch>` |
| 创建并切换 | `git checkout -b <branch>` |
| 删除本地分支 | `git branch -d <branch>` |
| 查看合并历史 | `git log --graph --oneline` |
| 查看已合并分支 | `git branch --merged` |

## 最佳实践

1. **小步提交**：每个提交只做一件事
2. **频繁合并**：避免长期分支偏离 main
3. **先测后合**：合并前确保功能正常
4. **保留历史**：使用 `--no-ff` 保留合并记录
5. **及时清理**：合并后删除功能分支

## 参考资源

- [ESP-IDF Contributions Guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/contribute/index.html)
- [ESP-IDF Git Workflow](https://espressif.github.io/esp32-c3-book-en/chapter_4/4.1/4.1.2.html)
- [ESP-BSP GitHub](https://github.com/espressif/esp-bsp)
- [Conventional Commits](https://www.conventionalcommits.org/)

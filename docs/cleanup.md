# 清理与重置指南

> 语言：**中文** | [English](./cleanup.en.md)

本文档聚焦两个问题：

1. **这个项目为什么会越来越大**
2. **如何安全地清理、重置、回收空间**

---

## 1. 什么最占空间

通常主要来自下面几类目录 / 文件：

### `iso/`

这里通常存放：

- Android / Linux / Windows 安装 ISO
- 已下载的 IMG / QCOW2 / VMDK / VHDX
- 驱动盘
- 压缩包（如 `.zip`）

这些文件经常会有 **几百 MB 到几 GB**。

### `.andvm/instances/*/disks/`

这里是实例的虚拟磁盘。

例如：

```text
.andvm/instances/android/disks/system.img
```

### `.andvm/backups/` / `.andvm/snapshots/` / `.andvm/templates/` / `.andvm/exports/`

这些目录可能包含：

- 备份
- 快照
- 模板（金盘）
- 导出包

如果长期使用，它们累计会非常大。

### `.build/`

Qt 桌面端的构建产物。

### `.venv` / `venv` / `.uv`

仓库内本地 Python / uv 环境目录。

---

## 2. 先分清“看起来大”和“实际占用大”

虚拟磁盘经常是 **稀疏文件（sparse file）**。

这意味着：

- `ls -lh` 看起来可能是 `16G`
- 但 `du -sh` 实际占用可能远小于这个值

建议配合查看：

```bash
# 看实际占用
du -sh .

# 看表面大小
du --apparent-size -sh .

# 看哪些目录大
du -sh iso .andvm .build 2>/dev/null

# 看大文件
find . -type f -printf '%s %p\n' | sort -nr | head -30
```

---

## 3. 推荐使用的脚本

本仓库现在提供两个本地清理脚本：

### 3.1 `cleanup-local.sh`

适合 **局部清理**。

用途：

- 删除仓库内 uv / venv 环境
- 删除实例虚拟磁盘
- 保留实例配置

示例：

```bash
# 默认：清理 uv 环境 + 全部实例磁盘
./scripts/cleanup-local.sh

# 只清理 uv 环境
./scripts/cleanup-local.sh --uv

# 只清理某个实例磁盘
./scripts/cleanup-local.sh --disks android

# 实例在运行时先停机再删磁盘
./scripts/cleanup-local.sh --disks --force-stop android
```

### 3.2 `reset-local.sh`

适合 **整体重置**。

用途：

- 做“轻量重置”
- 做“接近全新的彻底重置”

示例：

```bash
# 默认：轻量重置
./scripts/reset-local.sh

# 轻量重置 + 自动停机
./scripts/reset-local.sh --light --force-stop

# 彻底重置（不删 iso）
./scripts/reset-local.sh --full --force-stop

# 彻底重置 + 删除镜像 + 删除命名实例配置
./scripts/reset-local.sh --full --images --configs --force-stop
```

### 3.3 `cleanup-artifacts.sh`

适合 **定向清理安装镜像、导出包、快照目录**。

用途：

- 删除 `iso/` 下的大镜像 / 压缩包
- 删除 `.andvm/exports/` 导出包
- 删除 `.andvm/snapshots/` 快照目录

示例：

```bash
# 默认：清理 iso + exports + snapshots
./scripts/cleanup-artifacts.sh

# 只清理 iso
./scripts/cleanup-artifacts.sh --iso

# 只清理某个实例的导出包
./scripts/cleanup-artifacts.sh --exports android

# 只清理某个实例的快照目录
./scripts/cleanup-artifacts.sh --snapshots android

# 同时清理导出包和快照
./scripts/cleanup-artifacts.sh --exports --snapshots -y
```

---

## 4. `cleanup-local.sh` 和 `reset-local.sh` 的区别

| 工具 | 适合场景 | 默认删除内容 | 是否保留实例配置 |
| --- | --- | --- | --- |
| `cleanup-local.sh` | 局部回收空间 | uv 环境、实例磁盘 | 是 |
| `cleanup-artifacts.sh` | 清理镜像 / 导出包 / 快照 | `iso/`、`.andvm/exports/`、`.andvm/snapshots/` | 是 |
| `reset-local.sh --light` | 轻量重置 | uv 环境、实例磁盘、`.build` | 是 |
| `reset-local.sh --full` | 全量重置运行数据 | uv 环境、`.andvm`、`.build` | 是 |
| `reset-local.sh --full --configs` | 连命名实例配置也重置 | uv 环境、`.andvm`、`.build`、`configs/instances/*.env` | 否（命名实例） |

---

## 5. 推荐工作流

### 5.1 只想腾空间，不想丢配置

```bash
./vm.sh stop-many all || true
./scripts/cleanup-local.sh --disks --force-stop -y
./scripts/cleanup-local.sh --uv -y
./scripts/cleanup-artifacts.sh --exports --snapshots -y
rm -rf .build
```

适合：

- 想重新装系统
- 想释放磁盘
- 想保留实例名、端口、配置

### 5.2 想把仓库恢复到接近刚拉下来的状态

```bash
./scripts/reset-local.sh --full --images --configs --force-stop
```

适合：

- 本地实验很多，想一键清空
- 不再保留已有实例与镜像

---

## 6. 和 `vm.sh delete` 的区别

`vm.sh delete` / `delete-force` 是 **删除实例本身**。

例如：

```bash
./vm.sh delete android
```

它会删除：

- 实例目录
- 实例配置

而：

```bash
./scripts/cleanup-local.sh --disks android
```

只删除：

- 该实例的磁盘文件

因此：

- 想彻底删掉实例：用 `vm.sh delete`
- 想保留配置、只清空磁盘：用 `cleanup-local.sh`

---

## 7. 当前 GUI 状态

目前推荐通过 **CLI** 做清理 / 重置：

- `./scripts/cleanup-local.sh`
- `./scripts/cleanup-artifacts.sh`
- `./scripts/reset-local.sh`

GUI 当前更适合：

- 创建 / 启动 / 停止实例
- 配置实例
- 查看状态 / 日志 / 嵌入控制区

也就是说，**清理 / 重置目前仍以 CLI 为主**。

---

## 8. 安全建议

- 删除前先看脚本输出的“计划删除”列表
- 不确定时，先用 `cleanup-local.sh` / `cleanup-artifacts.sh`，再考虑 `reset-local.sh`
- `--full --images --configs` 属于高影响操作，执行前请确认镜像和配置确实不再需要
- 如果你仍希望保留命名实例配置，不要给 `reset-local.sh --full` 加 `--configs`

---

## 9. 相关入口

- 主文档（中文）：[`../README.md`](../README.md)
- Main README (English): [`../README.en.md`](../README.en.md)
- 清理脚本：[`../scripts/cleanup-local.sh`](../scripts/cleanup-local.sh)
- 定向清理脚本：[`../scripts/cleanup-artifacts.sh`](../scripts/cleanup-artifacts.sh)
- 重置脚本：[`../scripts/reset-local.sh`](../scripts/reset-local.sh)

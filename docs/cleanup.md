# 清理与重置指南

> 语言：**中文** | [English](./cleanup.en.md)

内容：空间占用、清理命令、重置前检查。

---

## 1. 主要占空间的位置

### `iso/`

这里通常放：

- Android / Linux / Windows 安装 ISO
- 已下载的 IMG / QCOW2 / VMDK / VHDX
- 驱动盘
- 压缩包（如 `.zip`）

这类文件通常是几百 MB 到几 GB。

### `.andvm/instances/*/disks/`

这里是实例虚拟磁盘，例如：

```text
.andvm/instances/android/disks/system.img
```

### `.andvm/backups/` / `.andvm/snapshots/` / `.andvm/templates/` / `.andvm/exports/`

这里会累计：

- 备份
- 快照
- 模板（金盘）
- 导出包

### `.build/`

Qt 桌面端构建产物。

### `.venv` / `venv` / `.uv`

仓库内本地 Python / uv 环境目录。

---

## 2. 先看真实占用

虚拟磁盘经常是 **稀疏文件（sparse file）**。

所以：

- `ls -lh` 看到的大小可能是 `16G`
- `du -sh` 看到的实际占用可能小很多

常用命令：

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

## 3. 清理脚本

### 3.1 `cleanup-local.sh`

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

用途：

- 做轻量重置
- 做接近全新的彻底重置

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

## 4. 脚本区别

| 工具 | 用途 | 默认删除内容 | 是否保留实例配置 |
| --- | --- | --- | --- |
| `cleanup-local.sh` | 局部回收空间 | uv 环境、实例磁盘 | 是 |
| `cleanup-artifacts.sh` | 清理镜像 / 导出包 / 快照 | `iso/`、`.andvm/exports/`、`.andvm/snapshots/` | 是 |
| `reset-local.sh --light` | 轻量重置 | uv 环境、实例磁盘、`.build` | 是 |
| `reset-local.sh --full` | 全量重置运行数据 | uv 环境、`.andvm`、`.build` | 是 |
| `reset-local.sh --full --configs` | 连命名实例配置一起重置 | uv 环境、`.andvm`、`.build`、`configs/instances/*.env` | 否（命名实例） |

---

## 5. 常见用法

### 5.1 腾空间，但保留配置

```bash
./vm.sh stop-many all || true
./scripts/cleanup-local.sh --disks --force-stop -y
./scripts/cleanup-local.sh --uv -y
./scripts/cleanup-artifacts.sh --exports --snapshots -y
rm -rf .build
```

适用：

- 重新装系统
- 释放磁盘空间
- 保留实例名、端口、配置

### 5.2 回到接近刚拉下来的状态

```bash
./scripts/reset-local.sh --full --images --configs --force-stop
```

适用：

- 本地实验很多，需要清空
- 不再保留已有实例和镜像

---

## 6. 和 `vm.sh delete` 的区别

`vm.sh delete` / `delete-force` 删除的是 **实例本身**。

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

结论：

- 删除整个实例：用 `vm.sh delete`
- 保留配置，只清空磁盘：用 `cleanup-local.sh`

---

## 7. GUI 的范围

清理 / 重置 目前仍走 CLI：

- `./scripts/cleanup-local.sh`
- `./scripts/cleanup-artifacts.sh`
- `./scripts/reset-local.sh`

GUI 负责：

- 创建 / 启动 / 停止实例
- 修改配置
- 查看状态、日志、嵌入控制区

---

## 8. 操作前检查

- 删除前先看脚本输出的“计划删除”列表
- 拿不准时，先用 `cleanup-local.sh` / `cleanup-artifacts.sh`
- `--full --images --configs` 影响最大，确认镜像和配置都不再需要再执行
- 要保留命名实例配置时，不要给 `reset-local.sh --full` 加 `--configs`

---

## 9. 相关入口

- 主文档（中文）：[`../README.md`](../README.md)
- Main README (English): [`../README.en.md`](../README.en.md)
- 清理脚本：[`../scripts/cleanup-local.sh`](../scripts/cleanup-local.sh)
- 定向清理脚本：[`../scripts/cleanup-artifacts.sh`](../scripts/cleanup-artifacts.sh)
- 重置脚本：[`../scripts/reset-local.sh`](../scripts/reset-local.sh)

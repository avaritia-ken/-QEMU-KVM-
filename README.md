# OmniVM

> 一个基于 **QEMU/KVM** 的本地虚拟机管理项目，默认面向 **Android-x86**，同时支持通过自定义 **ISO / IMG / QCOW2 / RAW / VMDK / VDI / VHD(X)** 等镜像管理 **Linux / Windows x86_64** 客户机。  
> 项目以 **Shell 脚本** 为核心，不依赖 Docker，并提供一个基于 **Qt Widgets + Qt WebEngine** 的桌面管理器。

**文档语言：** [中文](./README.md) | [English](./README.en.md)

---

## 目录

- [文档导航](#文档导航)
- [项目定位](#项目定位)
- [主要特性](#主要特性)
- [当前默认镜像](#当前默认镜像)
- [运行环境与依赖](#运行环境与依赖)
- [项目结构](#项目结构)
- [架构图与流程图](#架构图与流程图)
- [启动入口说明](#启动入口说明)
- [快速开始：默认 Android-x86](#快速开始默认-android-x86)
- [多实例 CLI 管理](#多实例-cli-管理)
- [本地清理：uv 环境与虚拟磁盘](#本地清理uv-环境与虚拟磁盘)
- [Linux / Windows 使用示例](#linux--windows-使用示例)
- [Qt 桌面端](#qt-桌面端)
- [界面截图](#界面截图)
- [截图资源说明](./docs/screenshots.md)
- [配置说明](#配置说明)
- [运行数据与目录说明](#运行数据与目录说明)
- [空间清理与重置项目](#空间清理与重置项目)
- [详细清理文档](./docs/cleanup.md)
- [开源发布准备](#开源发布准备)
- [开源发布文档](./docs/open-source.md)
- [许可证](./LICENSE)
- [二次开发与贡献建议](#二次开发与贡献建议)
- [常见问题](#常见问题)

---

## 文档导航

如果你是第一次进入这个项目，建议按下面顺序阅读：

1. **只想先跑起来**：看 [快速开始：默认 Android-x86](#快速开始默认-android-x86)
2. **想管理多个实例**：看 [多实例 CLI 管理](#多实例-cli-管理)
3. **想跑 Linux / Windows**：看 [Linux / Windows 使用示例](#linux--windows-使用示例)
4. **想直接用图形界面**：看 [Qt 桌面端](#qt-桌面端)
5. **想改配置 / 二开**：看 [配置说明](#配置说明) 和 [二次开发与贡献建议](#二次开发与贡献建议)
6. **想看截图资源规范**：看 [`docs/screenshots.md`](./docs/screenshots.md)
7. **想清理空间 / 重置项目**：看 [空间清理与重置项目](#空间清理与重置项目) 或 [`docs/cleanup.md`](./docs/cleanup.md)
8. **想上传 GitHub 开源**：看 [开源发布准备](#开源发布准备) 或 [`docs/open-source.md`](./docs/open-source.md)

---

## 项目定位

`OmniVM` 适合这些场景：

- 在 **Linux 宿主机** 上快速拉起 Android-x86 虚拟机
- 用同一套脚本管理多个 Android / Linux / Windows 实例
- 为 Android 自动化、APK 安装、调试、回归测试提供本地虚拟环境
- 需要一个比纯命令行更直观的 **Qt 图形管理器**
- 希望保留 shell 可编排能力，方便继续二次开发

当前项目的核心假设是：

- 宿主机为 **Linux**
- 主要运行目标为 **x86_64 QEMU**（默认 `qemu-system-x86_64`）
- 优先使用 **KVM**，不可用时自动回退 **TCG**
- 不使用 Docker，直接由本机脚本启动 QEMU

> 说明：Qt 创建向导里可以看到一些 ARM64 相关硬件占位项，但当前脚本启动链路仍以 **x86_64** 为主，ARM64 启动流程尚未接通。

---

## 主要特性

### Shell / CLI 能力

- 一键启动默认实例：`sh start.sh`
- 自动检查并下载默认 Android-x86 ISO
- 自动创建虚拟磁盘
- 支持 `live / install / run / auto` 多种启动方式
- 多实例管理：创建、克隆、重命名、删除、批量启动、批量停止
- 备份 / 恢复
- 快照 / 恢复 / 删除
- 模板（金盘）制作、从模板批量创建实例
- 本地清理：一键删除仓库内 uv 环境与实例虚拟磁盘
- 导入现有磁盘镜像为实例主系统盘（`img / raw / qcow2 / vmdk / vdi / vhd / vhdx`）
- 支持将实例导出/打包为 `tar / tar.gz`，并导入为新实例
- 导出实例包时支持指定格式与压缩等级
- Android ADB 连接与 APK 安装
- 运行状态与资源指标查看
- 配置项在线修改（`vm.sh config-set`）

### 虚拟机能力

- 支持客户机类型：`android` / `linux` / `windows`
- 支持虚拟硬件档位：
  - `pc-q35-bios`
  - `pc-q35-uefi`
  - `pc-i440fx-bios`
  - `pc-i440fx-uefi`
- 支持显示模式：`auto / gtk / vnc`
- 支持自动/固定 TCP 端口转发
- 支持 Android ADB 端口映射
- 支持 Linux / Windows Guest Agent 指标采集
- Windows 安装时可自动尝试挂载 `iso/virtio-win*.iso`
- 安装介质不只支持 ISO，也支持 `img / raw / qcow2 / vmdk / vdi / vhd / vhdx`
- 支持基于宿主机容量与已运行实例的 **CPU / 内存资源保护策略**

### Qt 桌面端能力

- 实例列表、搜索、筛选
- 创建实例 / 创建向导 / 导入现有磁盘镜像 / 克隆 / 模板创建
- 创建向导会按宿主机当前预算自动给出更保守的 CPU / 内存默认值
- 创建向导支持“安装镜像安装 / 导入现有磁盘镜像 / 从模板创建 / 克隆现有实例”
- GUI 支持导出实例包 / 导入实例包
- 批量启动、批量停止、批量重命名
- 启动、挂起、恢复、停止、查看状态
- 编辑实例配置
- 在 GUI 配置区直接显示资源预算、预测启动值与超卖风险
- 启动前会对高风险资源配置做预警；strict 模式下会直接拦截
- 查看运行日志、串口日志、实例目录
- 备份 / 恢复、快照 / 恢复、模板管理
- 安装单个或多个 APK
- 中英文界面切换
- 右侧实验性内嵌控制区：优先走 **noVNC**，失败自动回退到原生 QEMU 窗口 / 日志模式

---

## 当前默认镜像

仓库当前默认推荐的 Android 安装镜像为：

- 文件：`iso/android-x86_64-9.0-r2.iso`
- 来源：Android-x86 9.0-r2
- SHA1：`1cc85b5ed7c830ff71aecf8405c7281a9c995aa0`

默认配置文件位于：

- `configs/android-x86.env`

自动下载脚本会优先使用该配置中的主 URL 和镜像列表。

> 仓库里现有的 `aosp_arm64-*.zip` / `gsi_*.zip` 不是可直接给当前 x86_64 QEMU 安装的完整 ISO，因此默认脚本不会直接使用它们。

---

## 运行环境与依赖

### 基础依赖

| 组件 | 是否必须 | 说明 |
| --- | --- | --- |
| `bash` | 必须 | 所有主脚本均基于 bash |
| `qemu-system-x86_64` | 必须 | 实际启动虚拟机 |
| `qemu-img` | 推荐 | 用于创建 `qcow2` 磁盘；缺失时会回退为 `truncate` 创建稀疏 raw 磁盘 |
| `make` | 可选 | 便于使用 `make doctor / make download / make gui` |
| `python3` | 推荐 / 部分功能必需 | `vm.sh create / rename / config-set` 等配置写入依赖 Python；GUI 的 noVNC 本地静态服务也会用到 |
| `adb` | Android 相关功能推荐 | 用于 `make adb`、`vm.sh adb`、APK 安装、Android 客户机指标采集 |

### 可选依赖

| 组件 | 用途 |
| --- | --- |
| `/dev/kvm` | 硬件加速；不可用时会自动退回 TCG |
| `OVMF` | 使用 `UEFI` 硬件档位时必需 |
| `iso/virtio-win*.iso` | Windows 使用 VirtIO 磁盘时的驱动盘 |
| `xdotool` | Qt 桌面端尝试捕获并嵌入原生 QEMU 窗口时使用 |
| `third_party/noVNC` / 系统 noVNC | Qt 桌面端内嵌 noVNC 控制区 |

### Qt 桌面端额外依赖

如果要使用 GUI，需要额外准备：

- `qmake6` 或 `qmake`
- Qt 模块：
  - `Qt Widgets`
  - `Qt Network`
  - `Qt WebEngine`
  - `Qt WebEngineWidgets`

GUI 构建入口：

```bash
sh gui.sh
```

---

## 项目结构

```text
OmniVM/
├── README.md
├── Makefile
├── start.sh                  # 最简启动入口
├── run.sh                    # 默认实例/配置自动选择入口
├── vm.sh                     # 多实例管理总入口
├── gui.sh                    # 构建并启动 Qt 桌面端
├── configs/
│   ├── android-x86.env       # 基础默认配置
│   ├── default.env           # 可选：默认实例配置
│   └── instances/*.env       # 各命名实例配置
├── scripts/
│   ├── common.sh             # 公共函数
│   ├── cleanup-local.sh      # 清理仓库内 uv 环境 / 实例磁盘
│   ├── doctor.sh             # 依赖/环境检查
│   ├── download-android-x86.sh
│   ├── create-disk.sh
│   ├── run-live.sh
│   ├── run-installer.sh
│   ├── run-android.sh
│   ├── run-auto.sh
│   ├── connect-adb.sh
│   └── status.sh
├── apps/desktop-qt/          # Qt 桌面端工程
├── third_party/noVNC/        # 可选：内嵌控制区前端资源
├── iso/                      # 本地安装镜像目录（ISO / IMG / QCOW2 等）与驱动盘
└── .andvm/                   # 运行时数据（实例、快照、备份、模板等）
```

---

## 架构图与流程图

### 总体架构

```mermaid
flowchart LR
    U[用户] --> A[start.sh / run.sh]
    U --> B[vm.sh]
    U --> C[gui.sh / Qt Desktop]

    A --> D[scripts/run-auto.sh]
    B --> D
    B --> E[scripts/run-installer.sh]
    B --> F[scripts/run-live.sh]
    B --> G[scripts/status.sh / connect-adb.sh]
    C --> B

    D --> H[scripts/common.sh]
    E --> H
    F --> H
    G --> H

    H --> I[QEMU]
    H --> J[实例配置 configs/*.env]
    H --> K[运行数据 .andvm/]

    I --> L[GTK 窗口 / VNC / noVNC]
    I --> M[磁盘 system.img]
    I --> N[日志 / PID / QMP / QGA]
```

### 默认一键启动流程

```mermaid
flowchart TD
    A[sh start.sh] --> B{是否传入实例名?}
    B -- 是 --> C[vm.sh up 实例名]
    B -- 否 --> D[run.sh]
    D --> E[选择配置文件]
    E --> F{安装镜像是否存在?}
    F -- 否 --> G[自动下载 Android-x86 安装 ISO]
    F -- 是 --> H[准备虚拟磁盘]
    G --> H
    H --> I[run-auto.sh]
    I --> J{硬盘是否可启动?}
    J -- 是 --> K[从硬盘启动]
    J -- 否 --> L[挂载安装镜像继续安装/Live]
```

### GUI 控制链路

```mermaid
flowchart LR
    A[Qt Desktop] --> B[vm.sh / scripts]
    B --> C[QEMU]
    C --> D{显示模式}
    D --> E[原生 GTK 窗口]
    D --> F[VNC / WebSocket]
    F --> G[noVNC]
    G --> H[Qt WebEngine 内嵌控制区]
```

---

## 启动入口说明

项目里有 4 个常用入口：

### 1) `sh start.sh`

最适合日常使用。

```bash
sh start.sh
```

行为：

1. 如果传入参数：等价于 `./vm.sh up <实例名>`
2. 如果不传参数：调用 `run.sh`，执行一键启动逻辑

例如：

```bash
sh start.sh work
```

等价于：

```bash
./vm.sh up work
```

### 2) `sh run.sh`

更偏底层的一键启动脚本。它会按以下顺序自动选择配置：

1. `configs/default.env`
2. 如果 `configs/instances/` 下 **只有一个** `.env` 实例配置，则使用该实例
3. 否则回退到 `configs/android-x86.env`

然后会自动执行：

- 检查默认安装镜像是否存在
- 缺失时尝试自动下载 Android-x86 ISO
- 准备虚拟磁盘
- 执行 `scripts/run-auto.sh`

### 3) `./vm.sh`

多实例与高级操作总入口，适合显式指定实例名、做批量管理、模板/备份/快照等。

### 4) `make`

`Makefile` 提供了最常用的快捷命令：

```bash
make doctor
make download
make disk
make install
make live
make run
make up
make status
make adb
make list
make status-all
make gui
make clean-local
make clean-artifacts
make reset-local
make prepare-open-source
make check-open-source
```

---

## 快速开始：默认 Android-x86

### 第 1 步：检查环境

```bash
make doctor
```

或：

```bash
./scripts/doctor.sh configs/android-x86.env
```

### 第 2 步：一键启动

```bash
sh start.sh
```

脚本会自动：

1. 检查 `iso/android-x86_64-9.0-r2.iso` 是否存在
2. 不存在时自动尝试下载
3. 创建虚拟磁盘
4. 以“硬盘优先，必要时回退安装镜像（默认是 ISO）”的方式启动 QEMU

### 第 3 步：首次安装 Android-x86

如果虚拟机还没有安装系统，通常按以下流程：

1. 在启动菜单里选择 `Installation - Install Android-x86 to harddisk`
2. 选择虚拟磁盘分区
3. 格式化为 `ext4`
4. 同意安装 `GRUB`
5. 需要的话允许 `/system` 可读写
6. 安装完成后关机
7. 再次执行：

```bash
sh start.sh
```

### 第 4 步：连接 ADB

```bash
make adb
```

或：

```bash
./scripts/connect-adb.sh configs/android-x86.env
```

默认 ADB 转发为：

```text
127.0.0.1:5555 -> guest:5555
```

### 第 5 步：查看状态

```bash
make status
```

---

## 多实例 CLI 管理

### 常用命令速查

| 场景 | 命令 |
| --- | --- |
| 查看实例列表 | `./vm.sh list` |
| 创建实例 | `./vm.sh create work` |
| 通过向导模式创建 | `./vm.sh create-wizard <实例名> <iso\|media\|import\|template\|clone> <来源名\|-> [KEY=VALUE...]` |
| 导入已有磁盘镜像为主系统盘 | `./vm.sh import-disk work ./images/work.qcow2 [KEY=VALUE...]` |
| 导出实例包 | `./vm.sh export work [./release/work.tar.gz] [FORMAT=tar\|tar.gz] [COMPRESS_LEVEL=1-9]` |
| 导入实例包 | `./vm.sh import-package work-copy ./release/work.tar.gz [KEY=VALUE...]` |
| 查看导出包列表 | `./vm.sh exports` |
| 克隆实例 | `./vm.sh clone work2 default` |
| 查看详情 | `./vm.sh details work` |
| 修改配置 | `./vm.sh config-set work KEY=VALUE ...` |
| 一键优化单实例资源 | `./vm.sh optimize work` |
| 批量优化资源 | `./vm.sh optimize-many work work2` / `./vm.sh optimize-many all` |
| 启动实例 | `./vm.sh up work` |
| 后台启动 | `./vm.sh up-bg work` |
| 批量后台启动 | `./vm.sh up-many default work work2` |
| 安装模式启动 | `./vm.sh install work` |
| Live 模式启动 | `./vm.sh live work` |
| 查看状态 | `./vm.sh status work` / `./vm.sh status all` |
| 查看运行指标 | `./vm.sh metrics work` |
| 挂起 / 恢复 | `./vm.sh suspend work` / `./vm.sh resume work` |
| 停止实例 | `./vm.sh stop work` |
| 批量停止 | `./vm.sh stop-many default work` / `./vm.sh stop-many all` |
| 重命名 | `./vm.sh rename work work-new` |
| 批量重命名 | `./vm.sh rename-many old1=new1 old2=new2` |
| 删除 | `./vm.sh delete work` |
| 强制删除 | `./vm.sh delete-force work` |
| 清理本地 uv / 虚拟磁盘 | `./scripts/cleanup-local.sh` |
| 清理镜像 / 导出包 / 快照 | `./scripts/cleanup-artifacts.sh` |
| ADB 连接 | `./vm.sh adb work` |
| 安装 APK | `./vm.sh install-apk work ./demo.apk` |
| 批量安装 APK | `./vm.sh install-apks work a.apk b.apk` |

### 本地清理：uv 环境与虚拟磁盘

如果你在开发 / 调试过程中，希望快速回收本地环境占用，可以使用：

```bash
./scripts/cleanup-local.sh
```

该脚本主要用于两类清理：

- 删除仓库内的 **uv / Python 虚拟环境目录**：`.venv` / `venv` / `.uv`
- 删除实例目录下的 **虚拟磁盘文件**（通常是 `.andvm/instances/<实例名>/disks/*`）

常见示例：

```bash
# 查看帮助
./scripts/cleanup-local.sh --help

# 默认：同时清理仓库内 uv 环境 + 全部实例虚拟磁盘
./scripts/cleanup-local.sh

# 只清理 uv 环境
./scripts/cleanup-local.sh --uv

# 只清理某个实例的虚拟磁盘
./scripts/cleanup-local.sh --disks android

# 清理全部实例磁盘；若实例仍在运行，先自动停止再删除
./scripts/cleanup-local.sh --disks --force-stop

# 跳过确认
./scripts/cleanup-local.sh --disks android -y

# make 入口
make clean-local
make clean-artifacts
make reset-local
make prepare-open-source
make check-open-source
```

参数说明：

| 参数 | 含义 |
| --- | --- |
| `--uv` | 只清理仓库内的 `.venv` / `venv` / `.uv` 目录 |
| `--disks` | 只清理实例虚拟磁盘 |
| `--force-stop` | 如果实例正在运行，则先停止实例再删磁盘 |
| `-y`, `--yes` | 跳过确认提示，直接执行 |
| `[实例名...]` | 指定只清理这些实例的磁盘；不传则处理全部已配置实例 |

注意事项：

- 默认会先展示“计划删除”的路径，确认后才真正执行
- `-y` / `--yes` 可跳过确认
- 如果目标实例正在运行，删除磁盘前需要先停止；可用 `--force-stop` 自动先停机
- 该脚本只允许删除 **仓库内部路径**，不会删除系统级 Python、全局 uv cache 或仓库外目录
- 该脚本只删除 **虚拟环境目录** 与 **虚拟磁盘文件**，**不会**删除：
  - 实例配置文件
  - 备份 / 快照 / 模板
  - 导出包
  - `iso/` 安装镜像

和 `vm.sh delete` 的区别：

- `./vm.sh delete <实例名>`：删除整个实例目录和实例配置
- `./scripts/cleanup-local.sh --disks <实例名>`：只删除该实例磁盘，配置仍保留

因此，如果你只是想“清空系统盘后重新装系统”，更适合用 `cleanup-local.sh`；  
如果你是想把实例彻底删掉，则用 `vm.sh delete` / `delete-force`。

### 定向清理：镜像 / 导出包 / 快照

如果你主要想回收下面这些内容：

- `iso/` 下的大镜像 / 压缩包
- `.andvm/exports/` 导出包
- `.andvm/snapshots/` 快照目录

可以使用：

```bash
./scripts/cleanup-artifacts.sh
```

常见示例：

```bash
# 默认：清理 iso + exports + snapshots
./scripts/cleanup-artifacts.sh

# 只清理 iso
./scripts/cleanup-artifacts.sh --iso

# 只清理某个实例的导出包
./scripts/cleanup-artifacts.sh --exports android

# 只清理某个实例的快照目录
./scripts/cleanup-artifacts.sh --snapshots android
```

更详细的说明见：[`docs/cleanup.md`](./docs/cleanup.md)

### 备份 / 快照 / 模板

```bash
# 备份
./vm.sh backup work
./vm.sh backups work
./vm.sh restore work 20260323-001436
./vm.sh delete-backup work 20260323-001436

# 快照
./vm.sh snapshot work before-test
./vm.sh snapshots work
./vm.sh restore-snapshot work before-test
./vm.sh delete-snapshot work before-test

# 模板 / 金盘
./vm.sh template work office-base
./vm.sh templates
./vm.sh create-from-template worker-1 office-base
./vm.sh create-many-from-template office-base worker-1 worker-2 worker-3
./vm.sh delete-template office-base
```

### 导出 / 打包 / 迁移实例

如果你希望把一个实例打成可迁移的包，可以使用：

```bash
./vm.sh export work
```

默认会输出到：

```text
.andvm/exports/work-时间戳.tar.gz
```

也可以显式指定输出文件：

```bash
./vm.sh export work ./release/work-lab.tar.gz
# 或
./vm.sh package work ./release/work-lab.tar
```

如果你想显式控制格式或压缩等级，也可以写：

```bash
./vm.sh export work FORMAT=tar
./vm.sh export work ./release/work-lab FORMAT=tar.gz COMPRESS_LEVEL=9
```

导出的实例包默认包含：

- `config.env`：可移植配置
- `instance-config.env`：原实例配置副本
- `system.img`：实例主系统盘（若存在）
- `manifest.env`
- `README.txt`

再导入为一个新实例：

```bash
./vm.sh import-package work-copy ./release/work-lab.tar.gz \
  CPU_CORES=2 \
  MEMORY_MIB=2048
```

导入时会自动：

1. 创建一个新的实例名与实例目录
2. 重新分配 `ADB_HOST_PORT` / `VNC_DISPLAY`
3. 导入包中的主系统盘
4. 应用包内的可移植配置
5. 再叠加你命令行里传入的 `KEY=VALUE` 覆盖项

补充说明：

- 导出前实例必须处于停止状态
- 实例包默认只打包 **主系统盘**，不会自动把外部安装 ISO 一起打进去
- 为了提高可迁移性，导出包中的可移植配置会默认禁用安装介质挂载
- 可用 `./vm.sh exports` 查看默认导出目录下的包列表
- `COMPRESS_LEVEL` 仅对 `tar.gz` 生效，范围 `1-9`

### 导入已有磁盘镜像为主系统盘

如果你手上的不是安装 ISO，而是已经可引导的：

- `img`
- `raw`
- `qcow2`
- `vmdk`
- `vdi`
- `vhd`
- `vhdx`

并且你希望它直接成为实例自己的 **主系统盘**，推荐使用：

```bash
./vm.sh import-disk ubuntu-cloud iso/noble-server-cloudimg-amd64.img \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64 \
  VIRTUAL_HW_PROFILE=pc-q35-uefi \
  CPU_CORES=2 \
  MEMORY_MIB=2048
```

它会自动：

1. 创建实例配置和端口分配
2. 把源镜像复制/转换到该实例自己的 `system.img`
3. 自动关闭安装介质挂载（等价于 `INSTALL_MEDIA_PATH=-`）
4. 推断并写入 `DISK_SIZE_GIB`
5. 写入 `DISK_IMAGE_FORMAT`

补充说明：

- 若宿主机有 `qemu-img`，导入时会优先转成 `qcow2`
- 若没有 `qemu-img`，则只支持直接导入 `raw / img`
- 原始镜像文件不会被就地修改
- 如果想走向导链路，也可以使用：

```bash
./vm.sh create-wizard ubuntu-cloud import iso/noble-server-cloudimg-amd64.img \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64
```

### 端口分配规则

新建实例时会自动分配互不冲突的端口：

- `ADB_HOST_PORT` 从 `5555` 开始递增
- `VNC_DISPLAY` 从 `7` 开始递增
- VNC TCP 端口 = `5900 + VNC_DISPLAY`
- VNC WebSocket 端口 = `6100 + VNC_DISPLAY`

此外，启动阶段现在会根据：

- 宿主机总 CPU / 总内存
- 预留给宿主机的 CPU / 内存
- 当前已运行实例的 CPU / 内存总量

自动评估本次启动是否会过度超卖资源。

默认策略：

```text
RESOURCE_POLICY_MODE=auto
```

含义：

- 如果本次请求仍在安全预算内：按配置原值启动
- 如果超出安全预算：自动下调本次启动时的 `CPU_CORES` / `MEMORY_MIB`
- 原始配置文件不会被强制改写，但运行时元数据里会记录“请求值”和“实际启动值”

如果你希望把“推荐值”直接回写到配置文件，避免之后多开时反复触发自动下调，可以执行：

```bash
./vm.sh optimize work
./vm.sh optimize-many work work2
./vm.sh optimize-many all
```

如果你想检查某个实例当前是“配置多少、请求多少、实际会起多少”，可以执行：

```bash
./vm.sh details work
```

另外，`./vm.sh up-many ...` 现在会先做一次**累计预算预检**：

- 会按批量启动顺序模拟每个实例的可用预算
- `strict` 超预算实例会被自动跳过
- `auto` 实例会提前提示哪些实例将被缩容启动
- 连续批量启动时，会把预测中的“前一个实例占用”传给后一个实例，避免因为启动过快而低估总占用

### 关于 `default` 实例

- 如果存在 `configs/default.env`，则它代表默认实例
- `default` 不能重命名
- `default` 可以删除
- 不显式写实例名时，很多命令会默认指向 `default`

---

## Linux / Windows 使用示例

虽然项目默认面向 Android-x86，但脚本层已经支持 Linux / Windows 的安装 ISO、Live 镜像，以及现成的磁盘镜像文件。

如果你的目标是“**把镜像作为只读安装/Live 介质挂载**”，请设置：

```bash
INSTALL_MEDIA_PATH=你的镜像文件
# 必要时可显式指定
INSTALL_MEDIA_TYPE=disk
```

如果你的目标是“**把现有镜像直接作为实例主系统盘导入**”，优先使用：

```bash
./vm.sh import-disk <实例名> <磁盘镜像路径> [KEY=VALUE...]
```

### 示例 1：创建 Ubuntu 24.04 实例

先把 ISO 放到 `iso/` 目录，例如：

```text
iso/ubuntu-24.04-desktop-amd64.iso
```

然后创建实例：

```bash
./vm.sh create ubuntu24 \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64 \
  INSTALL_MEDIA_PATH=iso/ubuntu-24.04-desktop-amd64.iso \
  VIRTUAL_HW_PROFILE=pc-q35-uefi \
  CPU_CORES=4 \
  MEMORY_MIB=4096 \
  DISK_SIZE_GIB=48
```

启动安装器：

```bash
./vm.sh install ubuntu24
```

安装完成后：

```bash
./vm.sh up ubuntu24
```

> 如果希望 `vm.sh metrics ubuntu24` 显示更完整的客户机网络 / 内存 / 进程指标，请在客户机中安装并启动 `qemu-guest-agent`。

### 示例 2：导入现有 Ubuntu Cloud Image / QCOW2 镜像

如果你已经有一个可直接启动的云镜像或系统盘镜像：

```bash
./vm.sh import-disk ubuntu-cloud iso/noble-server-cloudimg-amd64.img \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64 \
  VIRTUAL_HW_PROFILE=pc-q35-uefi \
  CPU_CORES=2 \
  MEMORY_MIB=2048
```

导入完成后可直接启动：

```bash
./vm.sh up ubuntu-cloud
```

如果导入的是 `qcow2` / `vmdk` / `vhdx` 等格式，建议宿主机安装 `qemu-img`，这样脚本会自动转换为实例自己的 `qcow2` 主盘。

### 示例 3：创建 Windows 实例

先将 Windows ISO 放到 `iso/` 目录。

如果想使用 **更简单的安装方式**，可以先走 `IDE` 磁盘接口：

```bash
./vm.sh create win10 \
  GUEST_OS_FAMILY=windows \
  GUEST_OS_VARIANT=windows-10-x86_64 \
  INSTALL_MEDIA_PATH=iso/Win10_x64.iso \
  VIRTUAL_HW_PROFILE=pc-q35-uefi \
  DISK_INTERFACE=ide \
  CPU_CORES=4 \
  MEMORY_MIB=4096 \
  DISK_SIZE_GIB=48
```

启动安装器：

```bash
./vm.sh install win10
```

如果你想使用 **VirtIO** 磁盘以获得更好的性能，请额外把 `virtio-win*.iso` 放到 `iso/` 目录，脚本会在 Windows 安装场景中自动尝试挂载该驱动盘。

### Guest Agent 说明

- Android：客户机指标主要依赖 `adb`
- Linux / Windows：客户机指标主要依赖 `qemu-guest-agent`

也就是说：

- Android 想要 `adb`、`install-apk`、运行时指标，需要宿主机有 `adb`
- Linux / Windows 想看到更完整的客户机指标，需要客户机内安装并运行 `qemu-guest-agent`

---

## Qt 桌面端

### 启动方式

```bash
sh gui.sh
```

或：

```bash
make gui
```

> 说明：**清理 / 重置** 相关能力当前仍建议使用 CLI 脚本完成，例如
> `./scripts/cleanup-local.sh`、`./scripts/cleanup-artifacts.sh` 与 `./scripts/reset-local.sh`。

构建输出目录：

```text
.build/desktop-qt/
```

Qt 工程目录：

```text
apps/desktop-qt/
```

### GUI 提供的能力

- 实例列表、搜索、状态筛选
- 创建实例 / 导入现有磁盘镜像 / 克隆实例 / 从模板创建 / 批量从模板创建
- 创建向导会按宿主机当前预算自动给出更保守的 CPU / 内存默认值
- 创建向导支持从安装镜像、现有磁盘镜像、模板或现有实例快速创建
- 导入模式会把选中的 `img / qcow2 / raw ...` 复制/转换为实例主系统盘，并自动禁用安装介质
- 支持从 GUI 直接导出实例包，或导入已有实例包
- 启动、后台启动、安装镜像模式、Live 镜像模式
- 批量启动、批量停止、批量重命名
- 挂起、恢复、停止、删除
- 配置编辑：
  - 客户机类型 / 版本
  - 虚拟硬件档位
  - 磁盘接口
  - CPU / 内存 / 磁盘
  - 分辨率 / 显示方式 / 压缩质量
  - ADB / 端口转发 / GPU
  - 加速模式
- 配置区实时显示资源建议卡，可看到宿主机预算、当前请求值、预测启动值
- 支持“**一键优化资源**”按钮，直接把推荐 CPU / 内存回写到实例配置
- 单实例启动前会做资源风险确认；批量启动前会先做累计预算预检
- 查看状态页、运行日志、串口日志
- 打开实例目录、日志文件
- 备份 / 恢复 / 删除备份
- 快照 / 恢复 / 删除快照
- 模板制作、模板删除、模板批量开机
- 安装 APK / 批量安装 APK
- 中英文界面切换

### 当前未直接支持的操作

当前 GUI 主要面向**实例管理与运行控制**，以下操作仍建议通过 CLI 完成：

- 仓库级清理 / 重置：
  - `./scripts/cleanup-local.sh`
  - `./scripts/cleanup-artifacts.sh`
  - `./scripts/reset-local.sh`
- 批量清理 `iso/` 大镜像、`.andvm/exports/` 导出包、`.andvm/snapshots/` 快照目录
- 仓库环境检查与下载类操作：
  - `make doctor`
  - `make download`
- 把仓库恢复到接近 fresh clone 的状态

也就是说：

- **创建 / 启动 / 停止 / 配置 / 备份 / 快照 / 模板 / 导入导出实例包**：GUI 适合
- **仓库级维护 / 空间清理 / 全量重置**：CLI 仍然更适合

### 内嵌控制区说明

GUI 启动实例时会优先尝试：

1. 通过 `AND_VM_NO_POPUP=1` 强制 QEMU 不弹原生图形窗口
2. 使用 QEMU 的 VNC WebSocket 输出
3. 在 Qt 右侧通过 **noVNC + Qt WebEngine** 显示控制画面

如果失败，则自动回退为：

- 原生 QEMU 窗口
- 或仅保留右侧日志 / 状态展示

### noVNC 查找顺序

GUI 会按以下顺序查找 noVNC 资源：

- `$NOVNC_ROOT`
- `./third_party/noVNC`
- `./noVNC`
- `~/noVNC`
- `/usr/share/novnc`
- `/usr/share/noVNC`

### xdotool 说明

如果 noVNC 方式不可用，GUI 还可以尝试自动捕获外部 QEMU 窗口嵌入右侧区域；这一步依赖：

```bash
xdotool
```

没有 `xdotool` 时，不影响虚拟机本身运行，只是无法自动嵌入外部窗口。

---

## 界面截图

下面这些截图已经可以直接在 GitHub README 中展示：

更完整的截图清单与命名规范见：[`docs/screenshots.md`](./docs/screenshots.md)

### 1）Qt 主界面总览

可看到：

- 左侧实例概览、工作目录、实例列表
- 顶部工具栏
- 右侧控制区 / 状态区

![Qt 主界面总览](./docs/assets/omnivm-qt-01-overview.png)

### 2）顶部操作菜单

可看到 GUI 中对常见实例操作的入口，例如：

- 新建系统实例
- 启动 / 停止 / 挂起 / 恢复
- 导入 / 导出实例包
- 安装镜像 / Live 镜像 / 连接 ADB

![Qt 操作菜单](./docs/assets/omnivm-qt-02-actions-menu.png)

### 3）新建虚拟机向导

当前向导支持：

- 从安装镜像安装
- 导入现有磁盘镜像
- 从模板创建
- 克隆现有实例

并且会在向导流程中逐步设置：

- 客户机系统类型
- 名称与来源
- CPU / 内存 / 磁盘
- 显示与网络

![新建虚拟机向导](./docs/assets/omnivm-qt-03-create-wizard.png)

### 4）安卓启动中的嵌入显示区域

可看到：

- GUI 右侧已经嵌入客户机显示区域
- Android 启动中的画面
- 桌面端与客户机视图联动的整体效果

![安卓启动中的嵌入显示区域](./docs/assets/omnivm-qt-04-android-boot.png)

### 5）安卓初始欢迎界面

可看到：

- Android 首次启动欢迎页
- 嵌入显示区域中的实际客户机画面
- 更接近最终使用状态的 GUI 展示效果

![安卓初始欢迎界面](./docs/assets/omnivm-qt-05-android-welcome.png)

当前已整理到 `docs/assets/` 的发布截图（按展示顺序）：

| 文件 | 内容 |
| --- | --- |
| `docs/assets/omnivm-qt-01-overview.png` | Qt 主界面总览 |
| `docs/assets/omnivm-qt-02-actions-menu.png` | 顶部操作菜单 |
| `docs/assets/omnivm-qt-03-create-wizard.png` | 创建实例向导 |
| `docs/assets/omnivm-qt-04-android-boot.png` | 安卓启动中的嵌入显示区域 |
| `docs/assets/omnivm-qt-05-android-welcome.png` | 安卓初始欢迎界面 |

原始截图仍保留在 `docs/p/`，统一命名为 `omnivm-qt-<序号>-<场景>-raw.png`：

```text
docs/p/omnivm-qt-01-overview-raw.png
docs/p/omnivm-qt-02-actions-menu-raw.png
docs/p/omnivm-qt-03-create-wizard-raw.png
docs/p/omnivm-qt-04-android-boot-raw.png
docs/p/omnivm-qt-05-android-welcome-raw.png
```

---

## 配置说明

### 配置文件层次

基础配置：

```text
configs/android-x86.env
```

命名实例配置：

```text
configs/instances/<实例名>.env
```

默认实例配置（可选）：

```text
configs/default.env
```

新实例配置文件会 `source` 基础配置，再覆盖自己的差异项，因此每个实例的 `.env` 通常比较短。

### 常用配置项

| 配置项 | 说明 |
| --- | --- |
| `GUEST_OS_FAMILY` | `android / linux / windows` |
| `GUEST_OS_VARIANT` | 客户机变体标识，例如 `android-x86_64`、`ubuntu-24.04-x86_64` |
| `INSTALL_MEDIA_PATH` | 安装镜像路径，支持 `iso / img / raw / qcow2 / vmdk / vdi / vhd / vhdx`；设置为 `- / none / off / disabled` 可禁用挂载 |
| `INSTALL_MEDIA_TYPE` | 安装镜像类型：`auto / cdrom / disk` |
| `INSTALL_ISO_PATH` | 兼容旧配置的安装 ISO 路径字段；未设置 `INSTALL_MEDIA_PATH` 时仍可继续使用 |
| `DISK_IMAGE_FORMAT` | 实例主系统盘格式，常见值为 `qcow2 / raw`；导入磁盘后会自动写入 |
| `CPU_CORES` | vCPU 数量 |
| `MEMORY_MIB` | 内存大小（MiB） |
| `DISK_SIZE_GIB` | 虚拟磁盘大小（GiB） |
| `DISPLAY_MODE` | `auto / gtk / vnc` |
| `DISPLAY_GL` | 是否启用 GTK GL |
| `DISPLAY_WIDTH` / `DISPLAY_HEIGHT` | 显示分辨率 |
| `VNC_DISPLAY` | QEMU VNC display 编号 |
| `VNC_QUALITY` / `VNC_COMPRESSION` | VNC 压缩质量参数 |
| `ADB_FORWARD_ENABLED` | 是否启用 ADB 端口转发 |
| `ADB_HOST_PORT` / `ADB_GUEST_PORT` | ADB 主机/客户机端口 |
| `HOST_FORWARD_TCP` | 额外 TCP 转发规则 |
| `GPU_DEVICE` | QEMU 显卡设备，例如 `VGA`、`virtio-vga` |
| `NET_DEVICE` | 网卡设备，例如 `virtio-net-pci` |
| `ACCEL_MODE` | `auto / kvm / tcg` |
| `DISK_INTERFACE` | `virtio / ide` |
| `VIRTUAL_HW_PROFILE` | `pc-q35-bios / pc-q35-uefi / pc-i440fx-bios / pc-i440fx-uefi` |
| `GUEST_AGENT_ENABLED` | 是否启用客户机 Guest Agent |
| `RESOURCE_POLICY_MODE` | 资源策略：`off / warn / auto / strict` |
| `RESOURCE_RESERVED_CPU_CORES` | 预留给宿主机的 CPU 核数；留空则自动计算 |
| `RESOURCE_RESERVED_MEMORY_MIB` | 预留给宿主机的内存；留空则自动计算 |

### 安装镜像类型说明

现在除了传统 ISO，还支持：

- `*.img`
- `*.raw`
- `*.qcow2`
- `*.vmdk`
- `*.vdi`
- `*.vhd`
- `*.vhdx`

默认情况下：

- `*.iso` 会按 **光驱介质** 挂载
- 上述磁盘镜像会按 **可引导磁盘介质** 挂载
- 如果某些镜像类型判断不符合预期，可以手动设置：

```bash
./vm.sh config-set work INSTALL_MEDIA_TYPE=disk
```

如果你完全不想在启动时挂载安装介质，可以设置：

```bash
./vm.sh config-set work INSTALL_MEDIA_PATH=-
```

等价可选值还包括：

- `none`
- `off`
- `disabled`

如果你的目标是把现有磁盘镜像直接变成该实例的主系统盘，请优先使用 `./vm.sh import-disk ...`，而不是只设置 `INSTALL_MEDIA_PATH`。

### 通过 CLI 修改配置

可以直接编辑 `.env`，也可以通过：

```bash
./vm.sh config-set work CPU_CORES=6 MEMORY_MIB=8192 DISPLAY_MODE=gtk
```

`config-set` 当前允许修改的核心字段包括：

- `CPU_CORES`
- `MEMORY_MIB`
- `DISK_SIZE_GIB`
- `DISK_IMAGE_FORMAT`
- `DISPLAY_MODE`
- `DISPLAY_GL`
- `DISPLAY_WIDTH`
- `DISPLAY_HEIGHT`
- `VNC_DISPLAY`
- `VNC_QUALITY`
- `VNC_COMPRESSION`
- `ADB_FORWARD_ENABLED`
- `ADB_HOST_PORT`
- `ADB_GUEST_PORT`
- `HOST_FORWARD_TCP`
- `GPU_DEVICE`
- `NET_DEVICE`
- `QEMU_BIN`
- `ANDROID_ISO_PATH`
- `ANDROID_ISO_URL`
- `ANDROID_ISO_SHA1`
- `INSTALL_MEDIA_PATH`
- `INSTALL_MEDIA_URL`
- `INSTALL_MEDIA_SHA1`
- `INSTALL_MEDIA_TYPE`
- `INSTALL_ISO_PATH`
- `INSTALL_ISO_URL`
- `INSTALL_ISO_SHA1`
- `GUEST_OS_FAMILY`
- `GUEST_OS_VARIANT`
- `ACCEL_MODE`
- `DISK_INTERFACE`
- `VIRTUAL_HW_PROFILE`
- `GUEST_AGENT_ENABLED`
- `RESOURCE_POLICY_MODE`
- `RESOURCE_RESERVED_CPU_CORES`
- `RESOURCE_RESERVED_MEMORY_MIB`

### 多开场景下的资源策略

如果你担心多开会卡，推荐直接使用默认的：

```bash
RESOURCE_POLICY_MODE=auto
```

可选模式：

```text
off     # 完全关闭资源保护
warn    # 只警告，不调整
auto    # 超预算时自动下调本次启动的 CPU/内存
strict  # 超预算时直接拒绝启动
```

示例：

```bash
./vm.sh config-set work RESOURCE_POLICY_MODE=strict
./vm.sh config-set work RESOURCE_RESERVED_CPU_CORES=2 RESOURCE_RESERVED_MEMORY_MIB=4096
```

推荐的多开优化流程：

```bash
# 1) 先看宿主机预算与已运行实例占用
make doctor

# 2) 再看某个实例的配置值 / 请求值 / 实际启动值
./vm.sh details work

# 3) 最后把推荐值直接写回配置
./vm.sh optimize work
# 或
./vm.sh optimize-many all
```

其中：

- `make doctor` 会输出宿主机总 CPU / 内存、自动预留预算、已运行实例汇总
- `vm.sh details` 会显示 `REQUESTED_*` 与 `EFFECTIVE_*`，便于判断是否经常被自动下调
- `vm.sh optimize` / `vm.sh optimize-many` 适合在批量启动前先统一收紧配置，减少卡顿
- `vm.sh up-many` 现在会做累计预算预检，并自动跳过 `strict` 超预算实例

### 显示行为说明

#### `DISPLAY_MODE=auto`

- 当前 shell 存在图形环境变量 `DISPLAY`：优先使用 GTK 窗口
- 没有图形环境：自动回退为 VNC

#### `AND_VM_NO_POPUP=1`

这是 GUI 内嵌模式常用的高级环境变量。启用后：

- QEMU 不弹原生图形窗口
- 直接走 `-display none -vnc ...`
- 便于 Qt 通过 noVNC 接管画面

### `HOST_FORWARD_TCP` 写法

支持以下形式：

```text
80 443
8080:80 8443:443
auto:80 auto:443
随机:80
```

含义：

- 仅写 `80`：默认等价于 `auto:80`
- `8080:80`：主机 8080 -> 客户机 80
- `auto:443`：自动分配主机端口 -> 客户机 443

### 虚拟硬件档位说明

| 档位 | 适用场景 |
| --- | --- |
| `pc-q35-bios` | 默认通用档位，适合 Android / Linux / Windows |
| `pc-q35-uefi` | 较新的 Linux / Windows 11，更依赖 OVMF |
| `pc-i440fx-bios` | 兼容较老系统 / 老安装盘 |
| `pc-i440fx-uefi` | 老平台 + UEFI 组合 |

> 使用 `uefi` 档位时，宿主机需要能找到 OVMF 固件文件；否则脚本会报错。

---

## 运行数据与目录说明

### 实例数据目录

每个实例都会有独立运行目录：

```text
.andvm/instances/<实例名>/
```

典型内容：

```text
.andvm/instances/<实例名>/
├── disks/system.img
├── runtime/serial.log
├── runtime/launcher.log
├── runtime/qemu.pid
├── runtime/qmp.sock
├── runtime/qga.sock
├── runtime/launch-last.sh
└── instance.env
```

说明：

- `system.img`：客户机磁盘
- `serial.log`：串口日志
- `launcher.log`：后台启动日志（如 `up-bg`）
- `qemu.pid`：QEMU PID 文件
- `qmp.sock`：QMP socket（启用时）
- `qga.sock`：Guest Agent socket（启用时）
- `launch-last.sh`：上次启动命令快照
- `instance.env`：运行时元数据

### 备份 / 快照 / 模板目录

```text
.andvm/backups/<实例名>/
.andvm/snapshots/<实例名>/
.andvm/templates/<模板名>/
.andvm/exports/
```

这些目录中的磁盘复制默认会尽量使用：

- `--reflink=auto`
- `--sparse=always`

以减少复制成本。

如果你执行：

```bash
./scripts/cleanup-local.sh --disks
```

通常会影响这里的：

- `.andvm/instances/<实例名>/disks/system.img`
- `.andvm/instances/<实例名>/disks/` 下的其他磁盘文件（如果存在）

但不会删除：

- `.andvm/backups/`
- `.andvm/snapshots/`
- `.andvm/templates/`
- `.andvm/exports/`

---

## 空间清理与重置项目

详细版文档可查看：[`docs/cleanup.md`](./docs/cleanup.md)

如果你感觉这个仓库“越来越大”，通常主要来自这些位置：

- `iso/`：安装镜像、系统镜像、驱动盘、压缩包
- `.andvm/instances/*/disks/`：实例虚拟磁盘
- `.andvm/backups/` / `.andvm/snapshots/` / `.andvm/templates/` / `.andvm/exports/`
- `.build/`：Qt 桌面端构建产物
- `.venv` / `venv` / `.uv`：本地 Python / uv 环境

### 清理速查表

| 目标 | 是否保留实例配置 | 推荐做法 |
| --- | --- | --- |
| 删除仓库内 uv 环境 | 是 | `./scripts/cleanup-local.sh --uv` |
| 删除某个实例磁盘 | 是 | `./scripts/cleanup-local.sh --disks <实例名>` |
| 删除全部实例磁盘 | 是 | `./scripts/cleanup-local.sh --disks --force-stop` |
| 删除 iso / exports / snapshots | 是 | `./scripts/cleanup-artifacts.sh` |
| 只删某个实例导出包 / 快照 | 是 | `./scripts/cleanup-artifacts.sh --exports --snapshots <实例名>` |
| 轻量重置（保留配置） | 是 | `./scripts/reset-local.sh --light --force-stop` |
| 彻底重置运行数据 | 是 | `./scripts/reset-local.sh --full --force-stop` |
| 彻底重置 + 删除镜像 | 是 | `./scripts/reset-local.sh --full --images --force-stop` |
| 彻底重置 + 删除命名实例配置 | 否（命名实例） | `./scripts/reset-local.sh --full --configs --force-stop` |
| 删除某个实例（含配置） | 否 | `./vm.sh delete <实例名>` |
| 强制删除某个实例（含配置） | 否 | `./vm.sh delete-force <实例名>` |
| 删除 GUI 构建产物 | 是 | 手动删除 `.build/` |
| 删除导出包 | 是 | 手动删除 `.andvm/exports/` 下文件 |
| 删除备份 / 快照 / 模板 | 是 | 手动删除 `.andvm/backups/` / `.andvm/snapshots/` / `.andvm/templates/` |
| 删除大体积 ISO / IMG / ZIP | 是 | 手动删除 `iso/` 中不再需要的镜像文件 |

### 保留配置的轻量重置

如果你只是想：

- 清掉虚拟磁盘
- 清掉 uv 环境
- 保留实例配置、命名、端口等信息

可以按下面做：

```bash
# 先停掉所有实例（即使部分实例本来就没运行也没关系）
./vm.sh stop-many all || true

# 删除全部实例磁盘；若有残留运行进程则自动先停机
./scripts/cleanup-local.sh --disks --force-stop -y

# 删除仓库内 uv / venv 环境
./scripts/cleanup-local.sh --uv -y

# 可选：删除 GUI 构建目录
rm -rf .build
```

适用场景：

- 想重新安装 Android / Linux / Windows 到同一个实例名下
- 想释放磁盘空间，但不想重新配实例配置
- 想清掉本地开发环境再重建

也可以直接使用：

```bash
./scripts/reset-local.sh --light --force-stop
```

如果你希望额外清理导出包和快照，也可以执行：

```bash
./scripts/cleanup-artifacts.sh --exports --snapshots -y
```

### 接近全新的彻底重置

如果你想让仓库状态尽量接近“刚 clone 下来但还没运行过”，可以在确认不再需要已有运行数据后执行：

```bash
# 1) 停止所有实例
./vm.sh stop-many all || true

# 2) 删除仓库内 uv 环境
./scripts/cleanup-local.sh --uv -y

# 3) 删除全部运行数据与构建产物
rm -rf .andvm .build

# 4) 可选：删除下载过的镜像
rm -f iso/*.iso iso/*.img iso/*.qcow2 iso/*.qcow iso/*.raw iso/*.vmdk iso/*.vdi iso/*.vhd iso/*.vhdx iso/*.zip
```

说明：

- 这会删除实例运行数据、磁盘、备份、快照、模板、导出包与 GUI 构建产物
- 默认**不会**删除 `configs/`，因此你的基础配置文件仍保留
- 如果你连 `configs/instances/*.env` 也删掉，就相当于把命名实例配置也一起清空
- 下次重新执行 `sh start.sh` / `./vm.sh create ...` 时，项目会重新创建所需运行目录

也可以直接使用更安全的封装脚本：

```bash
./scripts/reset-local.sh --full --force-stop

# 连 iso 大镜像也一起删除
./scripts/reset-local.sh --full --images --force-stop

# 连命名实例配置也一起清理
./scripts/reset-local.sh --full --images --configs --force-stop
```

如果你不确定是否应该做“彻底重置”，建议优先做上面的“轻量重置”。

---

## 开源发布准备

如果你想把当前项目一键整理成适合上传 GitHub 的公开版本，推荐使用：

```bash
./scripts/prepare-open-source.sh
```

或：

```bash
make prepare-open-source
```

它会：

- 导出一个干净的公开版副本
- 自动排除 `.andvm/`、`.build/`、`docs/p/`、`iso/` 下的大镜像等本地内容
- 保留脚本源码、文档、Qt 工程、`docs/assets/` 展示截图
- 可选在导出目录内执行 `git init`

常见示例：

```bash
# 生成公开版副本
./scripts/prepare-open-source.sh

# 生成副本并初始化 git
./scripts/prepare-open-source.sh --init-git

# 初始化 git 并绑定 GitHub remote
./scripts/prepare-open-source.sh --init-git --remote git@github.com:yourname/OmniVM.git

# 初始化 git 并尝试自动提交
./scripts/prepare-open-source.sh --init-git --commit
```

更详细说明见：[`docs/open-source.md`](./docs/open-source.md)

### 发布前最终检查

在真正上传 GitHub 前，建议再执行一次：

```bash
./scripts/check-open-source.sh
```

或：

```bash
make check-open-source
```

它会检查：

- `LICENSE` 是否存在
- `README.md` / `README.en.md` 是否存在
- README 标题是否为 `OmniVM`
- `docs/assets/` 是否存在截图
- `.gitignore` 是否包含关键忽略规则
- 当前目录中是否仍存在不适合公开发布的目录（如 `.andvm/`、`.build/`、`docs/p/`、大镜像）

如果你是检查导出的公开版目录，也可以执行：

```bash
./scripts/check-open-source.sh --path .publish/open-source/<导出目录>
```

---

## 二次开发与贡献建议

如果你准备继续扩展这个项目，推荐优先从以下几个入口读代码：

### 推荐阅读顺序

1. `scripts/common.sh`  
   负责 QEMU 参数拼装、硬件档位、显示模式、端口转发、磁盘与日志路径等核心逻辑。
2. `vm.sh`  
   负责实例管理、批量操作、备份、快照、模板、APK 安装、指标读取等高级功能。
3. `scripts/run-*.sh`  
   负责不同启动模式的具体调用。
4. `apps/desktop-qt/src/mainwindow.cpp`  
   Qt 桌面端主流程、UI 逻辑、noVNC 集成、日志与状态联动。

### 比较适合继续扩展的方向

- 接入更多客户机预设与安装镜像模板
- 增强 QMP 控制能力
- 增加增量导出、压缩策略与远端分发能力
- 增强 ARM64 启动链路
- 为 GUI 增加真正的截图、录屏、导出日志按钮
- 增加自动化测试与 CI 脚本

### 提交文档时的建议

- README 中的命令尽量保持与当前脚本一致
- 新增功能时同步更新：
  - `README.md`
  - `README.en.md`
  - 必要时更新 `iso/README.md`
- 如果加入新的 GUI 能力，建议同时补：
  - 一张主界面截图
  - 一张功能流程图
  - 一段最短操作路径说明

---

## 常见问题

### 1）提示未找到 QEMU

先执行：

```bash
make doctor
```

确认 `qemu-system-x86_64` 是否在 PATH 中。

### 2）`/dev/kvm` 不可用

这是最常见的性能问题来源。

项目行为：

- `ACCEL_MODE=auto`：自动退回 `tcg`
- `ACCEL_MODE=kvm`：若不可用会直接报错

如果只是想先跑起来，可改成：

```bash
./vm.sh config-set work ACCEL_MODE=tcg
```

### 3）多开实例时怕卡

现在项目内置了宿主机感知的资源策略，默认就是：

```text
RESOURCE_POLICY_MODE=auto
```

你可以先执行：

```bash
make doctor
```

查看：

- 宿主机总 CPU / 内存
- 自动预留资源
- 当前已运行实例汇总
- 当前实例请求值 vs 实际启动值

如果你希望把推荐值直接固化到配置，而不是每次启动时再自动缩容，可以继续执行：

```bash
./vm.sh optimize work
./vm.sh optimize-many all
```

如果你直接执行：

```bash
./vm.sh up-many all
```

CLI 现在也会先做累计预算预检，并把 `strict` 超预算实例自动跳过，避免一口气多开把宿主机拖慢。

如果你希望“宁可不启动，也不要把宿主机拖死”，可以改成：

```bash
./vm.sh config-set work RESOURCE_POLICY_MODE=strict
```

### 4）已经有 `img / qcow2 / raw` 等镜像，怎么直接当系统盘用？

推荐直接使用：

```bash
./vm.sh import-disk myvm ./images/system.qcow2 \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=linux-generic-x86_64
```

这和单纯设置 `INSTALL_MEDIA_PATH=...` 不一样：

- `import-disk`：会把镜像导入为实例自己的主系统盘
- `INSTALL_MEDIA_PATH`：只是把镜像当安装/Live 介质挂载

如果你只是想从现有主盘启动、不再挂载安装介质，也可以额外确认：

```bash
./vm.sh config-set myvm INSTALL_MEDIA_PATH=-
```

### 5）没有图形桌面时怎么查看画面？

如果没有 `DISPLAY`，脚本会自动改走 VNC。

例如 `VNC_DISPLAY=7` 时：

- VNC TCP：`127.0.0.1:5907`
- VNC WebSocket：`127.0.0.1:6107`

### 6）Android ADB 连不上

依次检查：

1. 实例是否已运行：`./vm.sh status <实例名>`
2. 是否启用了 `ADB_FORWARD_ENABLED=1`
3. 宿主机是否安装 `adb`
4. 执行：

```bash
./vm.sh adb <实例名>
```

### 7）`metrics` 没有客户机指标

- Android：通常是 `adb` 未就绪
- Linux / Windows：通常是客户机未安装或未启动 `qemu-guest-agent`
- 宿主机缺少 Python 时，Guest Agent 指标也无法读取

### 8）Windows 安装时看不到磁盘

优先检查两点：

1. 你是否在使用 `DISK_INTERFACE=virtio`
2. `iso/` 目录里是否存在 `virtio-win*.iso`

如果只是想先快速完成安装，可以先改用：

```bash
DISK_INTERFACE=ide
```

### 9）UEFI 启动失败

说明宿主机可能缺少 OVMF 固件，或脚本找不到对应文件。  
若当前不强依赖 UEFI，可先改回 BIOS 档位：

```bash
VIRTUAL_HW_PROFILE=pc-q35-bios
```

### 10）GUI 内嵌画面失败

这不一定表示虚拟机启动失败，常见原因是：

- 未找到 noVNC 目录
- noVNC 本地静态服务端口不可用
- WebSocket / socket 权限受限
- 缺少 `xdotool`

GUI 会自动回退到：

- 原生 QEMU 窗口
- 或右侧日志模式

### 11）自动下载 ISO 失败

可以手动把镜像放到：

```text
iso/android-x86_64-9.0-r2.iso
```

然后重新执行：

```bash
sh start.sh
```

### 12）想快速清掉 uv 环境和虚拟磁盘

如果只是想回收本地空间、保留实例配置，可以使用：

```bash
./scripts/cleanup-local.sh
```

常见用法：

```bash
# 只删 uv 环境
./scripts/cleanup-local.sh --uv

# 只删某个实例的虚拟磁盘
./scripts/cleanup-local.sh --disks android

# 实例在运行时先停机再删
./scripts/cleanup-local.sh --disks --force-stop android
```

如果你是想把实例连同配置一起彻底删除，改用：

```bash
./vm.sh delete <实例名>
```

### 13）想把项目恢复到接近刚 clone 下来的状态

推荐使用：

```bash
./scripts/reset-local.sh --full --images --configs --force-stop
```

它会按你的参数组合，清理：

- `.andvm/`
- `.build/`
- 仓库内 uv 环境
- 可选：`iso/` 下大镜像
- 可选：`configs/instances/*.env`

如果你还想保留命名实例配置，不要加 `--configs`。

---

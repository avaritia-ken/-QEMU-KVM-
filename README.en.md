# OmniVM

> A local **QEMU/KVM** virtual machine manager focused on **Android-x86** by default, while also supporting **Linux / Windows x86_64** guests through custom **ISO / IMG / QCOW2 / RAW / VMDK / VDI / VHD(X)** images.  
> The project is built around **Shell scripts**, does not depend on Docker, and also includes a **Qt Widgets + Qt WebEngine** desktop manager.

**Languages:** [中文](./README.md) | [English](./README.en.md)

---

## Table of Contents

- [Documentation Guide](#documentation-guide)
- [Project Positioning](#project-positioning)
- [Key Features](#key-features)
- [Default Image](#default-image)
- [Requirements](#requirements)
- [Project Layout](#project-layout)
- [Architecture and Flow Diagrams](#architecture-and-flow-diagrams)
- [Entry Points](#entry-points)
- [Quick Start: Default Android-x86](#quick-start-default-android-x86)
- [Multi-instance CLI Management](#multi-instance-cli-management)
- [Local cleanup: uv environments and VM disks](#local-cleanup-uv-environments-and-vm-disks)
- [Linux / Windows Examples](#linux--windows-examples)
- [Qt Desktop Manager](#qt-desktop-manager)
- [Screenshots](#screenshots)
- [Screenshot Asset Guide](./docs/screenshots.en.md)
- [Configuration](#configuration)
- [Runtime Data Layout](#runtime-data-layout)
- [Storage cleanup and project reset](#storage-cleanup-and-project-reset)
- [Detailed cleanup guide](./docs/cleanup.en.md)
- [Open-source publishing prep](#open-source-publishing-prep)
- [Open-source publishing guide](./docs/open-source.en.md)
- [License](./LICENSE)
- [Development Notes](#development-notes)
- [FAQ](#faq)

---

## Documentation Guide

Recommended reading order:

1. **Just want to boot something quickly** → [Quick Start: Default Android-x86](#quick-start-default-android-x86)
2. **Need multiple instances** → [Multi-instance CLI Management](#multi-instance-cli-management)
3. **Need Linux / Windows guests** → [Linux / Windows Examples](#linux--windows-examples)
4. **Prefer a GUI** → [Qt Desktop Manager](#qt-desktop-manager)
5. **Want to customize or extend the project** → [Configuration](#configuration) and [Development Notes](#development-notes)
6. **Want the screenshot naming and asset rules** → [`docs/screenshots.en.md`](./docs/screenshots.en.md)
7. **Need to reclaim space or reset the repo** → [Storage cleanup and project reset](#storage-cleanup-and-project-reset) or [`docs/cleanup.en.md`](./docs/cleanup.en.md)
8. **Want to publish to GitHub** → [Open-source publishing prep](#open-source-publishing-prep) or [`docs/open-source.en.md`](./docs/open-source.en.md)

---

## Project Positioning

`OmniVM` is designed for scenarios such as:

- Quickly booting Android-x86 VMs on a **Linux host**
- Managing multiple Android / Linux / Windows guests with one toolset
- Building a local Android automation / APK testing environment
- Using a **Qt GUI** while keeping all shell-based workflows available
- Extending the project with your own scripts and higher-level tooling

Current assumptions:

- The host is **Linux**
- The main execution target is **x86_64 QEMU** (`qemu-system-x86_64` by default)
- **KVM** is preferred, with automatic fallback to **TCG**
- No Docker is used; QEMU is launched directly from host scripts

> Note: the Qt wizard shows some ARM64-related placeholders, but the actual launch flow is still centered on **x86_64** guests.

---

## Key Features

### Shell / CLI

- One-command startup: `sh start.sh`
- Automatic Android-x86 ISO detection and download
- Automatic virtual disk creation
- Multiple launch modes: `live / install / run / auto`
- Multi-instance management: create, clone, rename, delete, batch start, batch stop
- Backup / restore
- Snapshot / restore / delete
- Template (golden image) creation and batch instantiation
- Local cleanup: remove repo-local uv environments and instance disks in one step
- Import an existing disk image as the instance's main system disk (`img / raw / qcow2 / vmdk / vdi / vhd / vhdx`)
- Export/package an instance as `tar / tar.gz` and import it as a new instance
- Export supports explicit format and compression-level control
- Android ADB connection and APK installation
- Runtime status and metrics inspection
- In-place configuration updates via `vm.sh config-set`

### VM Capabilities

- Guest families: `android`, `linux`, `windows`
- Hardware profiles:
  - `pc-q35-bios`
  - `pc-q35-uefi`
  - `pc-i440fx-bios`
  - `pc-i440fx-uefi`
- Display modes: `auto / gtk / vnc`
- Fixed or automatic TCP forwarding
- Android ADB port forwarding
- Guest metrics via ADB or Guest Agent
- Automatic `iso/virtio-win*.iso` mounting during Windows installation when available
- Installation media is not limited to ISO: `img / raw / qcow2 / vmdk / vdi / vhd / vhdx` are also supported
- Host-aware CPU / memory protection for multi-instance workloads

### Qt Desktop Manager

- Instance list, search, and filtering
- Create / import existing disk image / clone / template-based creation
- The creation wizard supports install-media, disk-import, template, and clone flows
- The GUI can export an instance package and import an existing package directly
- Batch start, batch stop, batch rename
- Start, suspend, resume, stop, inspect status
- Edit instance configuration
- View runtime logs, serial logs, and instance directories
- Backup / restore, snapshot / restore, template management
- Install one or multiple APKs
- Chinese / English UI switching
- Experimental embedded console area: prefers **noVNC**, falls back to native QEMU window or logs

---

## Default Image

The default Android installer currently used by the project is:

- File: `iso/android-x86_64-9.0-r2.iso`
- Source: Android-x86 9.0-r2
- SHA1: `1cc85b5ed7c830ff71aecf8405c7281a9c995aa0`

Default base config:

- `configs/android-x86.env`

The built-in download script uses the URL and mirror list from that config.

> Existing `aosp_arm64-*.zip` / `gsi_*.zip` files in the repository are not directly bootable installation ISOs for the current x86_64 QEMU flow, so they are not used by default scripts.

---

## Requirements

### Core dependencies

| Component | Required | Notes |
| --- | --- | --- |
| `bash` | Yes | All main scripts rely on bash |
| `qemu-system-x86_64` | Yes | Main hypervisor binary |
| `qemu-img` | Recommended | Creates `qcow2` disks; if missing, the project falls back to sparse raw disks via `truncate` |
| `make` | Optional | Convenience entry points |
| `python3` | Recommended / partly required | Used by config editing logic and the GUI's local noVNC static server |
| `adb` | Recommended for Android workflows | Needed for `vm.sh adb`, APK installation, and Android guest metrics |

### Optional dependencies

| Component | Purpose |
| --- | --- |
| `/dev/kvm` | Hardware acceleration |
| `OVMF` | Required for UEFI profiles |
| `iso/virtio-win*.iso` | Windows VirtIO driver ISO |
| `xdotool` | Helps the Qt manager embed native QEMU windows |
| `third_party/noVNC` or system noVNC | Embedded web console |

### Extra requirements for the Qt GUI

- `qmake6` or `qmake`
- Qt modules:
  - `Qt Widgets`
  - `Qt Network`
  - `Qt WebEngine`
  - `Qt WebEngineWidgets`

Launch the GUI with:

```bash
sh gui.sh
```

---

## Project Layout

```text
OmniVM/
├── README.md
├── README.en.md
├── Makefile
├── start.sh
├── run.sh
├── vm.sh
├── gui.sh
├── configs/
├── scripts/
├── apps/desktop-qt/
├── third_party/noVNC/
├── iso/
├── docs/assets/
└── .andvm/
```

---

## Architecture and Flow Diagrams

### Overall architecture

```mermaid
flowchart LR
    U[User] --> A[start.sh / run.sh]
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
    H --> J[configs/*.env]
    H --> K[.andvm runtime data]

    I --> L[GTK / VNC / noVNC]
    I --> M[system.img]
    I --> N[logs / PID / QMP / QGA]
```

### Default startup flow

```mermaid
flowchart TD
    A[sh start.sh] --> B{Instance argument provided?}
    B -- Yes --> C[vm.sh up instance]
    B -- No --> D[run.sh]
    D --> E[Pick config file]
    E --> F{Installer media exists?}
    F -- No --> G[Download Android-x86 installer ISO]
    F -- Yes --> H[Prepare virtual disk]
    G --> H
    H --> I[run-auto.sh]
    I --> J{Disk bootable?}
    J -- Yes --> K[Boot from disk]
    J -- No --> L[Fall back to installer media for install/live]
```

### GUI control flow

```mermaid
flowchart LR
    A[Qt Desktop] --> B[vm.sh / scripts]
    B --> C[QEMU]
    C --> D{Display mode}
    D --> E[Native GTK window]
    D --> F[VNC / WebSocket]
    F --> G[noVNC]
    G --> H[Qt WebEngine embedded console]
```

---

## Entry Points

### `sh start.sh`

Best for everyday use.

```bash
sh start.sh
```

Behavior:

1. If you pass an argument, it behaves like `./vm.sh up <instance>`
2. Without an argument, it delegates to `run.sh`

### `sh run.sh`

Lower-level one-click launcher. It picks config in this order:

1. `configs/default.env`
2. If `configs/instances/` contains exactly one `.env`, use that instance
3. Otherwise fall back to `configs/android-x86.env`

Then it:

- checks whether the default installer media exists
- downloads the Android-x86 ISO when needed
- prepares the disk
- launches `scripts/run-auto.sh`

### `./vm.sh`

Main CLI entry point for multi-instance and advanced management.

### `make`

Common shortcuts:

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

## Quick Start: Default Android-x86

### 1. Check your host

```bash
make doctor
```

### 2. Boot it

```bash
sh start.sh
```

The script will automatically:

1. check `iso/android-x86_64-9.0-r2.iso`
2. download it if missing
3. create the virtual disk
4. launch QEMU in “boot from disk first, fall back to installer media when needed” mode

### 3. Install Android-x86 on first boot

Typical flow:

1. Select `Installation - Install Android-x86 to harddisk`
2. Pick the virtual disk / partition
3. Format it as `ext4`
4. Install `GRUB`
5. Optionally allow `/system` to be writable
6. Shut down after installation
7. Start again:

```bash
sh start.sh
```

### 4. Connect ADB

```bash
make adb
```

Default mapping:

```text
127.0.0.1:5555 -> guest:5555
```

### 5. Check status

```bash
make status
```

---

## Multi-instance CLI Management

Common commands:

```bash
./vm.sh list
./vm.sh create work
./vm.sh create-wizard work <iso|media|import|template|clone> <source|-> [KEY=VALUE...]
./vm.sh import-disk work ./images/work.qcow2 [KEY=VALUE...]
./vm.sh export work [./release/work.tar.gz] [FORMAT=tar|tar.gz] [COMPRESS_LEVEL=1-9]
./vm.sh import-package work-copy ./release/work.tar.gz [KEY=VALUE...]
./vm.sh exports
./vm.sh clone work2 default
./vm.sh up work
./vm.sh up-bg work
./vm.sh up-many default work work2
./vm.sh status work
./vm.sh status all
./vm.sh metrics work
./vm.sh suspend work
./vm.sh resume work
./vm.sh stop work
./vm.sh stop-many all
./vm.sh rename work work-new
./vm.sh delete work-new
./scripts/cleanup-local.sh
./scripts/cleanup-artifacts.sh
./vm.sh config-set work CPU_CORES=6 MEMORY_MIB=8192
./vm.sh optimize work
./vm.sh optimize-many work work2
./vm.sh optimize-many all
./vm.sh adb work
./vm.sh install-apk work ./demo.apk
./vm.sh install-apks work a.apk b.apk
```

### Local cleanup: uv environments and VM disks

If you want to quickly reclaim local development space, use:

```bash
./scripts/cleanup-local.sh
```

The script is designed for two kinds of cleanup:

- repo-local **uv / Python virtual environment directories**: `.venv` / `venv` / `.uv`
- instance **virtual disk files** under paths such as `.andvm/instances/<name>/disks/*`

Common examples:

```bash
# show help
./scripts/cleanup-local.sh --help

# default: clean repo-local uv envs + all instance disks
./scripts/cleanup-local.sh

# clean only uv environments
./scripts/cleanup-local.sh --uv

# clean only one instance disk
./scripts/cleanup-local.sh --disks android

# clean all instance disks; stop running instances first if needed
./scripts/cleanup-local.sh --disks --force-stop

# skip confirmation
./scripts/cleanup-local.sh --disks android -y

# make entry
make clean-local
make clean-artifacts
make reset-local
make prepare-open-source
make check-open-source
```

Arguments:

| Argument | Meaning |
| --- | --- |
| `--uv` | clean only repo-local `.venv` / `venv` / `.uv` directories |
| `--disks` | clean only VM disk files |
| `--force-stop` | stop running instances before removing their disks |
| `-y`, `--yes` | skip the confirmation prompt |
| `[instance ...]` | clean only the specified instance disks; omit to process all configured instances |

Notes:

- the script shows a deletion plan first and asks for confirmation by default
- use `-y` / `--yes` to skip the prompt
- if an instance is running, its disk cannot be removed until it is stopped; use `--force-stop` to stop it automatically
- the script only deletes paths **inside this repository**
- it does **not** remove:
  - instance config files
  - backups / snapshots / templates
  - exported packages
  - installer images under `iso/`
  - global uv cache or system-wide Python environments

Difference vs `vm.sh delete`:

- `./vm.sh delete <name>` removes the whole instance directory and config
- `./scripts/cleanup-local.sh --disks <name>` removes only the disk files and keeps the config

So if you want to wipe a system disk and reinstall, `cleanup-local.sh` is the better fit.  
If you want to remove the instance completely, use `vm.sh delete` or `vm.sh delete-force`.

### Targeted cleanup: images / exports / snapshots

If you mainly want to reclaim space from:

- large image/archive files under `iso/`
- exported packages under `.andvm/exports/`
- snapshot directories under `.andvm/snapshots/`

use:

```bash
./scripts/cleanup-artifacts.sh
```

Common examples:

```bash
# default: clean iso + exports + snapshots
./scripts/cleanup-artifacts.sh

# iso only
./scripts/cleanup-artifacts.sh --iso

# one instance's exported packages only
./scripts/cleanup-artifacts.sh --exports android

# one instance's snapshot directory only
./scripts/cleanup-artifacts.sh --snapshots android
```

For more detail, see [`docs/cleanup.en.md`](./docs/cleanup.en.md).

Backups / snapshots / templates:

```bash
./vm.sh backup work
./vm.sh backups work
./vm.sh restore work <backup-name>
./vm.sh snapshot work before-test
./vm.sh restore-snapshot work before-test
./vm.sh template work office-base
./vm.sh templates
./vm.sh create-from-template worker-1 office-base
./vm.sh create-many-from-template office-base worker-1 worker-2 worker-3
```

Export / package / migrate an instance:

```bash
./vm.sh export work
```

By default, the archive is written to:

```text
.andvm/exports/work-<timestamp>.tar.gz
```

You can also choose the output path explicitly:

```bash
./vm.sh export work ./release/work-lab.tar.gz
# or
./vm.sh package work ./release/work-lab.tar
```

If you want to control format or compression level explicitly:

```bash
./vm.sh export work FORMAT=tar
./vm.sh export work ./release/work-lab FORMAT=tar.gz COMPRESS_LEVEL=9
```

The exported package normally contains:

- `config.env` — portable config
- `instance-config.env` — copy of the original instance config
- `system.img` — the main system disk, when present
- `manifest.env`
- `README.txt`

Import it as a new instance:

```bash
./vm.sh import-package work-copy ./release/work-lab.tar.gz \
  CPU_CORES=2 \
  MEMORY_MIB=2048
```

During import, the project will:

1. create a new instance name and instance directory
2. reassign `ADB_HOST_PORT` / `VNC_DISPLAY`
3. import the packaged main system disk
4. apply the package's portable config
5. then apply any `KEY=VALUE` overrides passed on the command line

Notes:

- the source instance must be stopped before export
- the package contains the **main system disk** by default, not external installer ISO files
- for portability, the package's portable config disables installer-media mounting by default
- use `./vm.sh exports` to list packages under the default export directory
- `COMPRESS_LEVEL` only applies to `tar.gz`, with a valid range of `1-9`

Import an existing disk image as the main system disk:

```bash
./vm.sh import-disk ubuntu-cloud iso/noble-server-cloudimg-amd64.img \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64 \
  VIRTUAL_HW_PROFILE=pc-q35-uefi \
  CPU_CORES=2 \
  MEMORY_MIB=2048
```

What it does:

1. creates the instance config and ports
2. copies/converts the source image into that instance's `system.img`
3. disables installer media automatically (`INSTALL_MEDIA_PATH=-`)
4. infers and writes `DISK_SIZE_GIB`
5. writes `DISK_IMAGE_FORMAT`

Notes:

- when `qemu-img` is available, the imported disk is converted to `qcow2`
- without `qemu-img`, only direct `raw / img` import is supported
- the original source image is not modified in place
- the wizard equivalent is:

```bash
./vm.sh create-wizard ubuntu-cloud import iso/noble-server-cloudimg-amd64.img \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64
```

Port allocation rules:

- `ADB_HOST_PORT` starts from `5555`
- `VNC_DISPLAY` starts from `7`
- VNC TCP port = `5900 + VNC_DISPLAY`
- VNC WebSocket port = `6100 + VNC_DISPLAY`

The launch flow now also evaluates:

- total host CPU / memory
- reserved CPU / memory for the host
- total CPU / memory already consumed by running instances

Default policy:

```text
RESOURCE_POLICY_MODE=auto
```

Meaning:

- if the requested shape fits in the safe budget, launch as configured
- if it exceeds the safe budget, the launch-time CPU / memory values are reduced automatically
- the config file is not forcibly rewritten, while runtime metadata stores both requested and effective values

If you want to write the recommended shape back into config files directly, so future multi-instance launches do not need to auto-shrink again, run:

```bash
./vm.sh optimize work
./vm.sh optimize-many work work2
./vm.sh optimize-many all
```

To inspect the configured shape, requested shape, effective launch shape, and the current budget for one instance, run:

```bash
./vm.sh details work
```

In addition, `./vm.sh up-many ...` now performs an **aggregate budget pre-check**:

- it simulates the available budget in batch-start order
- over-budget instances under `strict` are skipped automatically
- instances under `auto` are reported in advance when they will be downscaled
- predicted usage from earlier instances in the batch is passed into later launches, making fast back-to-back starts safer

---

## Linux / Windows Examples

If your goal is to mount an image as **read-only install/live media**, use:

```bash
INSTALL_MEDIA_PATH=/path/to/your/image
# Set this explicitly when needed
INSTALL_MEDIA_TYPE=disk
```

If your goal is to make an existing image become the instance's **main system disk**, prefer:

```bash
./vm.sh import-disk <instance> <disk-image> [KEY=VALUE...]
```

### Ubuntu 24.04 example

```bash
./vm.sh create ubuntu24 \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64 \
  INSTALL_MEDIA_PATH=iso/ubuntu-24.04-desktop-amd64.iso \
  VIRTUAL_HW_PROFILE=pc-q35-uefi \
  CPU_CORES=4 \
  MEMORY_MIB=4096 \
  DISK_SIZE_GIB=48

./vm.sh install ubuntu24
./vm.sh up ubuntu24
```

For richer guest metrics, install and start `qemu-guest-agent` inside the guest.

### Existing cloud image / QCOW2 example

```bash
./vm.sh import-disk ubuntu-cloud iso/noble-server-cloudimg-amd64.img \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=ubuntu-24.04-x86_64 \
  VIRTUAL_HW_PROFILE=pc-q35-uefi \
  CPU_CORES=2 \
  MEMORY_MIB=2048

./vm.sh up ubuntu-cloud
```

If you import `qcow2`, `vmdk`, `vhdx`, or similar formats, installing `qemu-img` on the host is strongly recommended so the project can convert them into the instance's own `qcow2` system disk.

### Windows example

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

./vm.sh install win10
```

If you prefer VirtIO disks, place `virtio-win*.iso` under `iso/` so the installer can mount the driver ISO automatically.

---

## Qt Desktop Manager

Start it with:

```bash
sh gui.sh
```

> Note: cleanup / reset workflows are currently still best handled through the CLI,
> such as `./scripts/cleanup-local.sh`, `./scripts/cleanup-artifacts.sh`, and `./scripts/reset-local.sh`.

or:

```bash
make gui
```

Build output:

```text
.build/desktop-qt/
```

Main capabilities:

- instance list / search / filters
- create / import disk image / clone / template workflows
- the creation wizard now applies more conservative host-aware CPU / memory defaults
- the creation wizard can create from install media, an existing disk image, a template, or a cloned instance
- disk-import mode copies/converts the selected `img / qcow2 / raw ...` into the instance's main system disk and disables installer media automatically
- the GUI can export instance packages and import existing packages directly
- start / background start / install-media mode / live-media mode
- batch start / batch stop / batch rename
- suspend / resume / stop / delete
- config editing
- the GUI config area now shows host budget, predicted launch shape, and oversubscription risk
- an **Optimize resources** button can write recommended CPU / memory values back into the instance config
- single-instance launches prompt for resource-risk confirmation, and batch starts now run an aggregate budget pre-check first
- high-risk launches are warned in advance; strict mode blocks them directly
- runtime status page, launcher log, serial log
- backup / restore / snapshot / template operations
- APK installation
- Chinese / English UI toggle

### Operations not currently exposed directly in the GUI

The GUI is currently focused on **instance management and runtime control**. These tasks are still better handled from the CLI:

- repo-level cleanup / reset:
  - `./scripts/cleanup-local.sh`
  - `./scripts/cleanup-artifacts.sh`
  - `./scripts/reset-local.sh`
- bulk cleanup of large files under `iso/`, exported packages under `.andvm/exports/`, and snapshot directories under `.andvm/snapshots/`
- repository health-check / download workflows:
  - `make doctor`
  - `make download`
- resetting the repository close to a fresh clone

In short:

- **create / start / stop / configure / backup / snapshot / template / import/export instance packages** → GUI is a good fit
- **repo maintenance / space cleanup / full reset** → CLI is still the better fit

### Embedded console behavior

The GUI tries this order:

1. set `AND_VM_NO_POPUP=1`
2. expose QEMU via VNC WebSocket
3. render it inside Qt using **noVNC + Qt WebEngine**

If that fails, it falls back to:

- the native QEMU window
- or a log/status-only view

### noVNC lookup order

- `$NOVNC_ROOT`
- `./third_party/noVNC`
- `./noVNC`
- `~/noVNC`
- `/usr/share/novnc`
- `/usr/share/noVNC`

---

## Screenshots

The following screenshots are ready to display directly on GitHub:

For the fuller screenshot inventory and naming conventions, see [`docs/screenshots.en.md`](./docs/screenshots.en.md)

### 1. Main Qt overview

This view shows:

- the left-side instance summary, working directory, and instance list
- the top toolbar
- the right-side control / status area

![Main Qt overview](./docs/assets/omnivm-qt-01-overview.png)

### 2. Top actions menu

This screenshot shows quick GUI entry points for common actions such as:

- creating a new system instance
- start / stop / suspend / resume
- import / export instance packages
- install media / live media / ADB connection

![Qt actions menu](./docs/assets/omnivm-qt-02-actions-menu.png)

### 3. New VM wizard

The wizard currently supports:

- install from media
- import an existing disk image
- create from template
- clone an existing instance

and guides the user through:

- guest system type
- name and source
- CPU / memory / disk
- display and network settings

![New VM wizard](./docs/assets/omnivm-qt-03-create-wizard.png)

### 4. Embedded Android boot view

This screenshot shows:

- the guest display area embedded on the right side of the GUI
- Android during boot
- the overall desktop-app + guest-display integration effect

![Embedded Android boot view](./docs/assets/omnivm-qt-04-android-boot.png)

### 5. Android welcome screen

This screenshot shows:

- the Android first-run welcome page
- a real guest screen inside the embedded display area
- a closer-to-final end-user GUI view

![Android welcome screen](./docs/assets/omnivm-qt-05-android-welcome.png)

Current release-ready screenshots under `docs/assets/` (in display order):

| File | Content |
| --- | --- |
| `docs/assets/omnivm-qt-01-overview.png` | Main Qt overview |
| `docs/assets/omnivm-qt-02-actions-menu.png` | Top actions menu |
| `docs/assets/omnivm-qt-03-create-wizard.png` | Instance creation wizard |
| `docs/assets/omnivm-qt-04-android-boot.png` | Embedded Android boot view |
| `docs/assets/omnivm-qt-05-android-welcome.png` | Android welcome screen |

The original raw screenshots are still kept under `docs/p/`, using the unified `omnivm-qt-<index>-<scene>-raw.png` naming style:

```text
docs/p/omnivm-qt-01-overview-raw.png
docs/p/omnivm-qt-02-actions-menu-raw.png
docs/p/omnivm-qt-03-create-wizard-raw.png
docs/p/omnivm-qt-04-android-boot-raw.png
docs/p/omnivm-qt-05-android-welcome-raw.png
```

---

## Configuration

### Config layers

Base config:

```text
configs/android-x86.env
```

Named instances:

```text
configs/instances/<instance>.env
```

Optional default instance:

```text
configs/default.env
```

### Common fields

| Key | Meaning |
| --- | --- |
| `GUEST_OS_FAMILY` | `android / linux / windows` |
| `GUEST_OS_VARIANT` | Guest variant id |
| `INSTALL_MEDIA_PATH` | Installation-media path; supports `iso / img / raw / qcow2 / vmdk / vdi / vhd / vhdx`; set `- / none / off / disabled` to disable mounting |
| `INSTALL_MEDIA_TYPE` | Installation media type: `auto / cdrom / disk` |
| `INSTALL_ISO_PATH` | Legacy-compatible installer ISO field; still supported when `INSTALL_MEDIA_PATH` is unset |
| `DISK_IMAGE_FORMAT` | Main system-disk format, commonly `qcow2 / raw`; written automatically after disk import |
| `CPU_CORES` | vCPU count |
| `MEMORY_MIB` | Memory size in MiB |
| `DISK_SIZE_GIB` | Disk size in GiB |
| `DISPLAY_MODE` | `auto / gtk / vnc` |
| `DISPLAY_GL` | GTK GL toggle |
| `DISPLAY_WIDTH` / `DISPLAY_HEIGHT` | Resolution |
| `VNC_DISPLAY` | QEMU VNC display number |
| `ADB_FORWARD_ENABLED` | Enable ADB forwarding |
| `ADB_HOST_PORT` / `ADB_GUEST_PORT` | ADB host / guest ports |
| `HOST_FORWARD_TCP` | Extra TCP forwarding rules |
| `GPU_DEVICE` | QEMU GPU device |
| `NET_DEVICE` | QEMU NIC device |
| `ACCEL_MODE` | `auto / kvm / tcg` |
| `DISK_INTERFACE` | `virtio / ide` |
| `VIRTUAL_HW_PROFILE` | Hardware profile |
| `GUEST_AGENT_ENABLED` | Guest Agent toggle |
| `RESOURCE_POLICY_MODE` | Resource policy: `off / warn / auto / strict` |
| `RESOURCE_RESERVED_CPU_CORES` | CPU cores reserved for the host; empty means auto |
| `RESOURCE_RESERVED_MEMORY_MIB` | Memory reserved for the host; empty means auto |

### Installation-media types

Besides traditional ISO files, the project also supports:

- `*.img`
- `*.raw`
- `*.qcow2`
- `*.vmdk`
- `*.vdi`
- `*.vhd`
- `*.vhdx`

By default:

- `*.iso` is mounted as **CD-ROM media**
- the disk-image formats above are mounted as **bootable disk media**
- if auto-detection is not what you want, you can force it with:

```bash
./vm.sh config-set work INSTALL_MEDIA_TYPE=disk
```

If you do not want any installer media mounted at boot time, set:

```bash
./vm.sh config-set work INSTALL_MEDIA_PATH=-
```

Equivalent values also include:

- `none`
- `off`
- `disabled`

If you want an existing disk image to become the instance's main system disk, prefer `./vm.sh import-disk ...` instead of only setting `INSTALL_MEDIA_PATH`.

Update config through CLI:

```bash
./vm.sh config-set work CPU_CORES=6 MEMORY_MIB=8192 DISPLAY_MODE=gtk
```

### Resource policy for multi-instance setups

If you are worried about host lag when multiple VMs run at once, keep:

```bash
RESOURCE_POLICY_MODE=auto
```

Available modes:

```text
off     # disable protection
warn    # only warn
auto    # reduce launch-time CPU/memory when over budget
strict  # refuse to start when over budget
```

Examples:

```bash
./vm.sh config-set work RESOURCE_POLICY_MODE=strict
./vm.sh config-set work RESOURCE_RESERVED_CPU_CORES=2 RESOURCE_RESERVED_MEMORY_MIB=4096
```

Recommended workflow before launching many instances:

```bash
# 1) inspect host budget and current running usage
make doctor

# 2) inspect one instance's configured/requested/effective values
./vm.sh details work

# 3) write back recommended values
./vm.sh optimize work
# or
./vm.sh optimize-many all
```

In practice:

- `make doctor` shows total host CPU / memory, reserved host budget, and running-instance totals
- `vm.sh details` exposes `REQUESTED_*` and `EFFECTIVE_*`, making repeated auto-downscaling easy to spot
- `vm.sh optimize` / `vm.sh optimize-many` help tighten configs before a batch launch, reducing host lag
- `vm.sh up-many` now performs an aggregate budget pre-check and automatically skips `strict` over-budget instances

### `HOST_FORWARD_TCP` examples

```text
80 443
8080:80 8443:443
auto:80 auto:443
随机:80
```

### UEFI note

UEFI profiles require OVMF firmware to be available on the host. If not, switch back to BIOS, for example:

```bash
./vm.sh config-set work VIRTUAL_HW_PROFILE=pc-q35-bios
```

---

## Runtime Data Layout

Per-instance runtime directory:

```text
.andvm/instances/<instance>/
├── disks/system.img
├── runtime/serial.log
├── runtime/launcher.log
├── runtime/qemu.pid
├── runtime/qmp.sock
├── runtime/qga.sock
├── runtime/launch-last.sh
└── instance.env
```

Backup / snapshot / template directories:

```text
.andvm/backups/<instance>/
.andvm/snapshots/<instance>/
.andvm/templates/<template>/
.andvm/exports/
```

`./scripts/cleanup-local.sh --disks` usually affects:

- `.andvm/instances/<instance>/disks/system.img`
- other files under `.andvm/instances/<instance>/disks/`, when present

It does not remove:

- `.andvm/backups/`
- `.andvm/snapshots/`
- `.andvm/templates/`
- `.andvm/exports/`

---

## Storage cleanup and project reset

For a more detailed walkthrough, see [`docs/cleanup.en.md`](./docs/cleanup.en.md).

If this repository starts to feel "too large", the biggest space consumers are usually:

- `iso/` — installer ISOs, guest images, driver media, downloaded archives
- `.andvm/instances/*/disks/` — instance virtual disks
- `.andvm/backups/` / `.andvm/snapshots/` / `.andvm/templates/` / `.andvm/exports/`
- `.build/` — Qt desktop build artifacts
- `.venv` / `venv` / `.uv` — local Python / uv environments

### Cleanup quick reference

| Goal | Keep instance configs? | Recommended action |
| --- | --- | --- |
| Remove repo-local uv environments | Yes | `./scripts/cleanup-local.sh --uv` |
| Remove one instance disk | Yes | `./scripts/cleanup-local.sh --disks <instance>` |
| Remove all instance disks | Yes | `./scripts/cleanup-local.sh --disks --force-stop` |
| Remove iso / exports / snapshots | Yes | `./scripts/cleanup-artifacts.sh` |
| Remove one instance's exports / snapshots | Yes | `./scripts/cleanup-artifacts.sh --exports --snapshots <instance>` |
| Lightweight reset (keep configs) | Yes | `./scripts/reset-local.sh --light --force-stop` |
| Full runtime-data reset | Yes | `./scripts/reset-local.sh --full --force-stop` |
| Full reset + remove downloaded images | Yes | `./scripts/reset-local.sh --full --images --force-stop` |
| Full reset + remove named-instance configs | No (for named instances) | `./scripts/reset-local.sh --full --configs --force-stop` |
| Remove one instance including config | No | `./vm.sh delete <instance>` |
| Force-remove one instance including config | No | `./vm.sh delete-force <instance>` |
| Remove GUI build artifacts | Yes | manually delete `.build/` |
| Remove exported packages | Yes | manually delete files under `.andvm/exports/` |
| Remove backups / snapshots / templates | Yes | manually delete `.andvm/backups/`, `.andvm/snapshots/`, `.andvm/templates/` |
| Remove large ISO / IMG / ZIP files | Yes | manually delete unused files under `iso/` |

### Lightweight reset while keeping configs

If you only want to:

- wipe virtual disks
- remove uv environments
- keep instance names, configs, and port assignments

use this flow:

```bash
# stop all instances first
./vm.sh stop-many all || true

# remove all instance disks; stop leftover running instances if necessary
./scripts/cleanup-local.sh --disks --force-stop -y

# remove repo-local uv / venv environments
./scripts/cleanup-local.sh --uv -y

# optional: remove GUI build artifacts
rm -rf .build
```

Useful when:

- you want to reinstall Android / Linux / Windows into the same logical instance
- you want to reclaim disk space without rewriting configs
- you want to rebuild the local development environment from scratch

You can also use the wrapper script directly:

```bash
./scripts/reset-local.sh --light --force-stop
```

If you also want to clear exported packages and snapshots:

```bash
./scripts/cleanup-artifacts.sh --exports --snapshots -y
```

### Near-fresh full reset

If you want the repository to be as close as possible to a fresh clone, and you are sure you no longer need current runtime data:

```bash
# 1) stop all instances
./vm.sh stop-many all || true

# 2) remove repo-local uv environments
./scripts/cleanup-local.sh --uv -y

# 3) remove runtime data and build artifacts
rm -rf .andvm .build

# 4) optional: remove downloaded images
rm -f iso/*.iso iso/*.img iso/*.qcow2 iso/*.qcow iso/*.raw iso/*.vmdk iso/*.vdi iso/*.vhd iso/*.vhdx iso/*.zip
```

Notes:

- this removes runtime data, disks, backups, snapshots, templates, exports, and GUI build output
- it does **not** delete `configs/` by default
- if you also remove `configs/instances/*.env`, named-instance configs are gone too
- the next `sh start.sh` or `./vm.sh create ...` run will recreate the required runtime directories

You can also use the safer wrapper:

```bash
./scripts/reset-local.sh --full --force-stop

# also remove large ISO / IMG / ZIP files
./scripts/reset-local.sh --full --images --force-stop

# also remove named-instance configs
./scripts/reset-local.sh --full --images --configs --force-stop
```

If you are not sure whether you need a full reset, start with the lightweight reset first.

---

## Open-source publishing prep

If you want a one-command way to prepare this project for GitHub publishing, use:

```bash
./scripts/prepare-open-source.sh
```

or:

```bash
make prepare-open-source
```

It will:

- export a clean public-ready copy
- automatically exclude `.andvm/`, `.build/`, `docs/p/`, and large local media under `iso/`
- keep the scripts, docs, Qt project, and presentation screenshots under `docs/assets/`
- optionally initialize git inside the exported directory

Common examples:

```bash
# generate a clean public snapshot
./scripts/prepare-open-source.sh

# generate it and initialize git
./scripts/prepare-open-source.sh --init-git

# initialize git and bind a GitHub remote
./scripts/prepare-open-source.sh --init-git --remote git@github.com:yourname/OmniVM.git

# initialize git and try to create the first commit
./scripts/prepare-open-source.sh --init-git --commit
```

For more detail, see [`docs/open-source.en.md`](./docs/open-source.en.md).

### Final pre-publish check

Before you actually push to GitHub, it is recommended to run:

```bash
./scripts/check-open-source.sh
```

or:

```bash
make check-open-source
```

It checks:

- whether `LICENSE` exists
- whether `README.md` / `README.en.md` exist
- whether the README title is `OmniVM`
- whether screenshots exist under `docs/assets/`
- whether `.gitignore` contains key ignore rules
- whether the current directory still contains content that is usually not suitable for public publishing (such as `.andvm/`, `.build/`, `docs/p/`, and large images)

If you want to validate an exported public snapshot, you can also run:

```bash
./scripts/check-open-source.sh --path .publish/open-source/<export-dir>
```

---

## Development Notes

Recommended reading order for contributors:

1. `scripts/common.sh` — QEMU argument composition, hardware profiles, display, networking, runtime paths
2. `vm.sh` — instance lifecycle, backup, snapshot, template, APK installation, metrics
3. `scripts/run-*.sh` — concrete launch flows
4. `apps/desktop-qt/src/mainwindow.cpp` — Qt GUI logic and noVNC integration

Good extension directions:

- more guest presets and installer-media templates
- stronger QMP integration
- incremental export, compression-policy, and remote distribution workflows
- ARM64 launch support
- screenshot / recording / log export from GUI
- automated tests and CI scripts

---

## FAQ

### Q: QEMU was not found

Run:

```bash
make doctor
```

### Q: `/dev/kvm` is unavailable

- `ACCEL_MODE=auto` falls back to TCG
- `ACCEL_MODE=kvm` fails fast

Temporary workaround:

```bash
./vm.sh config-set work ACCEL_MODE=tcg
```

### Q: I am worried that multiple instances will make the host lag

The project now includes a host-aware resource policy. The default is:

```text
RESOURCE_POLICY_MODE=auto
```

Run:

```bash
make doctor
```

to inspect:

- total host CPU / memory
- automatically reserved host budget
- totals already used by running instances
- requested vs effective CPU / memory for the current launch

If you want to persist the recommended values into the config instead of relying on launch-time auto-scaling every time, run:

```bash
./vm.sh optimize work
./vm.sh optimize-many all
```

If you run:

```bash
./vm.sh up-many all
```

the CLI now performs an aggregate budget pre-check first and automatically skips `strict` over-budget instances, reducing the risk of making the host lag with a sudden batch launch.

If you want the project to refuse oversubscription instead of auto-scaling, use:

```bash
./vm.sh config-set work RESOURCE_POLICY_MODE=strict
```

### Q: I already have an `img` / `qcow2` / `raw` file. How do I use it as the main system disk?

Prefer:

```bash
./vm.sh import-disk myvm ./images/system.qcow2 \
  GUEST_OS_FAMILY=linux \
  GUEST_OS_VARIANT=linux-generic-x86_64
```

This is different from only setting `INSTALL_MEDIA_PATH=...`:

- `import-disk` imports the image as the instance's own main system disk
- `INSTALL_MEDIA_PATH` only mounts the image as installation/live media

If you only want to boot from the existing main disk and stop mounting installer media, also make sure:

```bash
./vm.sh config-set myvm INSTALL_MEDIA_PATH=-
```

### Q: I have no desktop environment

With no `DISPLAY`, the project automatically falls back to VNC.

For `VNC_DISPLAY=7`:

- VNC TCP: `127.0.0.1:5907`
- VNC WebSocket: `127.0.0.1:6107`

### Q: ADB cannot connect

Check:

1. the instance is running
2. `ADB_FORWARD_ENABLED=1`
3. `adb` exists on the host
4. run:

```bash
./vm.sh adb <instance>
```

### Q: `metrics` shows no guest metrics

- Android: ADB is not ready
- Linux / Windows: `qemu-guest-agent` is missing or not running
- Host-side Python may also be required

### Q: Windows setup cannot see the disk

Usually this means either:

1. you are using `DISK_INTERFACE=virtio`
2. the VirtIO driver ISO is missing

If you want the simplest path first, use:

```bash
DISK_INTERFACE=ide
```

### Q: The GUI embedded console failed

That does not always mean the VM failed to start. Common causes:

- noVNC assets were not found
- the local static server could not bind a port
- WebSocket or socket permissions are restricted
- `xdotool` is missing

The GUI should fall back to the native QEMU window or to log/status mode.

### Q: How do I quickly clean uv environments and VM disks?

If you only want to reclaim local space while keeping instance configs, use:

```bash
./scripts/cleanup-local.sh
```

Common patterns:

```bash
# uv envs only
./scripts/cleanup-local.sh --uv

# one instance disk only
./scripts/cleanup-local.sh --disks android

# stop first, then remove disk
./scripts/cleanup-local.sh --disks --force-stop android
```

If you want to remove the whole instance including its config, use:

```bash
./vm.sh delete <instance>
```

### Q: How do I reset the repo close to a fresh clone?

Recommended:

```bash
./scripts/reset-local.sh --full --images --configs --force-stop
```

Depending on the flags, this can remove:

- `.andvm/`
- `.build/`
- repo-local uv environments
- optionally large files under `iso/`
- optionally `configs/instances/*.env`

If you still want to keep named-instance configs, do not add `--configs`.

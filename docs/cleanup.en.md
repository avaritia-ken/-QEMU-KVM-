# Cleanup and Reset Guide

> Language: [中文](./cleanup.md) | **English**

This document focuses on two questions:

1. **Why this repository grows over time**
2. **How to safely clean it up and reset it**

---

## 1. What usually takes the most space

The biggest space consumers are usually:

### `iso/`

This directory often stores:

- Android / Linux / Windows installer ISOs
- downloaded IMG / QCOW2 / VMDK / VHDX images
- driver media
- compressed archives such as `.zip`

These files can easily be **hundreds of MB or several GB** each.

### `.andvm/instances/*/disks/`

This is where instance virtual disks live.

Example:

```text
.andvm/instances/android/disks/system.img
```

### `.andvm/backups/` / `.andvm/snapshots/` / `.andvm/templates/` / `.andvm/exports/`

These may contain:

- backups
- snapshots
- templates / golden images
- exported packages

Over time, they can accumulate a lot of data.

### `.build/`

Qt desktop build artifacts.

### `.venv` / `venv` / `.uv`

Repo-local Python / uv environments.

---

## 2. Distinguish “looks large” from “actually uses a lot”

Virtual disks are often **sparse files**.

That means:

- `ls -lh` may show something like `16G`
- but `du -sh` may report far less actual disk usage

Useful commands:

```bash
# actual disk usage
du -sh .

# apparent size
du --apparent-size -sh .

# large top-level directories
du -sh iso .andvm .build 2>/dev/null

# large files
find . -type f -printf '%s %p\n' | sort -nr | head -30
```

---

## 3. Recommended scripts

This repository now provides two local cleanup helpers:

### 3.1 `cleanup-local.sh`

Best for **targeted cleanup**.

Use it to:

- remove repo-local uv / venv environments
- remove instance virtual disks
- keep instance configs

Examples:

```bash
# default: clean uv envs + all instance disks
./scripts/cleanup-local.sh

# uv envs only
./scripts/cleanup-local.sh --uv

# one instance disk only
./scripts/cleanup-local.sh --disks android

# stop first, then remove disk
./scripts/cleanup-local.sh --disks --force-stop android
```

### 3.2 `reset-local.sh`

Best for **broader reset workflows**.

Use it to:

- do a lightweight reset
- do a near-fresh full reset

Examples:

```bash
# default: lightweight reset
./scripts/reset-local.sh

# lightweight reset + auto-stop
./scripts/reset-local.sh --light --force-stop

# full reset (without deleting iso images)
./scripts/reset-local.sh --full --force-stop

# full reset + remove images + remove named-instance configs
./scripts/reset-local.sh --full --images --configs --force-stop
```

### 3.3 `cleanup-artifacts.sh`

Best for **targeted cleanup of installer images, exported packages, and snapshot directories**.

Use it to:

- remove large image/archive files under `iso/`
- remove exported packages under `.andvm/exports/`
- remove snapshot directories under `.andvm/snapshots/`

Examples:

```bash
# default: clean iso + exports + snapshots
./scripts/cleanup-artifacts.sh

# iso only
./scripts/cleanup-artifacts.sh --iso

# one instance's exported packages only
./scripts/cleanup-artifacts.sh --exports android

# one instance's snapshot directory only
./scripts/cleanup-artifacts.sh --snapshots android

# exports + snapshots together
./scripts/cleanup-artifacts.sh --exports --snapshots -y
```

---

## 4. Difference between `cleanup-local.sh` and `reset-local.sh`

| Tool | Best for | Default deletion scope | Keep instance configs? |
| --- | --- | --- | --- |
| `cleanup-local.sh` | targeted space reclamation | uv envs, instance disks | Yes |
| `cleanup-artifacts.sh` | clean images / exports / snapshots | `iso/`, `.andvm/exports/`, `.andvm/snapshots/` | Yes |
| `reset-local.sh --light` | lightweight reset | uv envs, instance disks, `.build` | Yes |
| `reset-local.sh --full` | full runtime-data reset | uv envs, `.andvm`, `.build` | Yes |
| `reset-local.sh --full --configs` | reset named-instance configs too | uv envs, `.andvm`, `.build`, `configs/instances/*.env` | No (for named instances) |

---

## 5. Recommended workflows

### 5.1 Reclaim space but keep configs

```bash
./vm.sh stop-many all || true
./scripts/cleanup-local.sh --disks --force-stop -y
./scripts/cleanup-local.sh --uv -y
./scripts/cleanup-artifacts.sh --exports --snapshots -y
rm -rf .build
```

Good when:

- you want to reinstall a guest
- you want to reclaim disk space
- you want to keep instance names, ports, and configs

### 5.2 Return close to a fresh clone

```bash
./scripts/reset-local.sh --full --images --configs --force-stop
```

Good when:

- you ran many experiments locally and want a clean slate
- you no longer want to keep current instances or downloaded images

---

## 6. Difference vs `vm.sh delete`

`vm.sh delete` / `delete-force` removes **the instance itself**.

Example:

```bash
./vm.sh delete android
```

This removes:

- the instance directory
- the instance config

Whereas:

```bash
./scripts/cleanup-local.sh --disks android
```

removes only:

- that instance's disk files

So:

- use `vm.sh delete` to remove an instance completely
- use `cleanup-local.sh` to keep the config and only wipe disk data

---

## 7. Current GUI status

For now, cleanup / reset is best handled through the **CLI**:

- `./scripts/cleanup-local.sh`
- `./scripts/cleanup-artifacts.sh`
- `./scripts/reset-local.sh`

The GUI is currently better suited for:

- creating / starting / stopping instances
- editing configs
- viewing status, logs, and the embedded console area

So at the moment, **cleanup / reset remains CLI-first**.

---

## 8. Safety recommendations

- always read the “deletion plan” before confirming
- if unsure, start with `cleanup-local.sh` / `cleanup-artifacts.sh` before using `reset-local.sh`
- `--full --images --configs` is a high-impact operation; only use it when you are sure you no longer need the images and named-instance configs
- if you still want to keep named-instance configs, do not add `--configs` to `reset-local.sh --full`

---

## 9. Related entry points

- Main README (Chinese): [`../README.md`](../README.md)
- Main README (English): [`../README.en.md`](../README.en.md)
- Cleanup script: [`../scripts/cleanup-local.sh`](../scripts/cleanup-local.sh)
- Artifact cleanup script: [`../scripts/cleanup-artifacts.sh`](../scripts/cleanup-artifacts.sh)
- Reset script: [`../scripts/reset-local.sh`](../scripts/reset-local.sh)

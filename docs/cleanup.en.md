# Cleanup and Reset Guide

> Language: [中文](./cleanup.md) | **English**

Scope: space usage, cleanup commands, and reset checks.

---

## 1. Main space consumers

### `iso/`

Typical contents:

- Android / Linux / Windows installer ISOs
- downloaded IMG / QCOW2 / VMDK / VHDX images
- driver media
- archives such as `.zip`

These files are often hundreds of MB or several GB each.

### `.andvm/instances/*/disks/`

Stores instance virtual disks, for example:

```text
.andvm/instances/android/disks/system.img
```

### `.andvm/backups/` / `.andvm/snapshots/` / `.andvm/templates/` / `.andvm/exports/`

Accumulates:

- backups
- snapshots
- templates / golden images
- exported packages

### `.build/`

Qt desktop build artifacts.

### `.venv` / `venv` / `.uv`

Repo-local Python / uv environments.

---

## 2. Check actual disk usage first

Virtual disks are often **sparse files**.

So:

- `ls -lh` may show `16G`
- `du -sh` may report much less actual disk usage

Commands:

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

## 3. Cleanup scripts

### 3.1 `cleanup-local.sh`

Use:

- remove repo-local uv / venv environments
- remove instance virtual disks
- keep instance configs

Commands:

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

Use:

- do a lightweight reset
- do a near-fresh full reset

Commands:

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

Use:

- remove large image/archive files under `iso/`
- remove exported packages under `.andvm/exports/`
- remove snapshot directories under `.andvm/snapshots/`

Commands:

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

## 4. Script differences

| Tool | Use | Default deletion scope | Keep instance configs? |
| --- | --- | --- | --- |
| `cleanup-local.sh` | targeted space reclamation | uv envs, instance disks | Yes |
| `cleanup-artifacts.sh` | clean images / exports / snapshots | `iso/`, `.andvm/exports/`, `.andvm/snapshots/` | Yes |
| `reset-local.sh --light` | lightweight reset | uv envs, instance disks, `.build` | Yes |
| `reset-local.sh --full` | full runtime-data reset | uv envs, `.andvm`, `.build` | Yes |
| `reset-local.sh --full --configs` | reset named-instance configs too | uv envs, `.andvm`, `.build`, `configs/instances/*.env` | No (for named instances) |

---

## 5. Common patterns

### 5.1 Reclaim space and keep configs

```bash
./vm.sh stop-many all || true
./scripts/cleanup-local.sh --disks --force-stop -y
./scripts/cleanup-local.sh --uv -y
./scripts/cleanup-artifacts.sh --exports --snapshots -y
rm -rf .build
```

Use:

- reinstall a guest
- free disk space
- keep instance names, ports, and configs

### 5.2 Reset close to a fresh clone

```bash
./scripts/reset-local.sh --full --images --configs --force-stop
```

Use:

- have accumulated many local experiments
- no longer want to keep current instances or downloaded images

---

## 6. Difference vs `vm.sh delete`

`vm.sh delete` / `delete-force` removes **the instance itself**.

Example:

```bash
./vm.sh delete android
```

Removes:

- the instance directory
- the instance config

By contrast:

```bash
./scripts/cleanup-local.sh --disks android
```

Removes only:

- that instance's disk files

Use:

- `vm.sh delete` to remove an instance completely
- `cleanup-local.sh` to keep the config and wipe only disk data

---

## 7. GUI scope

Cleanup / reset is still CLI-first:

- `./scripts/cleanup-local.sh`
- `./scripts/cleanup-artifacts.sh`
- `./scripts/reset-local.sh`

GUI covers:

- creating / starting / stopping instances
- editing configs
- viewing status, logs, and the embedded console area

---

## 8. Before running

- read the deletion plan before confirming
- if unsure, start with `cleanup-local.sh` / `cleanup-artifacts.sh`
- `--full --images --configs` has the largest impact; only run it when you no longer need the images and configs
- skip `--configs` to keep named-instance configs

---

## 9. Related entry points

- Main README (Chinese): [`../README.md`](../README.md)
- Main README (English): [`../README.en.md`](../README.en.md)
- Cleanup script: [`../scripts/cleanup-local.sh`](../scripts/cleanup-local.sh)
- Artifact cleanup script: [`../scripts/cleanup-artifacts.sh`](../scripts/cleanup-artifacts.sh)
- Reset script: [`../scripts/reset-local.sh`](../scripts/reset-local.sh)

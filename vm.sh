#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
INSTANCES_DIR="${ROOT_DIR}/configs/instances"
BASE_CONFIG="${ROOT_DIR}/configs/android-x86.env"
DEFAULT_CONFIG="${ROOT_DIR}/configs/default.env"

# shellcheck disable=SC1091
source "${ROOT_DIR}/scripts/common.sh"

usage() {
  local topic="${1:-general}"

  case "${topic}" in
    general|all|"")
      cat <<'EOF'
OmniVM CLI（QEMU/KVM，多实例管理）

用法:
  ./vm.sh <命令> [参数...]

创建 / 导入:
  ./vm.sh create <实例名> [KEY=VALUE...]
  ./vm.sh create-wizard <实例名> <iso|media|import|template|clone> <来源名|-> [KEY=VALUE...]
  ./vm.sh import-disk <新实例名> <磁盘镜像路径> [KEY=VALUE...]
  ./vm.sh import-package <新实例名> <实例包路径> [KEY=VALUE...]
  ./vm.sh clone <新实例名> [源实例名]
  ./vm.sh create-from-template <新实例名> <模板名>
  ./vm.sh create-many-from-template <模板名> <实例名1> [实例名2...]

运行 / 状态:
  ./vm.sh up [实例名]
  ./vm.sh up-bg [实例名]
  ./vm.sh up-many <实例名1> [实例名2...|all]
  ./vm.sh install [实例名]
  ./vm.sh install-bg [实例名]
  ./vm.sh live [实例名]
  ./vm.sh live-bg [实例名]
  ./vm.sh status [实例名|all]
  ./vm.sh metrics [实例名]
  ./vm.sh suspend [实例名]
  ./vm.sh resume [实例名]
  ./vm.sh stop [实例名]
  ./vm.sh stop-many <实例名1> [实例名2...|all]

配置 / 资源:
  ./vm.sh list
  ./vm.sh details [实例名]
  ./vm.sh config-set [实例名] KEY=VALUE [KEY=VALUE...]
  ./vm.sh optimize [实例名]
  ./vm.sh optimize-many <实例名1> [实例名2...|all]
  ./vm.sh rename <旧实例名> <新实例名>
  ./vm.sh rename-many <旧1=新1> [旧2=新2...]

数据保护:
  ./vm.sh backup <实例名> [备份名]
  ./vm.sh backups [实例名]
  ./vm.sh restore <实例名> <备份名>
  ./vm.sh delete-backup <实例名> <备份名>
  ./vm.sh snapshot <实例名> [快照名]
  ./vm.sh snapshots [实例名]
  ./vm.sh restore-snapshot <实例名> <快照名>
  ./vm.sh delete-snapshot <实例名> <快照名>
  ./vm.sh template <实例名> [模板名]
  ./vm.sh templates
  ./vm.sh delete-template <模板名>

导出 / 打包:
  ./vm.sh export <实例名> [输出包路径] [FORMAT=tar|tar.gz] [COMPRESS_LEVEL=1-9]
  ./vm.sh package <实例名> [输出包路径] [FORMAT=tar|tar.gz] [COMPRESS_LEVEL=1-9]
  ./vm.sh exports
  ./vm.sh import-package <新实例名> <实例包路径> [KEY=VALUE...]

其它:
  ./vm.sh adb [实例名]
  ./vm.sh install-apk <实例名> <APK路径>
  ./vm.sh install-apks <实例名> <APK路径1> [APK路径2...]
  ./vm.sh delete <实例名>
  ./vm.sh delete-force <实例名>

帮助主题:
  ./vm.sh help create
  ./vm.sh help run
  ./vm.sh help resource
  ./vm.sh help package
  ./vm.sh help examples

说明:
  - 不写实例名时，默认使用 default（configs/default.env）
  - 新实例配置保存在 configs/instances/<实例名>.env
  - 每个实例都有独立磁盘、ADB 端口、VNC 端口和运行目录
  - default 实例不能重命名，但可以像普通实例一样彻底删除
  - import-disk 会把现有 img/qcow2/raw/vmdk/vdi/vhd(x) 导入为实例主系统盘
  - export/package 会把实例主系统盘与可移植配置打成 tar/tar.gz 包
  - import-package 会为新实例重新分配端口，并导入实例包中的系统盘
  - optimize / optimize-many 会根据宿主机预算回写推荐 CPU / 内存
  - up-many 会先做累计预算预检；strict 超预算实例会被自动跳过
EOF
      ;;
    create)
      cat <<'EOF'
创建 / 导入相关命令:
  ./vm.sh create <实例名> [KEY=VALUE...]
      直接创建新实例，并覆盖指定配置项。

  ./vm.sh create-wizard <实例名> <iso|media|import|template|clone> <来源名|-> [KEY=VALUE...]
      统一入口：
      - iso / media   从安装镜像创建
      - import        导入现有磁盘镜像为主系统盘
      - template      从模板创建
      - clone         克隆已有实例

  ./vm.sh import-disk <新实例名> <磁盘镜像路径> [KEY=VALUE...]
      把 img/raw/qcow2/vmdk/vdi/vhd/vhdx 导入为实例自己的 system.img。
      若有 qemu-img，会优先转为 qcow2；否则仅支持 raw/img 直接导入。

  ./vm.sh clone <新实例名> [源实例名]
      复制源实例配置和系统盘。源实例必须处于停止状态。

  ./vm.sh create-from-template <新实例名> <模板名>
  ./vm.sh create-many-from-template <模板名> <实例名1> [实例名2...]
      从模板批量创建实例。
EOF
      ;;
    run|runtime)
      cat <<'EOF'
运行 / 状态相关命令:
  ./vm.sh up [实例名]              前台启动
  ./vm.sh up-bg [实例名]           后台启动
  ./vm.sh up-many a b c|all        批量后台启动（带累计预算预检）
  ./vm.sh install [实例名]         安装模式启动
  ./vm.sh install-bg [实例名]      后台安装模式启动
  ./vm.sh live [实例名]            Live 模式启动
  ./vm.sh live-bg [实例名]         后台 Live 模式启动
  ./vm.sh status [实例名|all]      查看状态
  ./vm.sh metrics [实例名]         查看客户机指标
  ./vm.sh suspend [实例名]         挂起
  ./vm.sh resume [实例名]          恢复
  ./vm.sh stop [实例名]            停止
  ./vm.sh stop-many a b c|all      批量停止
EOF
      ;;
    resource|config)
      cat <<'EOF'
配置 / 资源相关命令:
  ./vm.sh list
  ./vm.sh details [实例名]
      查看配置值、请求值、实际启动值、资源预算、安装镜像信息等。

  ./vm.sh config-set [实例名] KEY=VALUE [KEY=VALUE...]
      修改实例配置。常见键包括：
      CPU_CORES MEMORY_MIB DISK_SIZE_GIB DISK_IMAGE_FORMAT
      INSTALL_MEDIA_PATH INSTALL_MEDIA_TYPE
      GUEST_OS_FAMILY GUEST_OS_VARIANT
      VIRTUAL_HW_PROFILE DISK_INTERFACE
      RESOURCE_POLICY_MODE RESOURCE_RESERVED_CPU_CORES RESOURCE_RESERVED_MEMORY_MIB

  ./vm.sh optimize [实例名]
  ./vm.sh optimize-many <实例名1> [实例名2...|all]
      把当前宿主机预算下的推荐 CPU / 内存回写到实例配置。
EOF
      ;;
    package|export)
      cat <<'EOF'
导出 / 打包相关命令:
  ./vm.sh export <实例名> [输出包路径] [FORMAT=tar|tar.gz] [COMPRESS_LEVEL=1-9]
  ./vm.sh package <实例名> [输出包路径] [FORMAT=tar|tar.gz] [COMPRESS_LEVEL=1-9]
      把实例导出为一个 tar/tar.gz 包。默认输出到：
      .andvm/exports/<实例名>-<时间戳>.tar.gz

      包内会包含：
      - 可移植配置（config.env）
      - 当前实例原始配置副本（instance-config.env）
      - system.img（若存在）
      - manifest.env / README.txt

      说明：
      - 导出前实例必须停止
      - 打包的是实例主系统盘，不会自动把外部 ISO 一起打进包
      - 为便于迁移，导出包中的可移植配置会默认禁用安装介质挂载
      - 若输出路径未带扩展名，会按 FORMAT 或宿主机能力自动补成 .tar/.tar.gz
      - COMPRESS_LEVEL 仅对 tar.gz 生效，范围 1-9

  ./vm.sh exports
      列出默认导出目录 .andvm/exports/ 下的实例包。

  ./vm.sh import-package <新实例名> <实例包路径> [KEY=VALUE...]
      从实例包创建一个新实例，并重新分配 ADB / VNC 端口。
      可通过附加 KEY=VALUE 在导入时覆盖部分配置。

示例:
  ./vm.sh export work
  ./vm.sh export work ./release/work-lab.tar
  ./vm.sh export work FORMAT=tar
  ./vm.sh export work ./release/work-lab FORMAT=tar.gz COMPRESS_LEVEL=9
  ./vm.sh import-package work-copy ./.andvm/exports/work-20260325-120000.tar.gz CPU_CORES=2 MEMORY_MIB=2048
EOF
      ;;
    examples|example)
      cat <<'EOF'
常见示例:

1) 从 Ubuntu ISO 创建实例
  ./vm.sh create ubuntu24 \
    GUEST_OS_FAMILY=linux \
    GUEST_OS_VARIANT=ubuntu-24.04-x86_64 \
    INSTALL_MEDIA_PATH=iso/ubuntu-24.04-desktop-amd64.iso \
    VIRTUAL_HW_PROFILE=pc-q35-uefi

2) 导入现有 qcow2 为主系统盘
  ./vm.sh import-disk ubuntu-cloud ./images/noble-server-cloudimg-amd64.img \
    GUEST_OS_FAMILY=linux \
    GUEST_OS_VARIANT=ubuntu-24.04-x86_64

3) 多开前先优化资源
  ./vm.sh optimize-many all
  ./vm.sh up-many all

4) 导出实例包并再次导入
  ./vm.sh export work
  ./vm.sh import-package work-copy ./.andvm/exports/work-20260325-120000.tar.gz
EOF
      ;;
    *)
      echo "未知帮助主题: ${topic}" >&2
      usage general >&2
      return 1
      ;;
  esac
}

instance_config_path() {
  local name="${1:-default}"
  if [[ -z "${name}" || "${name}" == "default" ]]; then
    printf '%s\n' "${DEFAULT_CONFIG}"
  else
    printf '%s\n' "${INSTANCES_DIR}/${name}.env"
  fi
}

instance_display_name() {
  local config_path="${1}"
  if [[ "${config_path}" == "${DEFAULT_CONFIG}" ]]; then
    printf '%s\n' "default"
  else
    basename "${config_path}" .env
  fi
}

instance_backup_root() {
  local name="${1:-default}"
  printf '%s\n' "${ROOT_DIR}/.andvm/backups/${name}"
}

instance_snapshot_root() {
  local name="${1:-default}"
  printf '%s\n' "${ROOT_DIR}/.andvm/snapshots/${name}"
}

template_root() {
  printf '%s\n' "${ROOT_DIR}/.andvm/templates"
}

template_dir() {
  local name="${1:-}"
  printf '%s\n' "$(template_root)/${name}"
}

export_root() {
  printf '%s\n' "${ROOT_DIR}/.andvm/exports"
}

require_instance_name() {
  local name="${1:-}"
  if [[ -z "${name}" || "${name}" == "default" ]]; then
    echo "请提供实例名，且不能使用 default 作为新实例名。" >&2
    exit 1
  fi
  if [[ ! "${name}" =~ ^[a-zA-Z0-9._-]+$ ]]; then
    echo "实例名只能包含字母、数字、点、下划线和中划线。" >&2
    exit 1
  fi
}

require_config_exists() {
  local config_path="${1}"
  if [[ ! -f "${config_path}" ]]; then
    echo "实例配置不存在: ${config_path}" >&2
    exit 1
  fi
}

require_backup_name() {
  local backup_name="${1:-}"
  if [[ -z "${backup_name}" ]]; then
    echo "请提供备份名。" >&2
    exit 1
  fi

  case "${backup_name}" in
    "."|".."|*/*)
      echo "备份名不能包含路径分隔符: ${backup_name}" >&2
      exit 1
      ;;
  esac
}

require_template_name() {
  local template_name="${1:-}"
  if [[ -z "${template_name}" ]]; then
    echo "请提供模板名。" >&2
    exit 1
  fi

  case "${template_name}" in
    "."|".."|*/*)
      echo "模板名不能包含路径分隔符: ${template_name}" >&2
      exit 1
      ;;
  esac
}

is_default_instance() {
  [[ "${1:-}" == "default" || -z "${1:-}" ]]
}

list_config_files() {
  if [[ -f "${DEFAULT_CONFIG}" ]]; then
    printf '%s\n' "${DEFAULT_CONFIG}"
  fi
  if [[ -d "${INSTANCES_DIR}" ]]; then
    find "${INSTANCES_DIR}" -maxdepth 1 -type f -name '*.env' | sort
  fi
}

list_instance_names() {
  while IFS= read -r config_path; do
    [[ -z "${config_path}" ]] && continue
    instance_display_name "${config_path}"
  done < <(list_config_files)
}

expand_instance_names() {
  if [[ "$#" -eq 0 ]]; then
    echo "请至少提供一个实例名，或使用 all。" >&2
    return 1
  fi

  if [[ "$#" -eq 1 && "${1}" == "all" ]]; then
    list_instance_names
    return 0
  fi

  printf '%s\n' "$@"
}

collect_used_value() {
  local key="${1}"
  while IFS= read -r config_path; do
    [[ -z "${config_path}" ]] && continue
    load_config "${config_path}"
    case "${key}" in
      adb) printf '%s\n' "${ADB_HOST_PORT}" ;;
      vnc) printf '%s\n' "${VNC_DISPLAY}" ;;
    esac
  done < <(list_config_files)
}

value_used_by_other() {
  local key="${1}"
  local value="${2}"
  local current_name="${3:-default}"
  local config_path name current found=1

  while IFS= read -r config_path; do
    [[ -z "${config_path}" ]] && continue
    name="$(instance_display_name "${config_path}")"
    [[ "${name}" == "${current_name}" ]] && continue
    load_config "${config_path}"
    case "${key}" in
      adb) current="${ADB_HOST_PORT}" ;;
      vnc) current="${VNC_DISPLAY}" ;;
      *) current="" ;;
    esac
    if [[ "${current}" == "${value}" ]]; then
      found=0
    fi
  done < <(list_config_files)

  return "${found}"
}

next_free_number() {
  local kind="${1}"
  local candidate used_values
  if [[ "${kind}" == "adb" ]]; then
    candidate=5555
  else
    candidate=7
  fi

  used_values="$(collect_used_value "${kind}")"
  while printf '%s\n' "${used_values}" | grep -qx "${candidate}"; do
    candidate=$((candidate + 1))
  done

  printf '%s\n' "${candidate}"
}

write_instance_config() {
  local instance_name="${1}"
  local adb_port="${2}"
  local vnc_display="${3}"
  local config_path

  mkdir -p "${INSTANCES_DIR}"
  config_path="$(instance_config_path "${instance_name}")"

  cat > "${config_path}" <<EOF
# shellcheck shell=bash
source "\$(cd "\$(dirname "\${BASH_SOURCE[0]}")/.." && pwd)/android-x86.env"

VM_NAME="${instance_name}"
VM_BASE_DIR=".andvm/instances/\${VM_NAME}"
ADB_HOST_PORT=${adb_port}
VNC_DISPLAY=${vnc_display}
EOF
}

copy_template_settings_to_instance_config() {
  local target_config="${1}"
  local source_config="${2}"

  if [[ ! -f "${source_config}" ]]; then
    echo "模板配置不存在: ${source_config}" >&2
    exit 1
  fi

  # shellcheck disable=SC1090
  source "${source_config}"
  python_update_assignments "${target_config}" \
    "GUEST_OS_FAMILY=${GUEST_OS_FAMILY:-android}" \
    "GUEST_OS_VARIANT=${GUEST_OS_VARIANT:-android-x86_64}" \
    "INSTALL_MEDIA_PATH=${INSTALL_MEDIA_PATH:-${INSTALL_ISO_PATH:-${ANDROID_ISO_PATH:-}}}" \
    "INSTALL_MEDIA_URL=${INSTALL_MEDIA_URL:-${INSTALL_ISO_URL:-${ANDROID_ISO_URL:-}}}" \
    "INSTALL_MEDIA_SHA1=${INSTALL_MEDIA_SHA1:-${INSTALL_ISO_SHA1:-${ANDROID_ISO_SHA1:-}}}" \
    "INSTALL_MEDIA_TYPE=${INSTALL_MEDIA_TYPE:-auto}" \
    "DISK_IMAGE_FORMAT=${DISK_IMAGE_FORMAT:-}" \
    "CPU_CORES=${CPU_CORES}" \
    "MEMORY_MIB=${MEMORY_MIB}" \
    "DISK_SIZE_GIB=${DISK_SIZE_GIB}" \
    "DISPLAY_MODE=${DISPLAY_MODE}" \
    "DISPLAY_GL=${DISPLAY_GL}" \
    "DISPLAY_WIDTH=${DISPLAY_WIDTH}" \
    "DISPLAY_HEIGHT=${DISPLAY_HEIGHT}" \
    "VNC_QUALITY=${VNC_QUALITY}" \
    "VNC_COMPRESSION=${VNC_COMPRESSION}" \
    "ADB_FORWARD_ENABLED=${ADB_FORWARD_ENABLED}" \
    "ADB_GUEST_PORT=${ADB_GUEST_PORT}" \
    "HOST_FORWARD_TCP=${HOST_FORWARD_TCP}" \
    "GPU_DEVICE=${GPU_DEVICE}" \
    "NET_DEVICE=${NET_DEVICE}" \
    "QEMU_BIN=${QEMU_BIN}" \
    "ACCEL_MODE=${ACCEL_MODE}" \
    "DISK_INTERFACE=${DISK_INTERFACE:-virtio}" \
    "VIRTUAL_HW_PROFILE=${VIRTUAL_HW_PROFILE:-pc-q35-bios}" \
    "GUEST_AGENT_ENABLED=${GUEST_AGENT_ENABLED:-0}" \
    "RESOURCE_POLICY_MODE=${RESOURCE_POLICY_MODE:-auto}" \
    "RESOURCE_RESERVED_CPU_CORES=${RESOURCE_RESERVED_CPU_CORES:-}" \
    "RESOURCE_RESERVED_MEMORY_MIB=${RESOURCE_RESERVED_MEMORY_MIB:-}"
}

write_template_config() {
  local target_path="${1}"

cat > "${target_path}" <<EOF
GUEST_OS_FAMILY="${GUEST_OS_FAMILY:-android}"
GUEST_OS_VARIANT="${GUEST_OS_VARIANT:-android-x86_64}"
INSTALL_MEDIA_PATH="${INSTALL_MEDIA_PATH:-${INSTALL_ISO_PATH:-${ANDROID_ISO_PATH:-}}}"
INSTALL_MEDIA_URL="${INSTALL_MEDIA_URL:-${INSTALL_ISO_URL:-${ANDROID_ISO_URL:-}}}"
INSTALL_MEDIA_SHA1="${INSTALL_MEDIA_SHA1:-${INSTALL_ISO_SHA1:-${ANDROID_ISO_SHA1:-}}}"
INSTALL_MEDIA_TYPE="${INSTALL_MEDIA_TYPE:-auto}"
CPU_CORES=${CPU_CORES}
MEMORY_MIB=${MEMORY_MIB}
DISK_SIZE_GIB=${DISK_SIZE_GIB}
DISK_IMAGE_FORMAT="${DISK_IMAGE_FORMAT:-}"
DISPLAY_MODE="${DISPLAY_MODE}"
DISPLAY_GL=${DISPLAY_GL}
DISPLAY_WIDTH=${DISPLAY_WIDTH}
DISPLAY_HEIGHT=${DISPLAY_HEIGHT}
VNC_QUALITY=${VNC_QUALITY}
VNC_COMPRESSION=${VNC_COMPRESSION}
ADB_FORWARD_ENABLED=${ADB_FORWARD_ENABLED}
ADB_GUEST_PORT=${ADB_GUEST_PORT}
HOST_FORWARD_TCP="${HOST_FORWARD_TCP}"
GPU_DEVICE="${GPU_DEVICE}"
NET_DEVICE="${NET_DEVICE}"
QEMU_BIN="${QEMU_BIN}"
ACCEL_MODE="${ACCEL_MODE}"
DISK_INTERFACE="${DISK_INTERFACE:-virtio}"
VIRTUAL_HW_PROFILE="${VIRTUAL_HW_PROFILE:-pc-q35-bios}"
GUEST_AGENT_ENABLED=${GUEST_AGENT_ENABLED:-0}
RESOURCE_POLICY_MODE="${RESOURCE_POLICY_MODE:-auto}"
RESOURCE_RESERVED_CPU_CORES="${RESOURCE_RESERVED_CPU_CORES:-}"
RESOURCE_RESERVED_MEMORY_MIB="${RESOURCE_RESERVED_MEMORY_MIB:-}"
EOF
}

python_update_assignments() {
  local config_path="${1}"
  shift
  python3 - "${config_path}" "$@" <<'PY'
from pathlib import Path
import re
import sys

path = Path(sys.argv[1])
assignments = {}
for raw in sys.argv[2:]:
    if "=" not in raw:
        print(f"无效赋值: {raw}", file=sys.stderr)
        sys.exit(2)
    key, value = raw.split("=", 1)
    assignments[key] = value

text = path.read_text(encoding="utf-8")
lines = text.splitlines()
assign_re = re.compile(r'^([A-Za-z_][A-Za-z0-9_]*)=')

def render(key: str, value: str) -> str:
    if value.startswith("RAW:"):
        return f"{key}={value[4:]}"
    if re.fullmatch(r'-?\d+', value):
        return f"{key}={value}"
    escaped = value.replace("\\", "\\\\").replace('"', '\\"')
    return f'{key}="{escaped}"'

new_lines = []
pending = dict(assignments)
for line in lines:
    match = assign_re.match(line)
    if match and match.group(1) in pending:
        key = match.group(1)
        new_lines.append(render(key, pending.pop(key)))
    else:
        new_lines.append(line)

if pending:
    if new_lines and new_lines[-1] != "":
        new_lines.append("")
    for key, value in pending.items():
        new_lines.append(render(key, value))

path.write_text("\n".join(new_lines) + "\n", encoding="utf-8")
PY
}

validate_config_key() {
  case "${1}" in
    CPU_CORES|MEMORY_MIB|DISK_SIZE_GIB|DISK_IMAGE_FORMAT|DISPLAY_MODE|DISPLAY_GL|DISPLAY_WIDTH|DISPLAY_HEIGHT|VNC_DISPLAY|VNC_QUALITY|VNC_COMPRESSION|ADB_FORWARD_ENABLED|ADB_HOST_PORT|ADB_GUEST_PORT|HOST_FORWARD_TCP|GPU_DEVICE|NET_DEVICE|QEMU_BIN|ANDROID_ISO_PATH|ANDROID_ISO_URL|ANDROID_ISO_SHA1|INSTALL_ISO_PATH|INSTALL_ISO_URL|INSTALL_ISO_SHA1|INSTALL_MEDIA_PATH|INSTALL_MEDIA_URL|INSTALL_MEDIA_SHA1|INSTALL_MEDIA_TYPE|GUEST_OS_FAMILY|GUEST_OS_VARIANT|ACCEL_MODE|DISK_INTERFACE|VIRTUAL_HW_PROFILE|GUEST_AGENT_ENABLED|RESOURCE_POLICY_MODE|RESOURCE_RESERVED_CPU_CORES|RESOURCE_RESERVED_MEMORY_MIB)
      return 0
      ;;
    *)
      echo "不允许修改的配置项: ${1}" >&2
      return 1
      ;;
  esac
}

create_instance() {
  local instance_name="${1}"
  shift || true
  local config_path adb_port vnc_display pair key value
  local cpu_specified=0 mem_specified=0 family_hint=""
  local recommended_cpu recommended_memory
  local -a assignments=()

  require_instance_name "${instance_name}"
  config_path="$(instance_config_path "${instance_name}")"

  if [[ -f "${config_path}" ]]; then
    echo "实例已存在: ${instance_name}" >&2
    exit 1
  fi

  adb_port="$(next_free_number adb)"
  vnc_display="$(next_free_number vnc)"

  write_instance_config "${instance_name}" "${adb_port}" "${vnc_display}"
  for pair in "$@"; do
    if [[ "${pair}" != *=* ]]; then
      echo "无效赋值: ${pair}" >&2
      exit 1
    fi
    key="${pair%%=*}"
    value="${pair#*=}"
    validate_config_key "${key}"
    if [[ "${key}" == "CPU_CORES" ]]; then
      cpu_specified=1
    elif [[ "${key}" == "MEMORY_MIB" ]]; then
      mem_specified=1
    elif [[ "${key}" == "GUEST_OS_FAMILY" ]]; then
      family_hint="${value}"
    fi
    if [[ "${key}" == "ADB_HOST_PORT" ]] && value_used_by_other adb "${value}" "${instance_name}"; then
      echo "ADB_HOST_PORT 已被其他实例占用: ${value}" >&2
      exit 1
    fi
    if [[ "${key}" == "VNC_DISPLAY" ]] && value_used_by_other vnc "${value}" "${instance_name}"; then
      echo "VNC_DISPLAY 已被其他实例占用: ${value}" >&2
      exit 1
    fi
    assignments+=("${key}=${value}")
  done

  if [[ "${#assignments[@]}" -gt 0 ]]; then
    python_update_assignments "${config_path}" "${assignments[@]}"
  fi

  if (( !cpu_specified || !mem_specified )); then
    load_config "${config_path}"
    if [[ -n "${family_hint}" ]]; then
      GUEST_OS_FAMILY="${family_hint}"
    fi
    if (( !cpu_specified )); then
      CPU_CORES="$(guest_default_cpu_cores "${GUEST_OS_FAMILY}")"
    fi
    if (( !mem_specified )); then
      MEMORY_MIB="$(guest_default_memory_mib "${GUEST_OS_FAMILY}")"
    fi
    RESOURCE_POLICY_ENFORCE=0
    apply_runtime_resource_policy
    recommended_cpu="${CPU_CORES}"
    recommended_memory="${MEMORY_MIB}"
    python_update_assignments "${config_path}" \
      "CPU_CORES=${recommended_cpu}" \
      "MEMORY_MIB=${recommended_memory}"
  fi

  "${ROOT_DIR}/scripts/create-disk.sh" "${config_path}"
  load_config "${config_path}"

  echo "实例已创建: ${instance_name}"
  echo "配置文件: ${config_path}"
  echo "ADB 端口: ${ADB_HOST_PORT}"
  echo "VNC 端口: $((5900 + VNC_DISPLAY))"
}

create_instance_from_wizard() {
  local new_name="${1:-}"
  local mode="${2:-iso}"
  local source="${3:--}"
  shift 3 || true

  case "${mode}" in
    iso|media)
      create_instance "${new_name}" "$@"
      ;;
    import)
      if [[ -z "${source}" || "${source}" == "-" ]]; then
        echo "请提供要导入的磁盘镜像路径。" >&2
        exit 1
      fi
      import_disk_as_instance "${new_name}" "${source}" "$@"
      ;;
    template)
      if [[ -z "${source}" || "${source}" == "-" ]]; then
        echo "请提供模板名。" >&2
        exit 1
      fi
      create_instance_from_template "${new_name}" "${source}"
      if [[ "$#" -gt 0 ]]; then
        config_set "${new_name}" "$@"
      fi
      ;;
    clone)
      if [[ -z "${source}" || "${source}" == "-" ]]; then
        echo "请提供克隆来源实例名。" >&2
        exit 1
      fi
      clone_instance "${new_name}" "${source}"
      if [[ "$#" -gt 0 ]]; then
        config_set "${new_name}" "$@"
      fi
      ;;
    *)
      echo "不支持的创建模式: ${mode}" >&2
      exit 1
      ;;
  esac
}

resolve_user_path() {
  local input_path="${1:-}"
  if [[ -z "${input_path}" ]]; then
    printf '%s\n' ""
  elif [[ "${input_path}" = /* ]]; then
    printf '%s\n' "${input_path}"
  else
    printf '%s\n' "${ROOT_DIR}/${input_path}"
  fi
}

bytes_to_gib_ceil() {
  local size_bytes="${1:-0}"
  size_bytes="$(positive_int_or_default "${size_bytes}" 0)"
  if (( size_bytes <= 0 )); then
    printf '%s\n' "1"
    return 0
  fi
  printf '%s\n' "$(( (size_bytes + 1024*1024*1024 - 1) / (1024*1024*1024) ))"
}

import_disk_as_instance() {
  local new_name="${1:-}"
  local source_path="${2:-}"
  shift 2 || true
  local source_abs source_format source_size_bytes source_size_gib
  local config_path target_disk imported_format

  require_instance_name "${new_name}"
  if [[ -z "${source_path}" ]]; then
    echo "请提供要导入的磁盘镜像路径。" >&2
    exit 1
  fi

  source_abs="$(resolve_user_path "${source_path}")"
  if [[ ! -f "${source_abs}" ]]; then
    echo "磁盘镜像不存在: ${source_abs}" >&2
    exit 1
  fi

  source_format="$(detect_image_file_format "${source_abs}")"
  source_size_bytes="$(detect_image_virtual_size_bytes "${source_abs}")"
  source_size_gib="$(bytes_to_gib_ceil "${source_size_bytes}")"

  create_instance "${new_name}" \
    "INSTALL_MEDIA_PATH=-" \
    "DISK_SIZE_GIB=${source_size_gib}" \
    "$@"

  config_path="$(instance_config_path "${new_name}")"
  load_config "${config_path}"
  ensure_runtime_dirs
  target_disk="${DISK_IMAGE_ABS}"

  rm -f "${target_disk}"
  mkdir -p "$(dirname "${target_disk}")"

  if have_cmd qemu-img; then
    qemu-img convert -p -f "${source_format}" -O qcow2 "${source_abs}" "${target_disk}" >/dev/null
    imported_format="qcow2"
  else
    if [[ "${source_format}" != "raw" ]]; then
      rm -f "${config_path}" "${target_disk}"
      rm -rf "${VM_DIR_ABS}"
      echo "导入 ${source_format} 镜像需要 qemu-img。请先安装 qemu-img，或先把镜像转换为 raw/img。" >&2
      exit 1
    fi
    cp --reflink=auto --sparse=always "${source_abs}" "${target_disk}"
    imported_format="raw"
  fi

  python_update_assignments "${config_path}" \
    "DISK_SIZE_GIB=${source_size_gib}" \
    "DISK_IMAGE_FORMAT=${imported_format}" \
    "INSTALL_MEDIA_PATH=-"

  echo "实例磁盘已导入: ${new_name}"
  echo "来源镜像: ${source_abs}"
  echo "导入格式: ${source_format} -> ${imported_format}"
  echo "目标磁盘: ${target_disk}"
  echo "推断容量: ${source_size_gib} GiB"
}

clone_instance() {
  local new_name="${1}"
  local source_name="${2:-default}"
  local new_config source_config source_disk target_disk
  local adb_port vnc_display

  require_instance_name "${new_name}"
  new_config="$(instance_config_path "${new_name}")"
  source_config="$(instance_config_path "${source_name}")"
  require_config_exists "${source_config}"

  if [[ -f "${new_config}" ]]; then
    echo "目标实例已存在: ${new_name}" >&2
    exit 1
  fi

  load_config "${source_config}"
  source_disk="${DISK_IMAGE_ABS}"
  if src_pid="$(instance_pid_if_running)"; then
    echo "源实例正在运行，请先停止后再克隆: ${source_name} (PID=${src_pid})" >&2
    exit 1
  fi

  adb_port="$(next_free_number adb)"
  vnc_display="$(next_free_number vnc)"
  write_instance_config "${new_name}" "${adb_port}" "${vnc_display}"
  copy_template_settings_to_instance_config "${new_config}" "${source_config}"

  load_config "${new_config}"
  ensure_runtime_dirs
  target_disk="${DISK_IMAGE_ABS}"

  if [[ -f "${source_disk}" ]]; then
    mkdir -p "$(dirname "${target_disk}")"
    cp --reflink=auto --sparse=always "${source_disk}" "${target_disk}"
  else
    "${ROOT_DIR}/scripts/create-disk.sh" "${new_config}"
  fi

  echo "实例已克隆: ${new_name} <- ${source_name}"
  echo "配置文件: ${new_config}"
  echo "ADB 端口: ${adb_port}"
  echo "VNC 端口: $((5900 + vnc_display))"
}

rename_instance() {
  local old_name="${1:-}"
  local new_name="${2:-}"

  if is_default_instance "${old_name}"; then
    echo "default 实例不能重命名。" >&2
    exit 1
  fi

  require_instance_name "${old_name}"
  require_instance_name "${new_name}"

  if [[ "${old_name}" == "${new_name}" ]]; then
    echo "旧实例名与新实例名不能相同: ${old_name}" >&2
    exit 1
  fi

  if [[ -f "$(instance_config_path "${new_name}")" ]]; then
    echo "目标实例已存在: ${new_name}" >&2
    exit 1
  fi

  rename_instance_do "${old_name}" "${new_name}"
  echo "实例已重命名: ${old_name} -> ${new_name}"
}

rename_instance_do() {
  local old_name="${1:-}"
  local new_name="${2:-}"
  local old_config new_config old_vm_dir new_vm_dir

  if is_default_instance "${old_name}"; then
    echo "default 实例不能重命名。" >&2
    exit 1
  fi

  require_instance_name "${old_name}"
  require_instance_name "${new_name}"
  old_config="$(instance_config_path "${old_name}")"
  new_config="$(instance_config_path "${new_name}")"
  require_config_exists "${old_config}"

  if [[ -f "${new_config}" ]]; then
    echo "目标实例已存在: ${new_name}" >&2
    exit 1
  fi

  load_config "${old_config}"
  old_vm_dir="${VM_DIR_ABS}"
  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再重命名: ${old_name} (PID=${pid})" >&2
    exit 1
  fi

  mv "${old_config}" "${new_config}"
  python_update_assignments "${new_config}" \
    "VM_NAME=${new_name}" \
    "VM_BASE_DIR=RAW:.andvm/instances/\${VM_NAME}"

  load_config "${new_config}"
  new_vm_dir="${VM_DIR_ABS}"
  if [[ -d "${old_vm_dir}" ]]; then
    mv "${old_vm_dir}" "${new_vm_dir}"
  fi
}

rename_many() {
  local pair old_name new_name new_config temp_name idx
  local -a old_names=() new_names=() temp_names=()
  declare -A old_seen=()
  declare -A new_seen=()

  if [[ "$#" -eq 0 ]]; then
    echo "请至少提供一个 旧名=新名 对。" >&2
    exit 1
  fi

  for pair in "$@"; do
    if [[ "${pair}" != *=* ]]; then
      echo "无效重命名参数: ${pair}，应为 旧名=新名" >&2
      exit 1
    fi

    old_name="${pair%%=*}"
    new_name="${pair#*=}"

    if is_default_instance "${old_name}"; then
      echo "default 实例不能重命名。" >&2
      exit 1
    fi

    require_instance_name "${old_name}"
    require_instance_name "${new_name}"

    if [[ "${old_name}" == "${new_name}" ]]; then
      echo "旧实例名与新实例名不能相同: ${old_name}" >&2
      exit 1
    fi
    if [[ -n "${old_seen[${old_name}]:-}" ]]; then
      echo "重复的旧实例名: ${old_name}" >&2
      exit 1
    fi
    if [[ -n "${new_seen[${new_name}]:-}" ]]; then
      echo "重复的目标实例名: ${new_name}" >&2
      exit 1
    fi

    old_seen["${old_name}"]=1
    new_seen["${new_name}"]=1
    old_names+=("${old_name}")
    new_names+=("${new_name}")
  done

  for old_name in "${old_names[@]}"; do
    require_config_exists "$(instance_config_path "${old_name}")"
    load_config "$(instance_config_path "${old_name}")"
    if pid="$(instance_pid_if_running)"; then
      echo "实例正在运行，请先停止后再重命名: ${old_name} (PID=${pid})" >&2
      exit 1
    fi
  done

  for new_name in "${new_names[@]}"; do
    new_config="$(instance_config_path "${new_name}")"
    if [[ -f "${new_config}" && -z "${old_seen[${new_name}]:-}" ]]; then
      echo "目标实例已存在: ${new_name}" >&2
      exit 1
    fi
  done

  for idx in "${!old_names[@]}"; do
    while :; do
      temp_name=".__tmp__rename_${BASHPID}_${RANDOM}_${idx}"
      if [[ ! -f "$(instance_config_path "${temp_name}")" && -z "${old_seen[${temp_name}]:-}" && -z "${new_seen[${temp_name}]:-}" ]]; then
        break
      fi
    done
    temp_names+=("${temp_name}")
  done

  for idx in "${!old_names[@]}"; do
    rename_instance_do "${old_names[$idx]}" "${temp_names[$idx]}"
  done

  for idx in "${!old_names[@]}"; do
    rename_instance_do "${temp_names[$idx]}" "${new_names[$idx]}"
    echo "实例已重命名: ${old_names[$idx]} -> ${new_names[$idx]}"
  done

  echo "批量重命名完成: ${#old_names[@]} 个实例"
}

delete_instance() {
  local instance_name="${1:-}"
  local config_path instance_dir pid

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  instance_dir="${VM_DIR_ABS}"

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再删除: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  if ! is_default_instance "${instance_name}"; then
    require_instance_name "${instance_name}"
  fi
  rm -f "${config_path}"
  rm -rf "${instance_dir}"

  if is_default_instance "${instance_name}"; then
    echo "default 实例已彻底删除"
    exit 0
  fi

  echo "实例已删除: ${instance_name}"
}

delete_instance_force() {
  local instance_name="${1:-}"
  local config_path instance_dir pid

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  instance_dir="${VM_DIR_ABS}"

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，先停止后删除: ${instance_name} (PID=${pid})"
    stop_instance "${instance_name}"
    load_config "${config_path}"
    instance_dir="${VM_DIR_ABS}"
  fi

  if ! is_default_instance "${instance_name}"; then
    require_instance_name "${instance_name}"
  fi
  rm -f "${config_path}"
  rm -rf "${instance_dir}"

  if is_default_instance "${instance_name}"; then
    echo "default 实例已彻底删除"
    exit 0
  fi

  echo "实例已删除: ${instance_name}"
}

normalize_archive_format_name() {
  local format="${1:-}"
  format="${format,,}"
  case "${format}" in
    ""|auto)
      printf '%s\n' ""
      ;;
    tar|.tar)
      printf '%s\n' "tar"
      ;;
    tar.gz|tgz|.tar.gz|.tgz|gz|gzip)
      printf '%s\n' "tar.gz"
      ;;
    *)
      return 1
      ;;
  esac
}

default_export_archive_extension() {
  local requested_format="${1:-}"
  requested_format="$(normalize_archive_format_name "${requested_format}" 2>/dev/null || true)"

  if [[ "${requested_format}" == "tar" ]]; then
    printf '%s\n' ".tar"
  elif [[ "${requested_format}" == "tar.gz" ]]; then
    printf '%s\n' ".tar.gz"
  elif have_cmd gzip; then
    printf '%s\n' ".tar.gz"
  else
    printf '%s\n' ".tar"
  fi
}

archive_mode_for_path() {
  local output_path="${1,,}"
  case "${output_path}" in
    *.tar.gz|*.tgz)
      printf '%s\n' "tar.gz"
      ;;
    *.tar)
      printf '%s\n' "tar"
      ;;
    *)
      printf '%s\n' "tar.gz"
      ;;
  esac
}

strip_archive_extension() {
  local path="${1:-}"
  case "${path,,}" in
    *.tar.gz)
      printf '%s\n' "${path%.tar.gz}"
      ;;
    *.tgz)
      printf '%s\n' "${path%.tgz}"
      ;;
    *.tar)
      printf '%s\n' "${path%.tar}"
      ;;
    *)
      printf '%s\n' "${path}"
      ;;
  esac
}

resolve_export_archive_path() {
  local instance_name="${1:-}"
  local requested_path="${2:-}"
  local requested_format="${3:-}"
  local timestamp default_ext resolved normalized_format base_path

  timestamp="$(date +%Y%m%d-%H%M%S)"
  normalized_format="$(normalize_archive_format_name "${requested_format}" 2>/dev/null || true)"
  default_ext="$(default_export_archive_extension "${normalized_format}")"

  if [[ -z "${requested_path}" ]]; then
    mkdir -p "$(export_root)"
    printf '%s\n' "$(export_root)/${instance_name}-${timestamp}${default_ext}"
    return 0
  fi

  resolved="$(resolve_user_path "${requested_path}")"
  if [[ -d "${resolved}" ]]; then
    mkdir -p "${resolved}"
    printf '%s\n' "${resolved%/}/${instance_name}-${timestamp}${default_ext}"
    return 0
  fi

  case "${requested_path}" in
    */)
      mkdir -p "${resolved}"
      printf '%s\n' "${resolved%/}/${instance_name}-${timestamp}${default_ext}"
      return 0
      ;;
  esac

  if [[ -n "${normalized_format}" ]]; then
    base_path="$(strip_archive_extension "${resolved}")"
    if [[ "${normalized_format}" == "tar" ]]; then
      printf '%s\n' "${base_path}.tar"
    else
      printf '%s\n' "${base_path}.tar.gz"
    fi
    return 0
  fi

  case "${resolved,,}" in
    *.tar|*.tar.gz|*.tgz)
      printf '%s\n' "${resolved}"
      ;;
    *)
      printf '%s\n' "${resolved}${default_ext}"
      ;;
  esac
}

portable_env_assignments() {
  local env_path="${1:-}"
  shift || true
  python3 - "${env_path}" "$@" <<'PY'
from pathlib import Path
import re
import sys

path = Path(sys.argv[1])
allowed = set(sys.argv[2:])
assign_re = re.compile(r'^([A-Za-z_][A-Za-z0-9_]*)=(.*)$')

def unquote(raw: str) -> str:
    raw = raw.strip()
    if len(raw) >= 2 and raw[0] == '"' and raw[-1] == '"':
        body = raw[1:-1]
        out = []
        escaped = False
        for ch in body:
            if escaped:
                out.append(ch)
                escaped = False
            elif ch == '\\':
                escaped = True
            else:
                out.append(ch)
        if escaped:
            out.append('\\')
        return ''.join(out)
    return raw

for line in path.read_text(encoding="utf-8").splitlines():
    stripped = line.strip()
    if not stripped or stripped.startswith('#'):
        continue
    match = assign_re.match(stripped)
    if not match:
        continue
    key, raw = match.group(1), match.group(2)
    if allowed and key not in allowed:
        continue
    print(f"{key}={unquote(raw)}")
PY
}

write_export_package_config() {
  local target_path="${1:-}"

  write_template_config "${target_path}"
  python_update_assignments "${target_path}" \
    "INSTALL_MEDIA_PATH=-" \
    "INSTALL_MEDIA_URL=" \
    "INSTALL_MEDIA_SHA1="
}

list_exports() {
  local root export_path size_bytes modified_at

  root="$(export_root)"
  if [[ ! -d "${root}" ]]; then
    exit 0
  fi

  find "${root}" -maxdepth 1 -type f \( -name '*.tar' -o -name '*.tar.gz' -o -name '*.tgz' \) | sort | while IFS= read -r export_path; do
    [[ -z "${export_path}" ]] && continue
    size_bytes="$(stat -c%s "${export_path}" 2>/dev/null || echo 0)"
    modified_at="$(stat -c '%y' "${export_path}" 2>/dev/null | cut -d'.' -f1 || true)"
    printf '%s\t%s\t%s\t%s\n' "$(basename "${export_path}")" "${modified_at}" "${size_bytes}" "${export_path}"
  done
}

export_instance_package() {
  local instance_name="${1:-default}"
  shift || true
  local requested_output=""
  local requested_format=""
  local gzip_level=""
  local config_path output_path output_mode package_size_bytes
  local timestamp source_disk portable_config original_config package_root staging_root readme_path
  local disk_present=0 pid disk_format arg key value

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再导出实例包: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  if ! have_cmd tar; then
    echo "导出实例包需要 tar。" >&2
    exit 1
  fi

  for arg in "$@"; do
    [[ -z "${arg}" ]] && continue
    if [[ "${arg}" == *=* ]]; then
      key="${arg%%=*}"
      value="${arg#*=}"
      key="${key^^}"
      case "${key}" in
        FORMAT)
          if ! requested_format="$(normalize_archive_format_name "${value}")"; then
            echo "不支持的导出格式: ${value}（仅支持 tar / tar.gz）" >&2
            exit 1
          fi
          ;;
        COMPRESS_LEVEL|GZIP_LEVEL)
          gzip_level="${value}"
          ;;
        *)
          echo "不支持的导出参数: ${arg}" >&2
          exit 1
          ;;
      esac
    else
      if [[ -n "${requested_output}" ]]; then
        echo "导出命令只能指定一个输出路径: ${requested_output} / ${arg}" >&2
        exit 1
      fi
      requested_output="${arg}"
    fi
  done

  if [[ -n "${gzip_level}" && ! "${gzip_level}" =~ ^[1-9]$ ]]; then
    echo "压缩等级必须是 1-9：${gzip_level}" >&2
    exit 1
  fi

  output_path="$(resolve_export_archive_path "${instance_name}" "${requested_output}" "${requested_format}")"
  output_mode="$(archive_mode_for_path "${output_path}")"
  if [[ "${output_mode}" == "tar.gz" ]] && ! have_cmd gzip; then
    echo "输出 .tar.gz 包需要 gzip；请安装 gzip，或把输出路径改成 .tar。" >&2
    exit 1
  fi
  if [[ "${output_mode}" != "tar.gz" && -n "${gzip_level}" ]]; then
    echo "当前输出格式为 ${output_mode}，已忽略压缩等级设置。" >&2
  fi
  if [[ -e "${output_path}" ]]; then
    echo "输出文件已存在: ${output_path}" >&2
    exit 1
  fi

  mkdir -p "$(dirname "${output_path}")"
  mkdir -p "${ROOT_DIR}/.andvm"
  staging_root="$(mktemp -d "${ROOT_DIR}/.andvm/export-tmp.XXXXXX")"
  trap '[[ -n "${staging_root:-}" && -d "${staging_root:-}" ]] && rm -rf "${staging_root}"' RETURN

  timestamp="$(date +%Y%m%d-%H%M%S)"
  package_root="${staging_root}/package"
  mkdir -p "${package_root}"

  source_disk="${DISK_IMAGE_ABS}"
  portable_config="${package_root}/config.env"
  original_config="${package_root}/instance-config.env"
  readme_path="${package_root}/README.txt"

  write_export_package_config "${portable_config}"
  cp "${config_path}" "${original_config}"

  if [[ -f "${source_disk}" ]]; then
    cp --reflink=auto --sparse=always "${source_disk}" "${package_root}/system.img"
    disk_present=1
  fi

  disk_format="$(detect_disk_image_format)"

  cat > "${package_root}/manifest.env" <<EOF
PACKAGE_FORMAT_VERSION=1
PACKAGE_KIND="instance"
CREATED_AT="${timestamp}"
SOURCE_INSTANCE="${instance_name}"
GUEST_OS_FAMILY="${GUEST_OS_FAMILY}"
GUEST_OS_VARIANT="${GUEST_OS_VARIANT}"
DISK_PRESENT=${disk_present}
DISK_IMAGE_FORMAT="${disk_format}"
DISK_SIZE_GIB=${DISK_SIZE_GIB}
EOF

  cat > "${readme_path}" <<EOF
这是 OmniVM 导出的实例包。

source_instance=${instance_name}
created_at=${timestamp}
config_file=config.env
original_config_file=instance-config.env
disk_file=$( [[ "${disk_present}" -eq 1 ]] && printf '%s' "system.img" || printf '%s' "(none)" )

导入方式：
  ./vm.sh import-package <新实例名> <实例包路径> [KEY=VALUE...]

说明：
  - 实例包默认只包含实例主系统盘和可移植配置
  - 为提高可移植性，导出包中的可移植配置默认禁用了安装介质挂载
  - 若源实例原本依赖外部 ISO/IMG 安装介质，请在导入后按需重新指定 INSTALL_MEDIA_PATH
EOF

  case "${output_mode}" in
    tar.gz)
      if [[ -n "${gzip_level}" ]]; then
        tar -C "${staging_root}" -cf - package | gzip -c "-${gzip_level}" > "${output_path}"
      else
        tar -C "${staging_root}" -cf - package | gzip -c > "${output_path}"
      fi
      ;;
    tar)
      tar -C "${staging_root}" -cf "${output_path}" package
      ;;
    *)
      echo "不支持的导出包格式: ${output_path}" >&2
      exit 1
      ;;
  esac

  package_size_bytes="$(stat -c%s "${output_path}" 2>/dev/null || echo 0)"
  trap - RETURN
  rm -rf "${staging_root}"

  echo "实例已导出: ${instance_name}"
  echo "实例包: ${output_path}"
  echo "导出格式: ${output_mode}"
  [[ -n "${gzip_level}" && "${output_mode}" == "tar.gz" ]] && echo "压缩等级: ${gzip_level}"
  echo "包大小: ${package_size_bytes} bytes"
}

import_instance_package() {
  local new_name="${1:-}"
  local package_path="${2:-}"
  shift 2 || true
  local package_abs extract_root package_root package_config package_manifest package_disk
  local new_config adb_port vnc_display target_disk source_instance=""
  local -a allowed_keys=(
    GUEST_OS_FAMILY GUEST_OS_VARIANT
    INSTALL_MEDIA_PATH INSTALL_MEDIA_URL INSTALL_MEDIA_SHA1 INSTALL_MEDIA_TYPE
    DISK_IMAGE_FORMAT
    CPU_CORES MEMORY_MIB DISK_SIZE_GIB
    DISPLAY_MODE DISPLAY_GL DISPLAY_WIDTH DISPLAY_HEIGHT
    VNC_QUALITY VNC_COMPRESSION
    ADB_FORWARD_ENABLED ADB_GUEST_PORT
    HOST_FORWARD_TCP GPU_DEVICE NET_DEVICE QEMU_BIN
    ACCEL_MODE DISK_INTERFACE VIRTUAL_HW_PROFILE
    GUEST_AGENT_ENABLED
    RESOURCE_POLICY_MODE RESOURCE_RESERVED_CPU_CORES RESOURCE_RESERVED_MEMORY_MIB
  )
  local -a package_assignments=()
  local -a manifest_lines=()

  require_instance_name "${new_name}"
  if [[ -z "${package_path}" ]]; then
    echo "请提供实例包路径。" >&2
    exit 1
  fi
  if ! have_cmd tar; then
    echo "导入实例包需要 tar。" >&2
    exit 1
  fi

  package_abs="$(resolve_user_path "${package_path}")"
  if [[ ! -f "${package_abs}" ]]; then
    echo "实例包不存在: ${package_abs}" >&2
    exit 1
  fi

  new_config="$(instance_config_path "${new_name}")"
  if [[ -e "${new_config}" ]]; then
    echo "目标实例已存在: ${new_name}" >&2
    exit 1
  fi

  mkdir -p "${ROOT_DIR}/.andvm"
  extract_root="$(mktemp -d "${ROOT_DIR}/.andvm/import-tmp.XXXXXX")"
  trap '[[ -n "${extract_root:-}" && -d "${extract_root:-}" ]] && rm -rf "${extract_root}"' RETURN

  tar -C "${extract_root}" -xf "${package_abs}"

  if [[ -d "${extract_root}/package" ]]; then
    package_root="${extract_root}/package"
  else
    package_root="$(find "${extract_root}" -mindepth 1 -maxdepth 2 -type f -name 'manifest.env' -print | head -n1)"
    if [[ -n "${package_root}" ]]; then
      package_root="$(dirname "${package_root}")"
    else
      package_root="$(find "${extract_root}" -mindepth 1 -maxdepth 2 -type f -name 'config.env' -print | head -n1)"
      if [[ -z "${package_root}" ]]; then
        echo "实例包内容无效，未找到 manifest.env/config.env: ${package_abs}" >&2
        exit 1
      fi
      package_root="$(dirname "${package_root}")"
    fi
  fi

  package_config="${package_root}/config.env"
  package_manifest="${package_root}/manifest.env"
  package_disk="${package_root}/system.img"

  if [[ ! -f "${package_config}" ]]; then
    echo "实例包中缺少 config.env: ${package_abs}" >&2
    exit 1
  fi

  if [[ -f "${package_manifest}" ]]; then
    mapfile -t manifest_lines < <(portable_env_assignments "${package_manifest}" SOURCE_INSTANCE)
    if [[ "${#manifest_lines[@]}" -gt 0 ]]; then
      source_instance="${manifest_lines[0]#SOURCE_INSTANCE=}"
    fi
  fi

  mapfile -t package_assignments < <(portable_env_assignments "${package_config}" "${allowed_keys[@]}")

  adb_port="$(next_free_number adb)"
  vnc_display="$(next_free_number vnc)"
  write_instance_config "${new_name}" "${adb_port}" "${vnc_display}"
  if [[ "${#package_assignments[@]}" -gt 0 ]]; then
    python_update_assignments "${new_config}" "${package_assignments[@]}"
  fi
  if [[ "$#" -gt 0 ]]; then
    config_set "${new_name}" "$@"
  fi

  load_config "${new_config}"
  ensure_runtime_dirs
  target_disk="${DISK_IMAGE_ABS}"

  if [[ -f "${package_disk}" ]]; then
    mkdir -p "$(dirname "${target_disk}")"
    cp --reflink=auto --sparse=always "${package_disk}" "${target_disk}"
  else
    "${ROOT_DIR}/scripts/create-disk.sh" "${new_config}"
  fi

  rm -f "${INSTANCE_META_ABS}" "${LAST_LAUNCH_SCRIPT_ABS}" "${PID_FILE_ABS}" "${QMP_SOCKET_ABS}"
  trap - RETURN
  rm -rf "${extract_root}"

  echo "实例包已导入: ${new_name}"
  [[ -n "${source_instance}" ]] && echo "来源实例: ${source_instance}"
  echo "实例包: ${package_abs}"
  echo "配置文件: ${new_config}"
  echo "ADB 端口: ${adb_port}"
  echo "VNC 端口: $((5900 + vnc_display))"
}

backup_instance() {
  local instance_name="${1:-default}"
  local backup_name="${2:-}"
  local config_path backup_root backup_dir timestamp source_disk source_config pid

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再备份: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  timestamp="$(date +%Y%m%d-%H%M%S)"
  if [[ -z "${backup_name}" ]]; then
    backup_name="${timestamp}"
  fi
  require_backup_name "${backup_name}"

  backup_root="${ROOT_DIR}/.andvm/backups/${instance_name}"
  backup_dir="${backup_root}/${backup_name}"
  if [[ -e "${backup_dir}" ]]; then
    echo "备份目录已存在: ${backup_dir}" >&2
    exit 1
  fi

  mkdir -p "${backup_dir}"
  source_disk="${DISK_IMAGE_ABS}"
  source_config="${config_path}"

  cp "${source_config}" "${backup_dir}/config.env"
  if [[ -f "${INSTANCE_META_ABS}" ]]; then
    cp "${INSTANCE_META_ABS}" "${backup_dir}/instance.env"
  fi
  if [[ -f "${LAST_LAUNCH_SCRIPT_ABS}" ]]; then
    cp "${LAST_LAUNCH_SCRIPT_ABS}" "${backup_dir}/launch-last.sh"
  fi
  if [[ -f "${source_disk}" ]]; then
    cp --reflink=auto --sparse=always "${source_disk}" "${backup_dir}/system.img"
  fi

  cat > "${backup_dir}/README.txt" <<EOF
instance=${instance_name}
created_at=${timestamp}
config=${source_config}
disk=${source_disk}
EOF

  echo "实例已备份: ${instance_name}"
  echo "备份目录: ${backup_dir}"
}

create_template() {
  local instance_name="${1:-default}"
  local template_name="${2:-}"
  local config_path target_dir timestamp source_disk pid

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再制作模板: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  timestamp="$(date +%Y%m%d-%H%M%S)"
  if [[ -z "${template_name}" ]]; then
    template_name="${instance_name}-${timestamp}"
  fi
  require_template_name "${template_name}"

  target_dir="$(template_dir "${template_name}")"
  if [[ -e "${target_dir}" ]]; then
    echo "模板已存在: ${target_dir}" >&2
    exit 1
  fi

  mkdir -p "${target_dir}"
  source_disk="${DISK_IMAGE_ABS}"

  write_template_config "${target_dir}/config.env"
  if [[ -f "${source_disk}" ]]; then
    cp --reflink=auto --sparse=always "${source_disk}" "${target_dir}/system.img"
  fi

  cat > "${target_dir}/README.txt" <<EOF
template=${template_name}
source_instance=${instance_name}
created_at=${timestamp}
config=${config_path}
disk=${source_disk}
EOF

  echo "实例模板已创建: ${template_name}"
  echo "来源实例: ${instance_name}"
  echo "模板目录: ${target_dir}"
}

snapshot_instance() {
  local instance_name="${1:-default}"
  local snapshot_name="${2:-}"
  local config_path snapshot_root snapshot_dir timestamp source_disk source_config pid

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再创建快照: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  timestamp="$(date +%Y%m%d-%H%M%S)"
  if [[ -z "${snapshot_name}" ]]; then
    snapshot_name="${timestamp}"
  fi
  require_backup_name "${snapshot_name}"

  snapshot_root="$(instance_snapshot_root "${instance_name}")"
  snapshot_dir="${snapshot_root}/${snapshot_name}"
  if [[ -e "${snapshot_dir}" ]]; then
    echo "快照目录已存在: ${snapshot_dir}" >&2
    exit 1
  fi

  mkdir -p "${snapshot_dir}"
  source_disk="${DISK_IMAGE_ABS}"
  source_config="${config_path}"

  cp "${source_config}" "${snapshot_dir}/config.env"
  if [[ -f "${INSTANCE_META_ABS}" ]]; then
    cp "${INSTANCE_META_ABS}" "${snapshot_dir}/instance.env"
  fi
  if [[ -f "${LAST_LAUNCH_SCRIPT_ABS}" ]]; then
    cp "${LAST_LAUNCH_SCRIPT_ABS}" "${snapshot_dir}/launch-last.sh"
  fi
  if [[ -f "${source_disk}" ]]; then
    cp --reflink=auto --sparse=always "${source_disk}" "${snapshot_dir}/system.img"
  fi

  cat > "${snapshot_dir}/README.txt" <<EOF
instance=${instance_name}
kind=snapshot
created_at=${timestamp}
config=${source_config}
disk=${source_disk}
EOF

  echo "实例快照已创建: ${instance_name}"
  echo "快照目录: ${snapshot_dir}"
}

list_backups() {
  local instance_name="${1:-default}"
  local backup_root created_at backup_name system_img size_bytes backup_path

  backup_root="$(instance_backup_root "${instance_name}")"
  if [[ ! -d "${backup_root}" ]]; then
    exit 0
  fi

  find "${backup_root}" -mindepth 1 -maxdepth 1 -type d | sort | while IFS= read -r backup_path; do
    [[ -z "${backup_path}" ]] && continue
    backup_name="$(basename "${backup_path}")"
    created_at="${backup_name}"
    if [[ -f "${backup_path}/README.txt" ]]; then
      created_at="$(awk -F= '/^created_at=/{print $2}' "${backup_path}/README.txt" | head -1)"
      [[ -z "${created_at}" ]] && created_at="${backup_name}"
    fi
    system_img="${backup_path}/system.img"
    if [[ -f "${system_img}" ]]; then
      size_bytes="$(stat -c%s "${system_img}")"
    else
      size_bytes=0
    fi
    printf '%s\t%s\t%s\t%s\n' "${backup_name}" "${created_at}" "${size_bytes}" "${backup_path}"
  done
}

list_snapshots() {
  local instance_name="${1:-default}"
  local snapshot_root created_at snapshot_name system_img size_bytes snapshot_path

  snapshot_root="$(instance_snapshot_root "${instance_name}")"
  if [[ ! -d "${snapshot_root}" ]]; then
    exit 0
  fi

  find "${snapshot_root}" -mindepth 1 -maxdepth 1 -type d | sort | while IFS= read -r snapshot_path; do
    [[ -z "${snapshot_path}" ]] && continue
    snapshot_name="$(basename "${snapshot_path}")"
    created_at="${snapshot_name}"
    if [[ -f "${snapshot_path}/README.txt" ]]; then
      created_at="$(awk -F= '/^created_at=/{print $2}' "${snapshot_path}/README.txt" | head -1)"
      [[ -z "${created_at}" ]] && created_at="${snapshot_name}"
    fi
    system_img="${snapshot_path}/system.img"
    if [[ -f "${system_img}" ]]; then
      size_bytes="$(stat -c%s "${system_img}")"
    else
      size_bytes=0
    fi
    printf '%s\t%s\t%s\t%s\n' "${snapshot_name}" "${created_at}" "${size_bytes}" "${snapshot_path}"
  done
}

list_templates() {
  local root template_name created_at system_img size_bytes template_path

  root="$(template_root)"
  if [[ ! -d "${root}" ]]; then
    exit 0
  fi

  find "${root}" -mindepth 1 -maxdepth 1 -type d | sort | while IFS= read -r template_path; do
    [[ -z "${template_path}" ]] && continue
    template_name="$(basename "${template_path}")"
    created_at="${template_name}"
    if [[ -f "${template_path}/README.txt" ]]; then
      created_at="$(awk -F= '/^created_at=/{print $2}' "${template_path}/README.txt" | head -1)"
      [[ -z "${created_at}" ]] && created_at="${template_name}"
    fi
    system_img="${template_path}/system.img"
    if [[ -f "${system_img}" ]]; then
      size_bytes="$(stat -c%s "${system_img}")"
    else
      size_bytes=0
    fi
    printf '%s\t%s\t%s\t%s\n' "${template_name}" "${created_at}" "${size_bytes}" "${template_path}"
  done
}

delete_backup() {
  local instance_name="${1:-default}"
  local backup_name="${2:-}"
  local backup_root backup_dir

  require_backup_name "${backup_name}"

  backup_root="$(instance_backup_root "${instance_name}")"
  backup_dir="${backup_root}/${backup_name}"
  if [[ ! -d "${backup_dir}" ]]; then
    echo "备份不存在: ${backup_dir}" >&2
    exit 1
  fi

  rm -rf "${backup_dir}"
  rmdir "${backup_root}" 2>/dev/null || true

  echo "备份已删除: ${instance_name}/${backup_name}"
}

delete_snapshot() {
  local instance_name="${1:-default}"
  local snapshot_name="${2:-}"
  local snapshot_root snapshot_dir

  require_backup_name "${snapshot_name}"

  snapshot_root="$(instance_snapshot_root "${instance_name}")"
  snapshot_dir="${snapshot_root}/${snapshot_name}"
  if [[ ! -d "${snapshot_dir}" ]]; then
    echo "快照不存在: ${snapshot_dir}" >&2
    exit 1
  fi

  rm -rf "${snapshot_dir}"
  rmdir "${snapshot_root}" 2>/dev/null || true

  echo "快照已删除: ${instance_name}/${snapshot_name}"
}

delete_template() {
  local template_name="${1:-}"
  local target_dir root

  require_template_name "${template_name}"
  target_dir="$(template_dir "${template_name}")"
  if [[ ! -d "${target_dir}" ]]; then
    echo "模板不存在: ${target_dir}" >&2
    exit 1
  fi

  rm -rf "${target_dir}"
  root="$(template_root)"
  rmdir "${root}" 2>/dev/null || true

  echo "模板已删除: ${template_name}"
}

restore_backup() {
  local instance_name="${1:-default}"
  local backup_name="${2:-}"
  local config_path backup_root backup_dir pid

  require_backup_name "${backup_name}"

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再恢复备份: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  backup_root="$(instance_backup_root "${instance_name}")"
  backup_dir="${backup_root}/${backup_name}"
  if [[ ! -d "${backup_dir}" ]]; then
    echo "备份不存在: ${backup_dir}" >&2
    exit 1
  fi

  if [[ -f "${backup_dir}/config.env" ]]; then
    cp "${backup_dir}/config.env" "${config_path}"
  fi

  load_config "${config_path}"
  ensure_runtime_dirs

  if [[ -f "${backup_dir}/system.img" ]]; then
    cp --reflink=auto --sparse=always "${backup_dir}/system.img" "${DISK_IMAGE_ABS}"
  fi

  if [[ -f "${backup_dir}/instance.env" ]]; then
    cp "${backup_dir}/instance.env" "${INSTANCE_META_ABS}"
  fi
  if [[ -f "${backup_dir}/launch-last.sh" ]]; then
    cp "${backup_dir}/launch-last.sh" "${LAST_LAUNCH_SCRIPT_ABS}"
  fi

  echo "备份已恢复: ${instance_name} <- ${backup_name}"
}

restore_snapshot() {
  local instance_name="${1:-default}"
  local snapshot_name="${2:-}"
  local config_path snapshot_root snapshot_dir pid

  require_backup_name "${snapshot_name}"

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  if pid="$(instance_pid_if_running)"; then
    echo "实例正在运行，请先停止后再恢复快照: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  snapshot_root="$(instance_snapshot_root "${instance_name}")"
  snapshot_dir="${snapshot_root}/${snapshot_name}"
  if [[ ! -d "${snapshot_dir}" ]]; then
    echo "快照不存在: ${snapshot_dir}" >&2
    exit 1
  fi

  if [[ -f "${snapshot_dir}/config.env" ]]; then
    cp "${snapshot_dir}/config.env" "${config_path}"
  fi

  load_config "${config_path}"
  ensure_runtime_dirs

  if [[ -f "${snapshot_dir}/system.img" ]]; then
    cp --reflink=auto --sparse=always "${snapshot_dir}/system.img" "${DISK_IMAGE_ABS}"
  fi

  if [[ -f "${snapshot_dir}/instance.env" ]]; then
    cp "${snapshot_dir}/instance.env" "${INSTANCE_META_ABS}"
  fi
  if [[ -f "${snapshot_dir}/launch-last.sh" ]]; then
    cp "${snapshot_dir}/launch-last.sh" "${LAST_LAUNCH_SCRIPT_ABS}"
  fi

  echo "快照已恢复: ${instance_name} <- ${snapshot_name}"
}

create_instance_from_template() {
  local new_name="${1:-}"
  local template_name="${2:-}"
  local new_config adb_port vnc_display template_config template_disk target_disk

  require_instance_name "${new_name}"
  require_template_name "${template_name}"

  new_config="$(instance_config_path "${new_name}")"
  if [[ -f "${new_config}" ]]; then
    echo "目标实例已存在: ${new_name}" >&2
    exit 1
  fi

  template_config="$(template_dir "${template_name}")/config.env"
  template_disk="$(template_dir "${template_name}")/system.img"
  if [[ ! -f "${template_config}" ]]; then
    echo "模板配置不存在: ${template_config}" >&2
    exit 1
  fi

  adb_port="$(next_free_number adb)"
  vnc_display="$(next_free_number vnc)"
  write_instance_config "${new_name}" "${adb_port}" "${vnc_display}"
  copy_template_settings_to_instance_config "${new_config}" "${template_config}"

  load_config "${new_config}"
  ensure_runtime_dirs
  target_disk="${DISK_IMAGE_ABS}"

  if [[ -f "${template_disk}" ]]; then
    mkdir -p "$(dirname "${target_disk}")"
    cp --reflink=auto --sparse=always "${template_disk}" "${target_disk}"
  else
    "${ROOT_DIR}/scripts/create-disk.sh" "${new_config}"
  fi

  rm -f "${INSTANCE_META_ABS}" "${LAST_LAUNCH_SCRIPT_ABS}" "${PID_FILE_ABS}" "${QMP_SOCKET_ABS}"

  echo "实例已从模板创建: ${new_name} <- ${template_name}"
  echo "配置文件: ${new_config}"
  echo "ADB 端口: ${adb_port}"
  echo "VNC 端口: $((5900 + vnc_display))"
}

create_many_from_template() {
  local template_name="${1:-}"
  shift || true
  local status=0 instance_name output

  require_template_name "${template_name}"
  if [[ "$#" -eq 0 ]]; then
    echo "请至少提供一个实例名。" >&2
    exit 1
  fi

  for instance_name in "$@"; do
    [[ -z "${instance_name}" ]] && continue
    echo "===== ${instance_name} ====="
    if output="$("${ROOT_DIR}/vm.sh" create-from-template "${instance_name}" "${template_name}" 2>&1)"; then
      printf '%s\n' "${output}"
    else
      status=1
      printf '%s\n' "${output}" >&2
    fi
    echo
  done

  return "${status}"
}

adb_target_for_instance() {
  local instance_name="${1:-default}"
  local config_path pid

  if ! have_cmd adb; then
    echo "未找到 adb。" >&2
    exit 1
  fi

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"

  if ! bool_enabled "${ADB_FORWARD_ENABLED}"; then
    echo "当前实例未启用 ADB 转发。" >&2
    exit 1
  fi

  local pid
  if ! pid="$(instance_pid_if_running)"; then
    echo "实例未运行，无法安装 APK: ${instance_name}" >&2
    exit 1
  fi

  printf '127.0.0.1:%s\n' "${ADB_HOST_PORT}"
}

adb_target_for_install() {
  adb_target_for_instance "${1:-default}"
}

reset_guest_metrics_cache_vars() {
  GUEST_CACHE_LAST_ATTEMPT_AT=0
  GUEST_CACHE_LAST_RESULT="none"
  GUEST_CACHE_LAST_SAMPLE_AT=0
  GUEST_CACHE_LAST_RX_BYTES=0
  GUEST_CACHE_LAST_TX_BYTES=0
  GUEST_CACHE_NET_RX_BPS=0
  GUEST_CACHE_NET_TX_BPS=0
  GUEST_CACHE_MEM_TOTAL_KIB=0
  GUEST_CACHE_MEM_AVAIL_KIB=0
  GUEST_CACHE_MEM_USED_KIB=0
  GUEST_CACHE_PROCESS_COUNT=0
}

load_guest_metrics_cache() {
  local cache_path="${1:-}"

  reset_guest_metrics_cache_vars
  if [[ -n "${cache_path}" && -f "${cache_path}" ]]; then
    # shellcheck disable=SC1090
    source "${cache_path}"
  fi
}

save_guest_metrics_cache() {
  local cache_path="${1:-}"

  [[ -n "${cache_path}" ]] || return 0
  mkdir -p "$(dirname "${cache_path}")"
  cat > "${cache_path}" <<EOF
GUEST_CACHE_LAST_ATTEMPT_AT=${GUEST_CACHE_LAST_ATTEMPT_AT}
GUEST_CACHE_LAST_RESULT=${GUEST_CACHE_LAST_RESULT}
GUEST_CACHE_LAST_SAMPLE_AT=${GUEST_CACHE_LAST_SAMPLE_AT}
GUEST_CACHE_LAST_RX_BYTES=${GUEST_CACHE_LAST_RX_BYTES}
GUEST_CACHE_LAST_TX_BYTES=${GUEST_CACHE_LAST_TX_BYTES}
GUEST_CACHE_NET_RX_BPS=${GUEST_CACHE_NET_RX_BPS}
GUEST_CACHE_NET_TX_BPS=${GUEST_CACHE_NET_TX_BPS}
GUEST_CACHE_MEM_TOTAL_KIB=${GUEST_CACHE_MEM_TOTAL_KIB}
GUEST_CACHE_MEM_AVAIL_KIB=${GUEST_CACHE_MEM_AVAIL_KIB}
GUEST_CACHE_MEM_USED_KIB=${GUEST_CACHE_MEM_USED_KIB}
GUEST_CACHE_PROCESS_COUNT=${GUEST_CACHE_PROCESS_COUNT}
EOF
}

adb_target_is_ready() {
  local target="${1:-}"

  [[ -n "${target}" ]] || return 1
  adb devices 2>/dev/null | awk 'NR > 1 && $2 == "device" {print $1}' | grep -Fxq "${target}"
}

try_connect_adb_target() {
  local target="${1:-}"

  [[ -n "${target}" ]] || return 1
  if adb_target_is_ready "${target}"; then
    return 0
  fi

  if have_cmd timeout; then
    timeout 2s adb connect "${target}" >/dev/null 2>&1 || true
  else
    adb connect "${target}" >/dev/null 2>&1 || true
  fi

  adb_target_is_ready "${target}"
}

collect_guest_runtime_snapshot() {
  local target="${1:-}"

  [[ -n "${target}" ]] || return 1
  if have_cmd timeout; then
    timeout 2s adb -s "${target}" shell sh -c \
      'printf "__ANDVM_NET__\n"; cat /proc/net/dev 2>/dev/null; printf "__ANDVM_MEM__\n"; cat /proc/meminfo 2>/dev/null; printf "__ANDVM_PS__\n"; (ps -A 2>/dev/null || ps 2>/dev/null) 2>/dev/null' \
      2>/dev/null || return 1
  else
    adb -s "${target}" shell sh -c \
      'printf "__ANDVM_NET__\n"; cat /proc/net/dev 2>/dev/null; printf "__ANDVM_MEM__\n"; cat /proc/meminfo 2>/dev/null; printf "__ANDVM_PS__\n"; (ps -A 2>/dev/null || ps 2>/dev/null) 2>/dev/null' \
      2>/dev/null || return 1
  fi
}

guest_net_totals_from_text() {
  local raw_text="${1:-}"

  printf '%s\n' "${raw_text}" | awk '
    BEGIN {rx = 0; tx = 0}
    /:/ {
      line = $0
      sub(/^[[:space:]]+/, "", line)
      split(line, parts, /[:[:space:]]+/)
      iface = parts[1]
      if (iface == "lo" || iface == "") {
        next
      }
      if (parts[2] ~ /^[0-9]+$/) {
        rx += parts[2]
      }
      if (parts[10] ~ /^[0-9]+$/) {
        tx += parts[10]
      }
    }
    END { printf "%.0f %.0f\n", rx + 0, tx + 0 }
  '
}

guest_process_count_from_text() {
  local raw_text="${1:-}"

  printf '%s\n' "${raw_text}" | awk '
    NF {
      if (!seen_first) {
        seen_first = 1
        if ($0 ~ /PID/ || $0 ~ /USER/) {
          next
        }
      }
      count++
    }
    END { print count + 0 }
  '
}

python_cmd_for_scripts() {
  if have_cmd python3; then
    printf '%s\n' "python3"
    return 0
  fi
  if have_cmd python; then
    printf '%s\n' "python"
    return 0
  fi
  return 1
}

apply_cached_guest_metrics() {
  GUEST_METRICS_AVAILABLE=1
  GUEST_METRICS_SOURCE="cache"
  GUEST_METRICS_NET_RX_BPS="${GUEST_CACHE_NET_RX_BPS}"
  GUEST_METRICS_NET_TX_BPS="${GUEST_CACHE_NET_TX_BPS}"
  GUEST_METRICS_MEM_TOTAL_KIB="${GUEST_CACHE_MEM_TOTAL_KIB}"
  GUEST_METRICS_MEM_AVAIL_KIB="${GUEST_CACHE_MEM_AVAIL_KIB}"
  GUEST_METRICS_MEM_USED_KIB="${GUEST_CACHE_MEM_USED_KIB}"
  GUEST_METRICS_PROCESS_COUNT="${GUEST_CACHE_PROCESS_COUNT}"
}

guest_agent_exec_capture() {
  local socket_path="${1:-}"
  shift || true
  local py_bin

  [[ -n "${socket_path}" ]] || return 1
  py_bin="$(python_cmd_for_scripts)" || return 1

  "${py_bin}" - "$socket_path" "$@" <<'PY'
import base64
import json
import socket
import sys
import time

if len(sys.argv) < 3:
    sys.exit(2)

sock_path = sys.argv[1]
exec_path = sys.argv[2]
exec_args = sys.argv[3:]


def read_json_line(file_obj, timeout=5.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        line = file_obj.readline()
        if not line:
            raise EOFError("socket closed")
        text = line.decode("utf-8", "replace").strip()
        if not text:
            continue
        return json.loads(text)
    raise TimeoutError("timeout")


def rpc(file_obj, payload, timeout=5.0):
    file_obj.write((json.dumps(payload) + "\r\n").encode("utf-8"))
    file_obj.flush()
    deadline = time.time() + timeout
    while time.time() < deadline:
        reply = read_json_line(file_obj, timeout=timeout)
        if "event" in reply:
            continue
        return reply
    raise TimeoutError("timeout")


try:
    sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    sock.settimeout(5.0)
    sock.connect(sock_path)
    file_obj = sock.makefile("rwb", buffering=0)
    try:
        greeting = read_json_line(file_obj, timeout=3.0)
        if "QGA" not in greeting and "return" not in greeting:
            pass
        ping = rpc(file_obj, {"execute": "guest-ping"}, timeout=5.0)
        if "error" in ping:
            raise RuntimeError(ping["error"])
        started = rpc(
            file_obj,
            {
                "execute": "guest-exec",
                "arguments": {
                    "path": exec_path,
                    "arg": exec_args,
                    "capture-output": True,
                },
            },
            timeout=8.0,
        )
        if "error" in started:
            raise RuntimeError(started["error"])
        pid = started.get("return", {}).get("pid")
        if pid is None:
            raise RuntimeError("missing pid")

        deadline = time.time() + 12.0
        while time.time() < deadline:
            status = rpc(
                file_obj,
                {"execute": "guest-exec-status", "arguments": {"pid": pid}},
                timeout=8.0,
            )
            if "error" in status:
                raise RuntimeError(status["error"])
            result = status.get("return", {})
            if result.get("exited"):
                out_data = result.get("out-data") or ""
                err_data = result.get("err-data") or ""
                try:
                    out_bytes = base64.b64decode(out_data) if out_data else b""
                except Exception:
                    out_bytes = b""
                try:
                    err_bytes = base64.b64decode(err_data) if err_data else b""
                except Exception:
                    err_bytes = b""
                if err_bytes:
                    sys.stderr.write(err_bytes.decode("utf-8", "replace"))
                sys.stdout.write(out_bytes.decode("utf-8", "replace"))
                sys.exit(int(result.get("exitcode", 0)))
            time.sleep(0.25)
        raise TimeoutError("guest-exec timeout")
    finally:
        try:
            file_obj.close()
        except Exception:
            pass
        sock.close()
except Exception as exc:
    sys.stderr.write(str(exc) + "\n")
    sys.exit(1)
PY
}

guest_windows_net_totals_from_text() {
  local raw_text="${1:-}"

  printf '%s\n' "${raw_text}" | awk -F'|' '
    BEGIN {rx = 0; tx = 0}
    NF >= 3 {
      iface = tolower($1)
      if (iface ~ /loopback/ || iface ~ /teredo/ || iface ~ /isatap/) {
        next
      }
      if ($2 ~ /^[0-9]+$/) {
        rx += $2
      }
      if ($3 ~ /^[0-9]+$/) {
        tx += $3
      }
    }
    END { printf "%.0f %.0f\n", rx + 0, tx + 0 }
  '
}

guest_windows_mem_from_text() {
  local raw_text="${1:-}"
  local total_kib free_kib used_kib

  total_kib="$(printf '%s\n' "${raw_text}" | awk -F'=' '/^TotalVisibleMemorySize=/ {print $2; exit}')"
  free_kib="$(printf '%s\n' "${raw_text}" | awk -F'=' '/^FreePhysicalMemory=/ {print $2; exit}')"

  if [[ -n "${total_kib}" && -n "${free_kib}" && "${total_kib}" =~ ^[0-9]+$ && "${free_kib}" =~ ^[0-9]+$ ]]; then
    if (( free_kib > total_kib )); then
      used_kib=0
    else
      used_kib=$(( total_kib - free_kib ))
    fi
  else
    used_kib=""
  fi

  printf '%s %s %s\n' "${total_kib}" "${free_kib}" "${used_kib}"
}

guest_windows_process_count_from_text() {
  local raw_text="${1:-}"

  printf '%s\n' "${raw_text}" | awk '
    NF && $0 ~ /^[0-9]+$/ { print $0; found = 1; exit }
    END { if (!found) print 0 }
  '
}

collect_guest_runtime_metrics() {
  local runtime_state="${1:-stopped}"
  local now refresh_interval target raw_output net_raw mem_raw ps_raw
  local rx_bytes tx_bytes total_kib avail_kib free_kib buffers_kib cached_kib used_kib process_count
  local delta_seconds=0
  local cached_available=0
  local guest_mode="" unavailable_status="" source_name="" powershell_script=""

  GUEST_METRICS_AVAILABLE=0
  GUEST_METRICS_STATUS="not_running"
  GUEST_METRICS_SOURCE=""
  GUEST_METRICS_NET_RX_BPS=""
  GUEST_METRICS_NET_TX_BPS=""
  GUEST_METRICS_MEM_TOTAL_KIB=""
  GUEST_METRICS_MEM_AVAIL_KIB=""
  GUEST_METRICS_MEM_USED_KIB=""
  GUEST_METRICS_PROCESS_COUNT=""

  load_guest_metrics_cache "${GUEST_METRICS_CACHE_ABS}"

  if (( GUEST_CACHE_MEM_TOTAL_KIB > 0 || GUEST_CACHE_PROCESS_COUNT > 0 )); then
    cached_available=1
  fi

  case "${runtime_state}" in
    suspended)
      if (( cached_available )); then
        apply_cached_guest_metrics
        GUEST_METRICS_NET_RX_BPS=0
        GUEST_METRICS_NET_TX_BPS=0
      fi
      GUEST_METRICS_STATUS="suspended"
      return 0
      ;;
    running) ;;
    *)
      GUEST_METRICS_STATUS="not_running"
      return 0
      ;;
  esac

  case "${GUEST_OS_FAMILY}" in
    android)
      guest_mode="adb"
      unavailable_status="adb_unavailable"
      source_name="adb"
      if ! bool_enabled "${ADB_FORWARD_ENABLED}"; then
        GUEST_METRICS_STATUS="adb_disabled"
        return 0
      fi
      if ! have_cmd adb; then
        GUEST_METRICS_STATUS="adb_missing"
        return 0
      fi
      ;;
    linux|windows)
      guest_mode="guest-agent"
      unavailable_status="guest_agent_unavailable"
      source_name="guest-agent"
      if ! bool_enabled "${GUEST_AGENT_ENABLED}"; then
        GUEST_METRICS_STATUS="guest_agent_disabled"
        return 0
      fi
      if ! python_cmd_for_scripts >/dev/null 2>&1; then
        GUEST_METRICS_STATUS="python_missing"
        return 0
      fi
      ;;
    *)
      GUEST_METRICS_STATUS="not_supported"
      return 0
      ;;
  esac

  now="$(date +%s)"
  if [[ "${GUEST_CACHE_LAST_RESULT}" == "ok" ]]; then
    refresh_interval=4
  else
    refresh_interval=12
  fi

  if (( now - GUEST_CACHE_LAST_ATTEMPT_AT < refresh_interval )); then
    if [[ "${GUEST_CACHE_LAST_RESULT}" == "ok" ]]; then
      if (( cached_available )); then
        apply_cached_guest_metrics
      fi
      GUEST_METRICS_STATUS="cached"
    else
      if (( cached_available )); then
        apply_cached_guest_metrics
      fi
      GUEST_METRICS_STATUS="${unavailable_status}"
    fi
    return 0
  fi

  GUEST_CACHE_LAST_ATTEMPT_AT="${now}"
  if [[ "${guest_mode}" == "adb" ]]; then
    target="127.0.0.1:${ADB_HOST_PORT}"
    if ! try_connect_adb_target "${target}"; then
      GUEST_CACHE_LAST_RESULT="fail"
      save_guest_metrics_cache "${GUEST_METRICS_CACHE_ABS}"
      if (( cached_available )); then
        apply_cached_guest_metrics
      fi
      GUEST_METRICS_STATUS="${unavailable_status}"
      return 0
    fi

    if ! raw_output="$(collect_guest_runtime_snapshot "${target}")"; then
      GUEST_CACHE_LAST_RESULT="fail"
      save_guest_metrics_cache "${GUEST_METRICS_CACHE_ABS}"
      if (( cached_available )); then
        apply_cached_guest_metrics
      fi
      GUEST_METRICS_STATUS="${unavailable_status}"
      return 0
    fi

    raw_output="${raw_output//$'\r'/}"
    net_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_NET__$/,/^__ANDVM_MEM__$/p' | sed '1d;$d')"
    mem_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_MEM__$/,/^__ANDVM_PS__$/p' | sed '1d;$d')"
    ps_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_PS__$/,$p' | sed '1d')"

    read -r rx_bytes tx_bytes <<<"$(guest_net_totals_from_text "${net_raw}")"
    total_kib="$(printf '%s\n' "${mem_raw}" | awk '/^MemTotal:[[:space:]]+/ {print $2; exit}')"
    avail_kib="$(printf '%s\n' "${mem_raw}" | awk '/^MemAvailable:[[:space:]]+/ {print $2; exit}')"
    if [[ -z "${avail_kib}" ]]; then
      free_kib="$(printf '%s\n' "${mem_raw}" | awk '/^MemFree:[[:space:]]+/ {print $2; exit}')"
      buffers_kib="$(printf '%s\n' "${mem_raw}" | awk '/^Buffers:[[:space:]]+/ {print $2; exit}')"
      cached_kib="$(printf '%s\n' "${mem_raw}" | awk '/^Cached:[[:space:]]+/ {print $2; exit}')"
      if [[ -n "${free_kib}" || -n "${buffers_kib}" || -n "${cached_kib}" ]]; then
        avail_kib=$(( ${free_kib:-0} + ${buffers_kib:-0} + ${cached_kib:-0} ))
      fi
    fi
    if [[ -n "${total_kib}" && -n "${avail_kib}" && "${total_kib}" =~ ^[0-9]+$ && "${avail_kib}" =~ ^[0-9]+$ ]]; then
      if (( avail_kib > total_kib )); then
        used_kib=0
      else
        used_kib=$(( total_kib - avail_kib ))
      fi
    else
      used_kib=""
    fi
    process_count="$(guest_process_count_from_text "${ps_raw}")"
  else
    if [[ ! -S "${GUEST_AGENT_SOCKET_ABS}" ]]; then
      GUEST_CACHE_LAST_RESULT="fail"
      save_guest_metrics_cache "${GUEST_METRICS_CACHE_ABS}"
      if (( cached_available )); then
        apply_cached_guest_metrics
      fi
      GUEST_METRICS_STATUS="${unavailable_status}"
      return 0
    fi

    if [[ "${GUEST_OS_FAMILY}" == "linux" ]]; then
      if ! raw_output="$(guest_agent_exec_capture "${GUEST_AGENT_SOCKET_ABS}" \
        sh \
        -lc \
        'printf "__ANDVM_NET__\n"; cat /proc/net/dev 2>/dev/null; printf "__ANDVM_MEM__\n"; cat /proc/meminfo 2>/dev/null; printf "__ANDVM_PS__\n"; (ps -A 2>/dev/null || ps 2>/dev/null) 2>/dev/null')"; then
        GUEST_CACHE_LAST_RESULT="fail"
        save_guest_metrics_cache "${GUEST_METRICS_CACHE_ABS}"
        if (( cached_available )); then
          apply_cached_guest_metrics
        fi
        GUEST_METRICS_STATUS="${unavailable_status}"
        return 0
      fi

      raw_output="${raw_output//$'\r'/}"
      net_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_NET__$/,/^__ANDVM_MEM__$/p' | sed '1d;$d')"
      mem_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_MEM__$/,/^__ANDVM_PS__$/p' | sed '1d;$d')"
      ps_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_PS__$/,$p' | sed '1d')"

      read -r rx_bytes tx_bytes <<<"$(guest_net_totals_from_text "${net_raw}")"
      total_kib="$(printf '%s\n' "${mem_raw}" | awk '/^MemTotal:[[:space:]]+/ {print $2; exit}')"
      avail_kib="$(printf '%s\n' "${mem_raw}" | awk '/^MemAvailable:[[:space:]]+/ {print $2; exit}')"
      if [[ -z "${avail_kib}" ]]; then
        free_kib="$(printf '%s\n' "${mem_raw}" | awk '/^MemFree:[[:space:]]+/ {print $2; exit}')"
        buffers_kib="$(printf '%s\n' "${mem_raw}" | awk '/^Buffers:[[:space:]]+/ {print $2; exit}')"
        cached_kib="$(printf '%s\n' "${mem_raw}" | awk '/^Cached:[[:space:]]+/ {print $2; exit}')"
        if [[ -n "${free_kib}" || -n "${buffers_kib}" || -n "${cached_kib}" ]]; then
          avail_kib=$(( ${free_kib:-0} + ${buffers_kib:-0} + ${cached_kib:-0} ))
        fi
      fi
      if [[ -n "${total_kib}" && -n "${avail_kib}" && "${total_kib}" =~ ^[0-9]+$ && "${avail_kib}" =~ ^[0-9]+$ ]]; then
        if (( avail_kib > total_kib )); then
          used_kib=0
        else
          used_kib=$(( total_kib - avail_kib ))
        fi
      else
        used_kib=""
      fi
      process_count="$(guest_process_count_from_text "${ps_raw}")"
    else
      powershell_script="[Console]::OutputEncoding = [System.Text.Encoding]::UTF8; \$ErrorActionPreference='SilentlyContinue'; Write-Output '__ANDVM_NET__'; Get-NetAdapterStatistics | ForEach-Object { \"\$($_.Name)|\$($_.ReceivedBytes)|\$($_.SentBytes)\" }; Write-Output '__ANDVM_MEM__'; \$os = Get-CimInstance Win32_OperatingSystem; if (\$null -eq \$os) { \$os = Get-WmiObject Win32_OperatingSystem; }; if (\$null -ne \$os) { \"TotalVisibleMemorySize=\$($os.TotalVisibleMemorySize)\"; \"FreePhysicalMemory=\$($os.FreePhysicalMemory)\"; }; Write-Output '__ANDVM_PS__'; (Get-Process | Measure-Object).Count"
      if ! raw_output="$(guest_agent_exec_capture "${GUEST_AGENT_SOCKET_ABS}" \
        powershell.exe \
        -NoProfile \
        -NonInteractive \
        -ExecutionPolicy \
        Bypass \
        -Command \
        "${powershell_script}")"; then
        GUEST_CACHE_LAST_RESULT="fail"
        save_guest_metrics_cache "${GUEST_METRICS_CACHE_ABS}"
        if (( cached_available )); then
          apply_cached_guest_metrics
        fi
        GUEST_METRICS_STATUS="${unavailable_status}"
        return 0
      fi

      raw_output="${raw_output//$'\r'/}"
      net_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_NET__$/,/^__ANDVM_MEM__$/p' | sed '1d;$d')"
      mem_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_MEM__$/,/^__ANDVM_PS__$/p' | sed '1d;$d')"
      ps_raw="$(printf '%s\n' "${raw_output}" | sed -n '/^__ANDVM_PS__$/,$p' | sed '1d')"

      read -r rx_bytes tx_bytes <<<"$(guest_windows_net_totals_from_text "${net_raw}")"
      read -r total_kib avail_kib used_kib <<<"$(guest_windows_mem_from_text "${mem_raw}")"
      process_count="$(guest_windows_process_count_from_text "${ps_raw}")"
    fi
  fi

  if [[ "${GUEST_CACHE_LAST_SAMPLE_AT}" =~ ^[0-9]+$ && "${GUEST_CACHE_LAST_RX_BYTES}" =~ ^[0-9]+$ && "${GUEST_CACHE_LAST_TX_BYTES}" =~ ^[0-9]+$ ]]; then
    delta_seconds=$(( now - GUEST_CACHE_LAST_SAMPLE_AT ))
  fi
  if (( delta_seconds > 0 )) && [[ "${rx_bytes}" =~ ^[0-9]+$ && "${tx_bytes}" =~ ^[0-9]+$ ]]; then
    if (( rx_bytes >= GUEST_CACHE_LAST_RX_BYTES )); then
      GUEST_METRICS_NET_RX_BPS=$(( (rx_bytes - GUEST_CACHE_LAST_RX_BYTES) / delta_seconds ))
    else
      GUEST_METRICS_NET_RX_BPS=0
    fi
    if (( tx_bytes >= GUEST_CACHE_LAST_TX_BYTES )); then
      GUEST_METRICS_NET_TX_BPS=$(( (tx_bytes - GUEST_CACHE_LAST_TX_BYTES) / delta_seconds ))
    else
      GUEST_METRICS_NET_TX_BPS=0
    fi
  else
    GUEST_METRICS_NET_RX_BPS=0
    GUEST_METRICS_NET_TX_BPS=0
  fi

  GUEST_METRICS_MEM_TOTAL_KIB="${total_kib}"
  GUEST_METRICS_MEM_AVAIL_KIB="${avail_kib}"
  GUEST_METRICS_MEM_USED_KIB="${used_kib}"
  GUEST_METRICS_PROCESS_COUNT="${process_count}"

  if [[ -n "${GUEST_METRICS_MEM_TOTAL_KIB}" || -n "${GUEST_METRICS_PROCESS_COUNT}" ]]; then
    GUEST_METRICS_AVAILABLE=1
    GUEST_METRICS_STATUS="ok"
    GUEST_METRICS_SOURCE="${source_name}"
    GUEST_CACHE_LAST_RESULT="ok"
  else
    GUEST_METRICS_STATUS="${unavailable_status}"
    GUEST_CACHE_LAST_RESULT="fail"
  fi

  GUEST_CACHE_LAST_SAMPLE_AT="${now}"
  GUEST_CACHE_LAST_RX_BYTES="${rx_bytes:-0}"
  GUEST_CACHE_LAST_TX_BYTES="${tx_bytes:-0}"
  GUEST_CACHE_NET_RX_BPS="${GUEST_METRICS_NET_RX_BPS:-0}"
  GUEST_CACHE_NET_TX_BPS="${GUEST_METRICS_NET_TX_BPS:-0}"
  GUEST_CACHE_MEM_TOTAL_KIB="${GUEST_METRICS_MEM_TOTAL_KIB:-0}"
  GUEST_CACHE_MEM_AVAIL_KIB="${GUEST_METRICS_MEM_AVAIL_KIB:-0}"
  GUEST_CACHE_MEM_USED_KIB="${GUEST_METRICS_MEM_USED_KIB:-0}"
  GUEST_CACHE_PROCESS_COUNT="${GUEST_METRICS_PROCESS_COUNT:-0}"
  save_guest_metrics_cache "${GUEST_METRICS_CACHE_ABS}"
}

install_apk_files() {
  local instance_name="${1:-default}"
  shift || true
  local apk_path target count=0

  if [[ "$#" -eq 0 ]]; then
    echo "请至少提供一个 APK 路径。" >&2
    exit 1
  fi

  for apk_path in "$@"; do
    if [[ ! -f "${apk_path}" ]]; then
      echo "APK 不存在: ${apk_path}" >&2
      exit 1
    fi
  done

  target="$(adb_target_for_install "${instance_name}")"
  adb connect "${target}" >/dev/null

  for apk_path in "$@"; do
    count=$((count + 1))
    echo "[$(printf '%02d' "${count}")] 安装 APK: ${apk_path}"
    adb -s "${target}" install -r "${apk_path}"
  done

  echo "APK 安装完成: ${instance_name} (${count} 个)"
}

install_apk() {
  local instance_name="${1:-default}"
  local apk_path="${2:-}"

  if [[ -z "${apk_path}" ]]; then
    echo "请提供 APK 路径。" >&2
    exit 1
  fi

  install_apk_files "${instance_name}" "${apk_path}"
}

show_instance_metrics() {
  local instance_name="${1:-default}"
  local config_path running pid cpu_percent rss_kib vsz_kib elapsed threads process_state runtime_state

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  running=0
  pid=""
  cpu_percent=""
  rss_kib=""
  vsz_kib=""
  elapsed=""
  threads=""
  process_state=""
  runtime_state="$(instance_runtime_state)"

  if pid="$(instance_pid_if_running)"; then
    running=1
    process_state="$(instance_process_state "${pid}" 2>/dev/null || true)"
    # shellcheck disable=SC2086
    read -r cpu_percent rss_kib vsz_kib threads elapsed <<<"$(ps -p "${pid}" -o %cpu= -o rss= -o vsz= -o nlwp= -o etime= 2>/dev/null || true)"
  fi
  collect_guest_runtime_metrics "${runtime_state}"

  cat <<EOF
INSTANCE_NAME=${instance_name}
RUNNING=${running}
RUNTIME_STATE=${runtime_state}
PID=${pid}
PROCESS_STATE=${process_state}
CPU_PERCENT=${cpu_percent}
RSS_KIB=${rss_kib}
VSZ_KIB=${vsz_kib}
THREADS=${threads}
ELAPSED=${elapsed}
GUEST_METRICS_AVAILABLE=${GUEST_METRICS_AVAILABLE}
GUEST_METRICS_STATUS=${GUEST_METRICS_STATUS}
GUEST_METRICS_SOURCE=${GUEST_METRICS_SOURCE}
NET_RX_BPS=${GUEST_METRICS_NET_RX_BPS}
NET_TX_BPS=${GUEST_METRICS_NET_TX_BPS}
GUEST_MEM_TOTAL_KIB=${GUEST_METRICS_MEM_TOTAL_KIB}
GUEST_MEM_AVAIL_KIB=${GUEST_METRICS_MEM_AVAIL_KIB}
GUEST_MEM_USED_KIB=${GUEST_METRICS_MEM_USED_KIB}
GUEST_PROCESS_COUNT=${GUEST_METRICS_PROCESS_COUNT}
EOF
}

print_instance_line() {
  local config_path="${1}"
  local name running pid marker runtime_state

  load_config "${config_path}"
  ensure_runtime_dirs
  name="$(instance_display_name "${config_path}")"
  runtime_state="$(instance_runtime_state)"
  running="${runtime_state}"
  pid="-"
  marker=" "

  if pid="$(instance_pid_if_running)"; then
    marker="*"
  elif [[ -f "${PID_FILE_ABS}" ]]; then
    pid="stale"
  fi

  printf '%s %-16s %-8s os=%-8s adb=%-5s vnc=%-5s disk=%s\n' \
    "${marker}" "${name}" "${running}" "${GUEST_OS_FAMILY:-android}" "${ADB_HOST_PORT}" "$((5900 + VNC_DISPLAY))" "${DISK_IMAGE_ABS}"
}

list_instances() {
  echo "实例列表:"
  while IFS= read -r config_path; do
    [[ -z "${config_path}" ]] && continue
    print_instance_line "${config_path}"
  done < <(list_config_files)
}

show_instance_details() {
  local instance_name="${1:-default}"
  local config_path running pid can_manage can_delete disk_present runtime_state process_state
  local configured_cpu configured_memory effective_cpu effective_memory

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs
  configured_cpu="${CPU_CORES}"
  configured_memory="${MEMORY_MIB}"
  RESOURCE_POLICY_ENFORCE=0
  apply_runtime_resource_policy
  effective_cpu="${CPU_CORES}"
  effective_memory="${MEMORY_MIB}"
  CPU_CORES="${configured_cpu}"
  MEMORY_MIB="${configured_memory}"

  running=0
  pid=""
  disk_present=0
  runtime_state="$(instance_runtime_state)"
  process_state=""
  if [[ -f "${DISK_IMAGE_ABS}" ]]; then
    disk_present=1
  fi
  if pid="$(instance_pid_if_running)"; then
    running=1
    process_state="$(instance_process_state "${pid}" 2>/dev/null || true)"
  fi

  if is_default_instance "${instance_name}"; then
    can_manage=0
    can_delete=1
  else
    can_manage=1
    can_delete=1
  fi

  cat <<EOF
INSTANCE_NAME=${instance_name}
CONFIG_PATH=${config_path}
GUEST_OS_FAMILY=${GUEST_OS_FAMILY}
GUEST_OS_VARIANT=${GUEST_OS_VARIANT}
VM_NAME=${VM_NAME}
VM_BASE_DIR=${VM_BASE_DIR}
VM_DIR=${VM_DIR_ABS}
INSTALL_ISO_PATH=${INSTALL_ISO_PATH:-${ANDROID_ISO_PATH}}
INSTALL_ISO=${INSTALL_ISO_ABS}
INSTALL_MEDIA_PATH=${INSTALL_MEDIA_PATH}
INSTALL_MEDIA=${INSTALL_MEDIA_ABS}
INSTALL_MEDIA_TYPE=${INSTALL_MEDIA_TYPE}
INSTALL_MEDIA_KIND=${INSTALL_MEDIA_KIND}
INSTALL_MEDIA_FORMAT=${INSTALL_MEDIA_FORMAT}
ANDROID_ISO_PATH=${ANDROID_ISO_PATH}
ANDROID_ISO=${ANDROID_ISO_ABS}
DISK_IMAGE=${DISK_IMAGE_ABS}
DISK_IMAGE_FORMAT=${DISK_IMAGE_FORMAT}
CPU_CORES=${CPU_CORES}
MEMORY_MIB=${MEMORY_MIB}
REQUESTED_CPU_CORES=${REQUESTED_CPU_CORES:-${CPU_CORES}}
REQUESTED_MEMORY_MIB=${REQUESTED_MEMORY_MIB:-${MEMORY_MIB}}
EFFECTIVE_CPU_CORES=${effective_cpu}
EFFECTIVE_MEMORY_MIB=${effective_memory}
DISK_SIZE_GIB=${DISK_SIZE_GIB}
DISPLAY_MODE=${DISPLAY_MODE}
DISPLAY_GL=${DISPLAY_GL}
DISPLAY_WIDTH=${DISPLAY_WIDTH}
DISPLAY_HEIGHT=${DISPLAY_HEIGHT}
VNC_DISPLAY=${VNC_DISPLAY}
VNC_PORT=$((5900 + VNC_DISPLAY))
VNC_WS_PORT=${VNC_WS_PORT}
VNC_QUALITY=${VNC_QUALITY}
VNC_COMPRESSION=${VNC_COMPRESSION}
ADB_FORWARD_ENABLED=${ADB_FORWARD_ENABLED}
ADB_HOST_PORT=${ADB_HOST_PORT}
ADB_GUEST_PORT=${ADB_GUEST_PORT}
HOST_FORWARD_TCP=${HOST_FORWARD_TCP}
GPU_DEVICE=${GPU_DEVICE}
NET_DEVICE=${NET_DEVICE}
QEMU_BIN=${QEMU_BIN}
ACCEL_MODE=${ACCEL_MODE}
VIRTUAL_HW_PROFILE=${VIRTUAL_HW_PROFILE}
BOOT_FIRMWARE=${BOOT_FIRMWARE}
WINDOWS_VIRTIO_ISO=${WINDOWS_VIRTIO_ISO_ABS}
DISK_INTERFACE=${DISK_INTERFACE}
RESOURCE_POLICY_MODE=${RESOURCE_POLICY_MODE}
RESOURCE_RESERVED_CPU_CORES=${RESOURCE_RESERVED_CPU_CORES}
RESOURCE_RESERVED_MEMORY_MIB=${RESOURCE_RESERVED_MEMORY_MIB}
RESOURCE_POLICY_ACTION=${RESOURCE_POLICY_ACTION}
RESOURCE_POLICY_SUMMARY=${RESOURCE_POLICY_SUMMARY}
HOST_TOTAL_CPU_CORES=${RESOURCE_HOST_TOTAL_CPU_CORES}
HOST_TOTAL_MEMORY_MIB=${RESOURCE_HOST_TOTAL_MEMORY_MIB}
RESOURCE_RESERVED_CPU_CORES_EFFECTIVE=${RESOURCE_RESERVED_CPU_CORES_EFFECTIVE}
RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE=${RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE}
RESOURCE_RUNNING_CPU_CORES=${RESOURCE_RUNNING_CPU_CORES}
RESOURCE_RUNNING_MEMORY_MIB=${RESOURCE_RUNNING_MEMORY_MIB}
RESOURCE_RUNNING_INSTANCE_COUNT=${RESOURCE_RUNNING_INSTANCE_COUNT}
RESOURCE_AVAILABLE_CPU_CORES=${RESOURCE_AVAILABLE_CPU_CORES}
RESOURCE_AVAILABLE_MEMORY_MIB=${RESOURCE_AVAILABLE_MEMORY_MIB}
RUNNING=${running}
RUNTIME_STATE=${runtime_state}
PID=${pid}
PROCESS_STATE=${process_state}
DISK_PRESENT=${disk_present}
SERIAL_LOG=${SERIAL_LOG_ABS}
LAUNCHER_LOG=${VM_DIR_ABS}/runtime/launcher.log
QMP_SOCKET=${QMP_SOCKET_ABS}
GUEST_AGENT_ENABLED=${GUEST_AGENT_ENABLED}
GUEST_AGENT_SOCKET=${GUEST_AGENT_SOCKET_ABS}
CAN_RENAME=${can_manage}
CAN_DELETE=${can_delete}
EOF
}

config_set() {
  local instance_name="${1:-default}"
  shift || true
  local config_path assignments=() pair key value

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"

  if [[ "$#" -eq 0 ]]; then
    echo "请至少传入一个 KEY=VALUE。" >&2
    exit 1
  fi

  for pair in "$@"; do
    if [[ "${pair}" != *=* ]]; then
      echo "无效赋值: ${pair}" >&2
      exit 1
    fi
    key="${pair%%=*}"
    value="${pair#*=}"
    validate_config_key "${key}"
    if [[ "${key}" == "ADB_HOST_PORT" ]] && value_used_by_other adb "${value}" "${instance_name}"; then
      echo "ADB_HOST_PORT 已被其他实例占用: ${value}" >&2
      exit 1
    fi
    if [[ "${key}" == "VNC_DISPLAY" ]] && value_used_by_other vnc "${value}" "${instance_name}"; then
      echo "VNC_DISPLAY 已被其他实例占用: ${value}" >&2
      exit 1
    fi
    assignments+=("${key}=${value}")
  done

  python_update_assignments "${config_path}" "${assignments[@]}"
  echo "配置已更新: ${instance_name}"
}

optimize_instance() {
  local instance_name="${1:-default}"
  local config_path old_cpu old_memory new_cpu new_memory runtime_state

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs

  old_cpu="${CPU_CORES}"
  old_memory="${MEMORY_MIB}"
  runtime_state="$(instance_runtime_state)"

  RESOURCE_POLICY_ENFORCE=0
  RESOURCE_POLICY_MODE="auto"
  apply_runtime_resource_policy
  new_cpu="${CPU_CORES}"
  new_memory="${MEMORY_MIB}"

  python_update_assignments "${config_path}" \
    "CPU_CORES=${new_cpu}" \
    "MEMORY_MIB=${new_memory}"

  echo "实例资源已优化: ${instance_name}"
  echo "配置文件: ${config_path}"
  echo "CPU_CORES: ${old_cpu} -> ${new_cpu}"
  echo "MEMORY_MIB: ${old_memory} -> ${new_memory}"
  echo "资源摘要: ${RESOURCE_POLICY_SUMMARY}"
  if [[ "${runtime_state}" == "running" || "${runtime_state}" == "suspended" ]]; then
    echo "提示: 实例当前处于 ${runtime_state} 状态，新资源将在下次重启后生效。"
  fi
}

optimize_many() {
  local status=0 instance_name output
  local -a instances=()

  mapfile -t instances < <(expand_instance_names "$@")
  if [[ "${#instances[@]}" -eq 0 ]]; then
    echo "没有可操作的实例。" >&2
    exit 1
  fi

  for instance_name in "${instances[@]}"; do
    [[ -z "${instance_name}" ]] && continue
    echo "===== ${instance_name} ====="
    if output="$(optimize_instance "${instance_name}" 2>&1)"; then
      printf '%s\n' "${output}"
    else
      status=1
      printf '%s\n' "${output}" >&2
    fi
    echo
  done

  return "${status}"
}

run_with_config() {
  local action="${1}"
  local instance_name="${2:-default}"
  local config_path runtime_state

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"

  case "${action}" in
    up|install|live)
      load_config "${config_path}"
      ensure_runtime_dirs
      runtime_state="$(instance_runtime_state)"
      case "${runtime_state}" in
        running)
          echo "实例已在运行: ${instance_name}"
          exit 0
          ;;
        suspended)
          echo "实例已挂起，请先执行 ./vm.sh resume ${instance_name}" >&2
          exit 1
          ;;
      esac
      ;;
  esac

  case "${action}" in
    up) exec "${ROOT_DIR}/scripts/run-auto.sh" "${config_path}" ;;
    install) exec "${ROOT_DIR}/scripts/run-installer.sh" "${config_path}" ;;
    live) exec "${ROOT_DIR}/scripts/run-live.sh" "${config_path}" ;;
    status) exec "${ROOT_DIR}/scripts/status.sh" "${config_path}" ;;
    adb) exec "${ROOT_DIR}/scripts/connect-adb.sh" "${config_path}" ;;
    *) echo "未知动作: ${action}" >&2; exit 1 ;;
  esac
}

run_bg() {
  local mode="${1:-up}"
  local instance_name="${2:-default}"
  local config_path launcher_log script_path runtime_state

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"
  ensure_runtime_dirs
  launcher_log="${VM_DIR_ABS}/runtime/launcher.log"
  runtime_state="$(instance_runtime_state)"

  case "${runtime_state}" in
    running)
      echo "实例已在运行: ${instance_name}"
      return 0
      ;;
    suspended)
      echo "实例已挂起，请先执行 ./vm.sh resume ${instance_name}" >&2
      return 1
      ;;
  esac

  case "${mode}" in
    up) script_path="${ROOT_DIR}/scripts/run-auto.sh" ;;
    install) script_path="${ROOT_DIR}/scripts/run-installer.sh" ;;
    live) script_path="${ROOT_DIR}/scripts/run-live.sh" ;;
    *) echo "未知后台启动模式: ${mode}" >&2; exit 1 ;;
  esac

  nohup "${script_path}" "${config_path}" >"${launcher_log}" 2>&1 &
  sleep 1

  echo "已后台启动实例: ${instance_name} (${mode})"
  echo "日志: ${launcher_log}"
  if pid="$(instance_pid_if_running)"; then
    echo "QEMU PID: ${pid}"
  fi
}

run_bg_many() {
  local mode="${1:-up}"
  shift || true
  local status=0 instance_name output config_path runtime_state mode_label
  local base_running_cpu=0 base_running_memory=0 base_running_count=0
  local sim_running_cpu=0 sim_running_memory=0 sim_running_count=0
  local requested_cpu_total=0 requested_memory_total=0
  local effective_cpu_total=0 effective_memory_total=0
  local configured_cpu configured_memory
  local -a instances=() launchable_instances=() launch_running_cpu=() launch_running_memory=() launch_running_count=()
  local -a auto_adjust_lines=() warn_lines=() blocked_lines=() skipped_running=() skipped_suspended=()

  mapfile -t instances < <(expand_instance_names "$@")
  if [[ "${#instances[@]}" -eq 0 ]]; then
    echo "没有可操作的实例。" >&2
    exit 1
  fi

  case "${mode}" in
    up) mode_label="批量启动" ;;
    install) mode_label="批量安装启动" ;;
    live) mode_label="批量 Live 启动" ;;
    *) mode_label="批量启动" ;;
  esac

  read -r base_running_cpu base_running_memory base_running_count \
    <<<"$(collect_running_vm_resource_totals)"
  base_running_cpu="$(positive_int_or_default "${base_running_cpu}" 0)"
  base_running_memory="$(positive_int_or_default "${base_running_memory}" 0)"
  base_running_count="$(positive_int_or_default "${base_running_count}" 0)"
  sim_running_cpu="${base_running_cpu}"
  sim_running_memory="${base_running_memory}"
  sim_running_count="${base_running_count}"

  for instance_name in "${instances[@]}"; do
    [[ -z "${instance_name}" ]] && continue
    config_path="$(instance_config_path "${instance_name}")"
    require_config_exists "${config_path}"
    load_config "${config_path}"
    ensure_runtime_dirs
    runtime_state="$(instance_runtime_state)"

    case "${runtime_state}" in
      running)
        skipped_running+=("${instance_name}")
        continue
        ;;
      suspended)
        skipped_suspended+=("${instance_name}")
        continue
        ;;
    esac

    configured_cpu="${CPU_CORES}"
    configured_memory="${MEMORY_MIB}"
    RESOURCE_POLICY_ENFORCE=0
    apply_runtime_resource_policy_for_totals "${sim_running_cpu}" "${sim_running_memory}" "${sim_running_count}"

    requested_cpu_total=$(( requested_cpu_total + $(positive_int_or_default "${REQUESTED_CPU_CORES}" 0) ))
    requested_memory_total=$(( requested_memory_total + $(positive_int_or_default "${REQUESTED_MEMORY_MIB}" 0) ))

    if [[ "${RESOURCE_POLICY_ACTION:-none}" == "strict-block" ]]; then
      status=1
      blocked_lines+=("${instance_name}|${REQUESTED_CPU_CORES}|${REQUESTED_MEMORY_MIB}|${RESOURCE_AVAILABLE_CPU_CORES}|${RESOURCE_AVAILABLE_MEMORY_MIB}")
      CPU_CORES="${configured_cpu}"
      MEMORY_MIB="${configured_memory}"
      continue
    fi

    launchable_instances+=("${instance_name}")
    launch_running_cpu+=("${sim_running_cpu}")
    launch_running_memory+=("${sim_running_memory}")
    launch_running_count+=("${sim_running_count}")
    effective_cpu_total=$(( effective_cpu_total + $(positive_int_or_default "${CPU_CORES}" 0) ))
    effective_memory_total=$(( effective_memory_total + $(positive_int_or_default "${MEMORY_MIB}" 0) ))

    if [[ "${RESOURCE_POLICY_ACTION:-none}" == "auto-adjust" ]]; then
      auto_adjust_lines+=("${instance_name}|${REQUESTED_CPU_CORES}|${REQUESTED_MEMORY_MIB}|${CPU_CORES}|${MEMORY_MIB}")
    elif [[ "${RESOURCE_POLICY_ACTION:-none}" == "warn" ]]; then
      warn_lines+=("${instance_name}|${REQUESTED_CPU_CORES}|${REQUESTED_MEMORY_MIB}|${RESOURCE_AVAILABLE_CPU_CORES}|${RESOURCE_AVAILABLE_MEMORY_MIB}|${RESOURCE_POLICY_MODE}")
    fi

    sim_running_cpu=$(( sim_running_cpu + $(positive_int_or_default "${CPU_CORES}" 0) ))
    sim_running_memory=$(( sim_running_memory + $(positive_int_or_default "${MEMORY_MIB}" 0) ))
    sim_running_count=$(( sim_running_count + 1 ))
    CPU_CORES="${configured_cpu}"
    MEMORY_MIB="${configured_memory}"
  done

  echo "[info] ${mode_label}资源预检：当前已运行 ${base_running_count} 个实例，占用 CPU=${base_running_cpu} / 内存=${base_running_memory} MiB"
  echo "[info] 本次请求 ${#instances[@]} 个实例，请求合计 CPU=${requested_cpu_total} / 内存=${requested_memory_total} MiB；预计实际启动 CPU=${effective_cpu_total} / 内存=${effective_memory_total} MiB"
  if [[ "${#skipped_running[@]}" -gt 0 ]]; then
    echo "[info] 已在运行，跳过: ${skipped_running[*]}"
  fi
  if [[ "${#skipped_suspended[@]}" -gt 0 ]]; then
    echo "[info] 已挂起，未自动恢复，跳过: ${skipped_suspended[*]}"
    echo "[info] 如需恢复，可单独执行: ./vm.sh resume <实例名>"
  fi
  if [[ "${#auto_adjust_lines[@]}" -gt 0 ]]; then
    echo "[warn] 以下实例会按较小资源启动："
    local line name req_cpu req_mem eff_cpu eff_mem
    for line in "${auto_adjust_lines[@]}"; do
      IFS='|' read -r name req_cpu req_mem eff_cpu eff_mem <<<"${line}"
      echo "  - ${name}: ${req_cpu} 核 / ${req_mem} MiB -> ${eff_cpu} 核 / ${eff_mem} MiB"
    done
  fi
  if [[ "${#warn_lines[@]}" -gt 0 ]]; then
    echo "[warn] 以下实例仅警告，不会自动下调："
    local warn_available_cpu warn_available_mem warn_mode
    for line in "${warn_lines[@]}"; do
      IFS='|' read -r name req_cpu req_mem warn_available_cpu warn_available_mem warn_mode <<<"${line}"
      echo "  - ${name}: 请求 ${req_cpu} 核 / ${req_mem} MiB，模式=${warn_mode}，可用预算 ${warn_available_cpu} 核 / ${warn_available_mem} MiB"
    done
  fi
  if [[ "${#blocked_lines[@]}" -gt 0 ]]; then
    echo "[warn] 以下实例会被 strict 策略拦截，已自动跳过："
    local available_cpu available_mem
    for line in "${blocked_lines[@]}"; do
      IFS='|' read -r name req_cpu req_mem available_cpu available_mem <<<"${line}"
      echo "  - ${name}: 请求 ${req_cpu} 核 / ${req_mem} MiB，可用预算仅剩 ${available_cpu} 核 / ${available_mem} MiB"
    done
  fi

  if [[ "${#launchable_instances[@]}" -eq 0 ]]; then
    echo "[info] 没有可启动的实例。"
    return "${status}"
  fi

  echo "[info] 若全部成功启动，预计批量启动后总占用为 ${sim_running_count} 个实例，CPU=${sim_running_cpu} / 内存=${sim_running_memory} MiB"
  echo

  for idx in "${!launchable_instances[@]}"; do
    instance_name="${launchable_instances[$idx]}"
    echo "===== ${instance_name} ====="
    if output="$(
      RESOURCE_RUNNING_CPU_OVERRIDE="${launch_running_cpu[$idx]}" \
      RESOURCE_RUNNING_MEMORY_MIB_OVERRIDE="${launch_running_memory[$idx]}" \
      RESOURCE_RUNNING_INSTANCE_COUNT_OVERRIDE="${launch_running_count[$idx]}" \
      run_bg "${mode}" "${instance_name}" 2>&1
    )"; then
      printf '%s\n' "${output}"
    else
      status=1
      printf '%s\n' "${output}" >&2
    fi
    echo
  done

  return "${status}"
}

stop_instance() {
  local instance_name="${1:-default}"
  local config_path pid

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"

  if ! pid="$(instance_pid_if_running)"; then
    rm -f "${PID_FILE_ABS}" "${QMP_SOCKET_ABS}"
    echo "实例未运行: ${instance_name}"
    exit 0
  fi

  kill "${pid}" 2>/dev/null || true

  for _ in 1 2 3 4 5; do
    if ! kill -0 "${pid}" 2>/dev/null; then
      break
    fi
    sleep 1
  done

  if kill -0 "${pid}" 2>/dev/null; then
    kill -9 "${pid}" 2>/dev/null || true
  fi

  rm -f "${PID_FILE_ABS}" "${QMP_SOCKET_ABS}"
  echo "实例已停止: ${instance_name}"
}

suspend_instance() {
  local instance_name="${1:-default}"
  local config_path pid runtime_state

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"

  runtime_state="$(instance_runtime_state)"
  case "${runtime_state}" in
    suspended)
      echo "实例已挂起: ${instance_name}"
      exit 0
      ;;
    running) ;;
    *)
      echo "实例未运行，无法挂起: ${instance_name}" >&2
      exit 1
      ;;
  esac

  if ! pid="$(instance_pid_if_running)"; then
    echo "实例未运行，无法挂起: ${instance_name}" >&2
    exit 1
  fi

  kill -STOP "${pid}" 2>/dev/null || true

  for _ in 1 2 3 4 5; do
    if [[ "$(instance_runtime_state)" == "suspended" ]]; then
      break
    fi
    sleep 0.2
  done

  if [[ "$(instance_runtime_state)" != "suspended" ]]; then
    echo "挂起实例失败: ${instance_name}" >&2
    exit 1
  fi

  echo "实例已挂起: ${instance_name}"
}

resume_instance() {
  local instance_name="${1:-default}"
  local config_path pid runtime_state

  config_path="$(instance_config_path "${instance_name}")"
  require_config_exists "${config_path}"
  load_config "${config_path}"

  runtime_state="$(instance_runtime_state)"
  case "${runtime_state}" in
    running)
      echo "实例已在运行: ${instance_name}"
      exit 0
      ;;
    suspended) ;;
    *)
      echo "实例未挂起，无法恢复: ${instance_name}" >&2
      exit 1
      ;;
  esac

  if ! pid="$(instance_pid_if_running)"; then
    echo "实例未挂起，无法恢复: ${instance_name}" >&2
    exit 1
  fi

  kill -CONT "${pid}" 2>/dev/null || true

  for _ in 1 2 3 4 5; do
    if [[ "$(instance_runtime_state)" == "running" ]]; then
      break
    fi
    sleep 0.2
  done

  if [[ "$(instance_runtime_state)" != "running" ]]; then
    echo "恢复实例失败: ${instance_name}" >&2
    exit 1
  fi

  echo "实例已恢复: ${instance_name}"
}

stop_many() {
  local status=0 instance_name output
  local -a instances=()

  mapfile -t instances < <(expand_instance_names "$@")
  if [[ "${#instances[@]}" -eq 0 ]]; then
    echo "没有可操作的实例。" >&2
    exit 1
  fi

  for instance_name in "${instances[@]}"; do
    [[ -z "${instance_name}" ]] && continue
    echo "===== ${instance_name} ====="
    if output="$(stop_instance "${instance_name}" 2>&1)"; then
      printf '%s\n' "${output}"
    else
      status=1
      printf '%s\n' "${output}" >&2
    fi
    echo
  done

  return "${status}"
}

status_all() {
  while IFS= read -r config_path; do
    [[ -z "${config_path}" ]] && continue
    echo "----- $(instance_display_name "${config_path}") -----"
    "${ROOT_DIR}/scripts/status.sh" "${config_path}"
    echo
  done < <(list_config_files)
}

cmd="${1:-help}"
case "${cmd}" in
  list)
    list_instances
    ;;
  create)
    create_instance "${2:-}" "${@:3}"
    ;;
  create-wizard)
    if [[ "$#" -lt 4 ]]; then
      echo "用法: ./vm.sh create-wizard <实例名> <iso|media|import|template|clone> <来源名|-> [KEY=VALUE...]" >&2
      exit 1
    fi
    create_instance_from_wizard "${2}" "${3}" "${4}" "${@:5}"
    ;;
  import-disk)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh import-disk <新实例名> <磁盘镜像路径> [KEY=VALUE...]" >&2
      exit 1
    fi
    import_disk_as_instance "${2}" "${3}" "${@:4}"
    ;;
  import-package)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh import-package <新实例名> <实例包路径> [KEY=VALUE...]" >&2
      exit 1
    fi
    import_instance_package "${2}" "${3}" "${@:4}"
    ;;
  clone)
    clone_instance "${2:-}" "${3:-default}"
    ;;
  rename)
    rename_instance "${2:-}" "${3:-}"
    ;;
  rename-many)
    if [[ "$#" -lt 2 ]]; then
      echo "用法: ./vm.sh rename-many <旧1=新1> [旧2=新2...]" >&2
      exit 1
    fi
    rename_many "${@:2}"
    ;;
  delete)
    delete_instance "${2:-}"
    ;;
  delete-force)
    delete_instance_force "${2:-}"
    ;;
  backup)
    backup_instance "${2:-default}" "${3:-}"
    ;;
  backups)
    list_backups "${2:-default}"
    ;;
  snapshot)
    snapshot_instance "${2:-default}" "${3:-}"
    ;;
  snapshots)
    list_snapshots "${2:-default}"
    ;;
  template)
    create_template "${2:-default}" "${3:-}"
    ;;
  templates)
    list_templates
    ;;
  export|package)
    export_instance_package "${2:-default}" "${@:3}"
    ;;
  exports)
    list_exports
    ;;
  restore)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh restore <实例名> <备份名>" >&2
      exit 1
    fi
    restore_backup "${2:-default}" "${3}"
    ;;
  restore-snapshot)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh restore-snapshot <实例名> <快照名>" >&2
      exit 1
    fi
    restore_snapshot "${2:-default}" "${3}"
    ;;
  details)
    show_instance_details "${2:-default}"
    ;;
  config-set)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh config-set <实例名> KEY=VALUE [KEY=VALUE...]" >&2
      exit 1
    fi
    config_set "${2:-default}" "${@:3}"
    ;;
  optimize)
    optimize_instance "${2:-default}"
    ;;
  up|start)
    run_with_config up "${2:-default}"
    ;;
  up-bg|start-bg)
    run_bg up "${2:-default}"
    ;;
  up-many|start-many)
    if [[ "$#" -lt 2 ]]; then
      echo "用法: ./vm.sh up-many <实例名1> [实例名2...|all]" >&2
      exit 1
    fi
    run_bg_many up "${@:2}"
    ;;
  install)
    run_with_config install "${2:-default}"
    ;;
  install-bg)
    run_bg install "${2:-default}"
    ;;
  live)
    run_with_config live "${2:-default}"
    ;;
  live-bg)
    run_bg live "${2:-default}"
    ;;
  status)
    if [[ "${2:-default}" == "all" ]]; then
      status_all
    else
      run_with_config status "${2:-default}"
    fi
    ;;
  metrics)
    show_instance_metrics "${2:-default}"
    ;;
  suspend)
    suspend_instance "${2:-default}"
    ;;
  resume)
    resume_instance "${2:-default}"
    ;;
  stop)
    stop_instance "${2:-default}"
    ;;
  stop-many)
    if [[ "$#" -lt 2 ]]; then
      echo "用法: ./vm.sh stop-many <实例名1> [实例名2...|all]" >&2
      exit 1
    fi
    stop_many "${@:2}"
    ;;
  adb)
    run_with_config adb "${2:-default}"
    ;;
  install-apk)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh install-apk <实例名> <APK路径>" >&2
      exit 1
    fi
    install_apk "${2:-default}" "${3}"
    ;;
  install-apks)
    if [[ "$#" -lt 4 ]]; then
      echo "用法: ./vm.sh install-apks <实例名> <APK路径1> [APK路径2...]" >&2
      exit 1
    fi
    install_apk_files "${2:-default}" "${@:3}"
    ;;
  delete-backup)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh delete-backup <实例名> <备份名>" >&2
      exit 1
    fi
    delete_backup "${2:-default}" "${3}"
    ;;
  delete-snapshot)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh delete-snapshot <实例名> <快照名>" >&2
      exit 1
    fi
    delete_snapshot "${2:-default}" "${3}"
    ;;
  delete-template)
    if [[ "$#" -lt 2 ]]; then
      echo "用法: ./vm.sh delete-template <模板名>" >&2
      exit 1
    fi
    delete_template "${2}"
    ;;
  create-from-template)
    if [[ "$#" -lt 3 ]]; then
      echo "用法: ./vm.sh create-from-template <新实例名> <模板名>" >&2
      exit 1
    fi
    create_instance_from_template "${2}" "${3}"
    ;;
  create-many-from-template)
    if [[ "$#" -lt 4 ]]; then
      echo "用法: ./vm.sh create-many-from-template <模板名> <实例名1> [实例名2...]" >&2
      exit 1
    fi
    create_many_from_template "${2}" "${@:3}"
    ;;
  optimize-many)
    if [[ "$#" -lt 2 ]]; then
      echo "用法: ./vm.sh optimize-many <实例名1> [实例名2...|all]" >&2
      exit 1
    fi
    optimize_many "${@:2}"
    ;;
  help|-h|--help)
    usage "${2:-general}"
    ;;
  *)
    usage
    exit 1
    ;;
esac

#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
BASE_CONFIG="${REPO_ROOT}/configs/android-x86.env"
DEFAULT_CONFIG="${REPO_ROOT}/configs/default.env"
INSTANCES_DIR="${REPO_ROOT}/configs/instances"

first_existing_file() {
  local candidate
  for candidate in "$@"; do
    [[ -n "${candidate}" && -f "${candidate}" ]] && {
      printf '%s\n' "${candidate}"
      return 0
    }
  done
  return 1
}

detect_ovmf_code() {
  first_existing_file \
    "/usr/share/OVMF/OVMF_CODE.fd" \
    "/usr/share/edk2/ovmf/OVMF_CODE.fd" \
    "/usr/share/edk2/x64/OVMF_CODE.fd" \
    "/usr/share/ovmf/x64/OVMF_CODE.fd" || true
}

detect_ovmf_vars() {
  first_existing_file \
    "/usr/share/OVMF/OVMF_VARS.fd" \
    "/usr/share/edk2/ovmf/OVMF_VARS.fd" \
    "/usr/share/edk2/x64/OVMF_VARS.fd" \
    "/usr/share/ovmf/x64/OVMF_VARS.fd" || true
}

detect_windows_virtio_iso() {
  local candidate
  for candidate in \
    "${REPO_ROOT}/iso/virtio-win.iso" \
    "${REPO_ROOT}/iso/virtio-win/virtio-win.iso"; do
    [[ -f "${candidate}" ]] && {
      printf '%s\n' "${candidate}"
      return 0
    }
  done

  for candidate in "${REPO_ROOT}"/iso/virtio-win-*.iso "${REPO_ROOT}"/iso/virtio-win*.iso; do
    [[ -f "${candidate}" ]] && {
      printf '%s\n' "${candidate}"
      return 0
    }
  done
  return 1
}

resolve_repo_path() {
  local input_path="${1:-}"
  if [[ -z "${input_path}" ]]; then
    printf '%s\n' ""
  elif [[ "${input_path}" = /* ]]; then
    printf '%s\n' "${input_path}"
  else
    printf '%s\n' "${REPO_ROOT}/${input_path}"
  fi
}

detect_image_file_format() {
  local image_path="${1:-}"
  local fmt=""

  if [[ -f "${image_path}" ]] && command -v qemu-img >/dev/null 2>&1; then
    fmt="$(qemu-img info --output=json "${image_path}" 2>/dev/null \
      | sed -n 's/.*"format"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' | head -n1)"
  fi

  if [[ -n "${fmt}" ]]; then
    printf '%s\n' "${fmt}"
    return 0
  fi

  case "${image_path,,}" in
    *.qcow2|*.qcow) printf '%s\n' "qcow2" ;;
    *.vmdk) printf '%s\n' "vmdk" ;;
    *.vdi) printf '%s\n' "vdi" ;;
    *.vhd|*.vhdx) printf '%s\n' "vpc" ;;
    *) printf '%s\n' "raw" ;;
  esac
}

detect_install_media_kind() {
  local media_path="${1:-}"
  local configured_type="${2:-auto}"
  local lowered_type="${configured_type,,}"

  if [[ -z "${media_path}" ]]; then
    printf '%s\n' ""
    return 0
  fi

  case "${lowered_type}" in
    cdrom|disk)
      printf '%s\n' "${lowered_type}"
      return 0
      ;;
    ""|auto) ;;
    *)
      echo "不支持的 INSTALL_MEDIA_TYPE: ${configured_type}" >&2
      exit 1
      ;;
  esac

  case "${media_path,,}" in
    *.iso|*.cdr|*.dmg)
      printf '%s\n' "cdrom"
      ;;
    *.img|*.raw|*.qcow2|*.qcow|*.vmdk|*.vdi|*.vhd|*.vhdx)
      printf '%s\n' "disk"
      ;;
    *)
      if [[ -f "${media_path}" ]] && command -v qemu-img >/dev/null 2>&1 && qemu-img info "${media_path}" >/dev/null 2>&1; then
        printf '%s\n' "disk"
      else
        printf '%s\n' "cdrom"
      fi
      ;;
  esac
}

install_media_disabled_requested() {
  local raw_value="${1:-}"
  local lowered="${raw_value,,}"
  [[ "${lowered}" == "-" || "${lowered}" == "none" || "${lowered}" == "off" || "${lowered}" == "disabled" ]]
}

detect_image_virtual_size_bytes() {
  local image_path="${1:-}"
  local size_bytes=""

  if [[ -f "${image_path}" ]] && command -v qemu-img >/dev/null 2>&1; then
    size_bytes="$(qemu-img info --output=json "${image_path}" 2>/dev/null \
      | sed -n 's/.*"virtual-size"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' | head -n1)"
  fi

  if [[ -z "${size_bytes}" && -f "${image_path}" ]]; then
    size_bytes="$(stat -c '%s' "${image_path}" 2>/dev/null || true)"
  fi

  printf '%s\n' "${size_bytes:-0}"
}

resolve_virtual_hw_profile() {
  VIRTUAL_HW_PROFILE="${VIRTUAL_HW_PROFILE:-pc-q35-bios}"
  MACHINE_TYPE="${MACHINE_TYPE:-}"
  BOOT_FIRMWARE="${BOOT_FIRMWARE:-}"
  FIRMWARE_CODE_PATH="${FIRMWARE_CODE_PATH:-}"
  FIRMWARE_VARS_TEMPLATE_PATH="${FIRMWARE_VARS_TEMPLATE_PATH:-}"

  case "${VIRTUAL_HW_PROFILE}" in
    pc-q35-bios)
      QEMU_BIN="${QEMU_BIN:-qemu-system-x86_64}"
      MACHINE_TYPE="q35"
      BOOT_FIRMWARE="bios"
      ;;
    pc-q35-uefi)
      QEMU_BIN="${QEMU_BIN:-qemu-system-x86_64}"
      MACHINE_TYPE="q35"
      BOOT_FIRMWARE="uefi"
      ;;
    pc-i440fx-bios)
      QEMU_BIN="${QEMU_BIN:-qemu-system-x86_64}"
      MACHINE_TYPE="pc"
      BOOT_FIRMWARE="bios"
      ;;
    pc-i440fx-uefi)
      QEMU_BIN="${QEMU_BIN:-qemu-system-x86_64}"
      MACHINE_TYPE="pc"
      BOOT_FIRMWARE="uefi"
      ;;
    *)
      echo "不支持的虚拟硬件配置: ${VIRTUAL_HW_PROFILE}" >&2
      exit 1
      ;;
  esac

  if [[ "${BOOT_FIRMWARE}" == "uefi" ]]; then
    FIRMWARE_CODE_PATH="${FIRMWARE_CODE_PATH:-$(detect_ovmf_code)}"
    FIRMWARE_VARS_TEMPLATE_PATH="${FIRMWARE_VARS_TEMPLATE_PATH:-$(detect_ovmf_vars)}"
  fi
}

load_config() {
  local config_arg="${1:-}"
  local config_path
  if [[ -n "${config_arg}" ]]; then
    if [[ "${config_arg}" = /* ]]; then
      config_path="${config_arg}"
    else
      config_path="${REPO_ROOT}/${config_arg}"
    fi
  else
    config_path="${DEFAULT_CONFIG}"
  fi

  if [[ ! -f "${config_path}" ]]; then
    echo "配置文件不存在: ${config_path}" >&2
    exit 1
  fi

  # shellcheck disable=SC1090
  source "${config_path}"
  LOADED_CONFIG_PATH="${config_path}"

  GUEST_OS_FAMILY="${GUEST_OS_FAMILY:-android}"
  GUEST_OS_VARIANT="${GUEST_OS_VARIANT:-android-x86_64}"
  local requested_install_media_path requested_install_iso_path
  requested_install_media_path="${INSTALL_MEDIA_PATH-}"
  requested_install_iso_path="${INSTALL_ISO_PATH-}"
  if install_media_disabled_requested "${requested_install_media_path}" || install_media_disabled_requested "${requested_install_iso_path}"; then
    INSTALL_MEDIA_PATH=""
  else
    INSTALL_MEDIA_PATH="${INSTALL_MEDIA_PATH:-${INSTALL_ISO_PATH:-${ANDROID_ISO_PATH:-}}}"
  fi
  INSTALL_MEDIA_URL="${INSTALL_MEDIA_URL:-${INSTALL_ISO_URL:-${ANDROID_ISO_URL:-}}}"
  INSTALL_MEDIA_SHA1="${INSTALL_MEDIA_SHA1:-${INSTALL_ISO_SHA1:-${ANDROID_ISO_SHA1:-}}}"
  INSTALL_MEDIA_TYPE="${INSTALL_MEDIA_TYPE:-auto}"
  INSTALL_MEDIA_READONLY="${INSTALL_MEDIA_READONLY:-1}"
  INSTALL_MEDIA_ABS="$(resolve_repo_path "${INSTALL_MEDIA_PATH}")"
  INSTALL_MEDIA_KIND="$(detect_install_media_kind "${INSTALL_MEDIA_ABS}" "${INSTALL_MEDIA_TYPE}")"
  INSTALL_MEDIA_FORMAT=""
  if [[ "${INSTALL_MEDIA_KIND}" == "disk" && -n "${INSTALL_MEDIA_ABS}" ]]; then
    INSTALL_MEDIA_FORMAT="$(detect_image_file_format "${INSTALL_MEDIA_ABS}")"
  fi

  INSTALL_ISO_PATH="${INSTALL_ISO_PATH:-${INSTALL_MEDIA_PATH}}"
  INSTALL_ISO_URL="${INSTALL_ISO_URL:-${INSTALL_MEDIA_URL}}"
  INSTALL_ISO_SHA1="${INSTALL_ISO_SHA1:-${INSTALL_MEDIA_SHA1}}"
  INSTALL_ISO_ABS="${INSTALL_MEDIA_ABS}"
  ANDROID_ISO_PATH="${ANDROID_ISO_PATH:-${INSTALL_ISO_PATH}}"
  ANDROID_ISO_ABS="$(resolve_repo_path "${ANDROID_ISO_PATH}")"
  VM_DIR_ABS="${REPO_ROOT}/${VM_BASE_DIR}"
  DISK_IMAGE_ABS="${VM_DIR_ABS}/${DISK_IMAGE_REL}"
  SERIAL_LOG_ABS="${VM_DIR_ABS}/${SERIAL_LOG_REL:-runtime/serial.log}"
  QMP_SOCKET_ABS="${VM_DIR_ABS}/${QMP_SOCKET_REL:-runtime/qmp.sock}"
  GUEST_AGENT_SOCKET_ABS="${VM_DIR_ABS}/${GUEST_AGENT_SOCKET_REL:-runtime/qga.sock}"
  PID_FILE_ABS="${VM_DIR_ABS}/${PID_FILE_REL:-runtime/qemu.pid}"
  LAST_LAUNCH_SCRIPT_ABS="${VM_DIR_ABS}/${LAST_LAUNCH_SCRIPT_REL:-runtime/launch-last.sh}"
  GUEST_METRICS_CACHE_ABS="${VM_DIR_ABS}/${GUEST_METRICS_CACHE_REL:-runtime/guest-metrics.env}"
  INSTANCE_META_ABS="${VM_DIR_ABS}/${INSTANCE_META_REL:-instance.env}"
  UEFI_VARS_ABS="${VM_DIR_ABS}/${UEFI_VARS_REL:-runtime/OVMF_VARS.fd}"

  ADB_FORWARD_ENABLED="${ADB_FORWARD_ENABLED:-1}"
  ADB_HOST_PORT="${ADB_HOST_PORT:-5555}"
  ADB_GUEST_PORT="${ADB_GUEST_PORT:-5555}"
  HOST_FORWARD_TCP="${HOST_FORWARD_TCP:-}"
  DISPLAY_GL="${DISPLAY_GL:-0}"
  DISPLAY_WIDTH="${DISPLAY_WIDTH:-1280}"
  DISPLAY_HEIGHT="${DISPLAY_HEIGHT:-800}"
  VNC_QUALITY="${VNC_QUALITY:-6}"
  VNC_COMPRESSION="${VNC_COMPRESSION:-5}"
  AND_VM_NO_POPUP="${AND_VM_NO_POPUP:-0}"
  VNC_WS_PORT="${VNC_WS_PORT:-$((6100 + VNC_DISPLAY))}"
  QMP_ENABLED="${QMP_ENABLED:-0}"
  GUEST_AGENT_ENABLED="${GUEST_AGENT_ENABLED:-}"
  if [[ -z "${GUEST_AGENT_ENABLED}" ]]; then
    case "${GUEST_OS_FAMILY}" in
      linux|windows) GUEST_AGENT_ENABLED=1 ;;
      *) GUEST_AGENT_ENABLED=0 ;;
    esac
  fi
  ACCEL_MODE="${ACCEL_MODE:-auto}"
  DISK_IMAGE_FORMAT="${DISK_IMAGE_FORMAT:-}"
  RESOURCE_POLICY_MODE="${RESOURCE_POLICY_MODE:-auto}"
  RESOURCE_RESERVED_CPU_CORES="${RESOURCE_RESERVED_CPU_CORES:-}"
  RESOURCE_RESERVED_MEMORY_MIB="${RESOURCE_RESERVED_MEMORY_MIB:-}"
  VIRTUAL_HW_PROFILE="${VIRTUAL_HW_PROFILE:-pc-q35-bios}"
  QEMU_BIN="${QEMU_BIN:-qemu-system-x86_64}"
  resolve_virtual_hw_profile
  DISK_INTERFACE="${DISK_INTERFACE:-}"
  if [[ -z "${DISK_INTERFACE}" ]]; then
    case "${GUEST_OS_FAMILY}" in
      windows) DISK_INTERFACE="ide" ;;
      *) DISK_INTERFACE="virtio" ;;
    esac
  fi

  WINDOWS_VIRTIO_ISO_PATH="${WINDOWS_VIRTIO_ISO_PATH:-}"
  if [[ -n "${WINDOWS_VIRTIO_ISO_PATH}" && "${WINDOWS_VIRTIO_ISO_PATH}" = /* ]]; then
    WINDOWS_VIRTIO_ISO_ABS="${WINDOWS_VIRTIO_ISO_PATH}"
  elif [[ -n "${WINDOWS_VIRTIO_ISO_PATH}" ]]; then
    WINDOWS_VIRTIO_ISO_ABS="${REPO_ROOT}/${WINDOWS_VIRTIO_ISO_PATH}"
  elif [[ "${GUEST_OS_FAMILY}" == "windows" ]]; then
    WINDOWS_VIRTIO_ISO_ABS="$(detect_windows_virtio_iso || true)"
  else
    WINDOWS_VIRTIO_ISO_ABS=""
  fi
}

build_vnc_display_arg() {
  printf '127.0.0.1:%s,websocket=%s' "${VNC_DISPLAY}" "${VNC_WS_PORT}"
}

ensure_runtime_dirs() {
  mkdir -p "${REPO_ROOT}/iso" \
           "${VM_DIR_ABS}/disks" \
           "${VM_DIR_ABS}/runtime"
}

prepare_uefi_vars_file() {
  if [[ "${BOOT_FIRMWARE:-bios}" != "uefi" ]]; then
    return 0
  fi
  if [[ -z "${FIRMWARE_CODE_PATH:-}" || ! -f "${FIRMWARE_CODE_PATH}" ]]; then
    echo "缺少 UEFI 固件代码文件(OVMF_CODE): ${FIRMWARE_CODE_PATH:-未找到}" >&2
    exit 1
  fi
  if [[ -z "${FIRMWARE_VARS_TEMPLATE_PATH:-}" || ! -f "${FIRMWARE_VARS_TEMPLATE_PATH}" ]]; then
    echo "缺少 UEFI 固件变量模板(OVMF_VARS): ${FIRMWARE_VARS_TEMPLATE_PATH:-未找到}" >&2
    exit 1
  fi
  if [[ ! -f "${UEFI_VARS_ABS}" ]]; then
    mkdir -p "$(dirname "${UEFI_VARS_ABS}")"
    cp "${FIRMWARE_VARS_TEMPLATE_PATH}" "${UEFI_VARS_ABS}"
  fi
}

have_cmd() {
  command -v "$1" >/dev/null 2>&1
}

int_or_default() {
  local value="${1:-}"
  local fallback="${2:-0}"
  if [[ "${value}" =~ ^-?[0-9]+$ ]]; then
    printf '%s\n' "$((10#${value}))"
  else
    printf '%s\n' "${fallback}"
  fi
}

positive_int_or_default() {
  local value="${1:-}"
  local fallback="${2:-0}"
  local parsed
  parsed="$(int_or_default "${value}" "${fallback}")"
  if (( parsed > 0 )); then
    printf '%s\n' "${parsed}"
  else
    printf '%s\n' "${fallback}"
  fi
}

max_int() {
  local a="${1:-0}"
  local b="${2:-0}"
  if (( a >= b )); then
    printf '%s\n' "${a}"
  else
    printf '%s\n' "${b}"
  fi
}

min_int() {
  local a="${1:-0}"
  local b="${2:-0}"
  if (( a <= b )); then
    printf '%s\n' "${a}"
  else
    printf '%s\n' "${b}"
  fi
}

list_all_config_files() {
  if [[ -f "${DEFAULT_CONFIG}" ]]; then
    printf '%s\n' "${DEFAULT_CONFIG}"
  fi
  if [[ -d "${INSTANCES_DIR}" ]]; then
    find "${INSTANCES_DIR}" -maxdepth 1 -type f -name '*.env' | sort
  fi
}

instance_name_from_config_path() {
  local config_path="${1:-}"
  if [[ "${config_path}" == "${DEFAULT_CONFIG}" ]]; then
    printf '%s\n' "default"
  else
    basename "${config_path}" .env
  fi
}

detect_host_cpu_cores() {
  if have_cmd nproc; then
    nproc
    return 0
  fi
  if have_cmd getconf; then
    getconf _NPROCESSORS_ONLN
    return 0
  fi
  printf '%s\n' "1"
}

detect_host_memory_mib() {
  if [[ -r /proc/meminfo ]]; then
    awk '/^MemTotal:[[:space:]]+/ { printf "%d\n", int($2 / 1024); exit }' /proc/meminfo
    return 0
  fi
  printf '%s\n' "1024"
}

default_reserved_cpu_cores() {
  local total="${1:-1}"
  if (( total <= 2 )); then
    printf '%s\n' "1"
  elif (( total <= 6 )); then
    printf '%s\n' "1"
  elif (( total <= 12 )); then
    printf '%s\n' "2"
  else
    printf '%s\n' "$(( (total + 5) / 6 ))"
  fi
}

default_reserved_memory_mib() {
  local total="${1:-1024}"
  if (( total <= 4096 )); then
    printf '%s\n' "1024"
  elif (( total <= 8192 )); then
    printf '%s\n' "1536"
  elif (( total <= 16384 )); then
    printf '%s\n' "2048"
  else
    printf '%s\n' "$(( total / 5 ))"
  fi
}

guest_recommended_min_memory_mib() {
  case "${1:-android}" in
    windows) printf '%s\n' "2048" ;;
    linux) printf '%s\n' "1024" ;;
    *) printf '%s\n' "1024" ;;
  esac
}

guest_hard_min_memory_mib() {
  case "${1:-android}" in
    windows) printf '%s\n' "1024" ;;
    linux) printf '%s\n' "768" ;;
    *) printf '%s\n' "768" ;;
  esac
}

guest_default_cpu_cores() {
  case "${1:-android}" in
    windows) printf '%s\n' "4" ;;
    linux) printf '%s\n' "2" ;;
    *) printf '%s\n' "4" ;;
  esac
}

guest_default_memory_mib() {
  case "${1:-android}" in
    windows) printf '%s\n' "4096" ;;
    linux) printf '%s\n' "4096" ;;
    *) printf '%s\n' "4096" ;;
  esac
}

collect_running_vm_resource_totals() {
  local skip_config_path="${1:-}"
  local total_cpu=0 total_mem=0 running_count=0 config_path name cpu mem effective_cpu effective_mem

  while IFS= read -r config_path; do
    [[ -z "${config_path}" ]] && continue
    [[ "${config_path}" == "${skip_config_path}" ]] && continue
    if read -r cpu mem name < <(
      (
        load_config "${config_path}"
        if instance_pid_if_running >/dev/null 2>&1; then
          effective_cpu="${CPU_CORES}"
          effective_mem="${MEMORY_MIB}"
          if [[ -f "${INSTANCE_META_ABS}" ]]; then
            effective_cpu="$(awk -F= '/^EFFECTIVE_CPU_CORES=/{print $2; exit}' "${INSTANCE_META_ABS}" 2>/dev/null || true)"
            effective_mem="$(awk -F= '/^EFFECTIVE_MEMORY_MIB=/{print $2; exit}' "${INSTANCE_META_ABS}" 2>/dev/null || true)"
          fi
          printf '%s %s %s\n' "${effective_cpu:-${CPU_CORES}}" "${effective_mem:-${MEMORY_MIB}}" "${VM_NAME}"
        fi
      )
    ); then
      total_cpu=$(( total_cpu + $(positive_int_or_default "${cpu}" 0) ))
      total_mem=$(( total_mem + $(positive_int_or_default "${mem}" 0) ))
      running_count=$((running_count + 1))
    fi
  done < <(list_all_config_files)

  printf '%s %s %s\n' "${total_cpu}" "${total_mem}" "${running_count}"
}

apply_runtime_resource_policy_for_totals() {
  local running_cpu_cores="${1:-0}"
  local running_memory_mib="${2:-0}"
  local running_instance_count="${3:-0}"

  RESOURCE_POLICY_ACTION="none"
  RESOURCE_POLICY_SUMMARY=""
  RESOURCE_POLICY_ENFORCE="${RESOURCE_POLICY_ENFORCE:-0}"
  REQUESTED_CPU_CORES="$(positive_int_or_default "${CPU_CORES}" 1)"
  REQUESTED_MEMORY_MIB="$(positive_int_or_default "${MEMORY_MIB}" 1024)"

  RESOURCE_HOST_TOTAL_CPU_CORES="$(positive_int_or_default "$(detect_host_cpu_cores)" 1)"
  RESOURCE_HOST_TOTAL_MEMORY_MIB="$(positive_int_or_default "$(detect_host_memory_mib)" 1024)"
  RESOURCE_RESERVED_CPU_CORES_EFFECTIVE="$(positive_int_or_default "${RESOURCE_RESERVED_CPU_CORES}" "$(default_reserved_cpu_cores "${RESOURCE_HOST_TOTAL_CPU_CORES}")")"
  RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE="$(positive_int_or_default "${RESOURCE_RESERVED_MEMORY_MIB}" "$(default_reserved_memory_mib "${RESOURCE_HOST_TOTAL_MEMORY_MIB}")")"

  RESOURCE_SAFE_CPU_CORES="$(max_int 1 $(( RESOURCE_HOST_TOTAL_CPU_CORES - RESOURCE_RESERVED_CPU_CORES_EFFECTIVE )))"
  RESOURCE_SAFE_MEMORY_MIB="$(max_int 512 $(( RESOURCE_HOST_TOTAL_MEMORY_MIB - RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE )))"
  RESOURCE_RUNNING_CPU_CORES="$(positive_int_or_default "${running_cpu_cores}" 0)"
  RESOURCE_RUNNING_MEMORY_MIB="$(positive_int_or_default "${running_memory_mib}" 0)"
  RESOURCE_RUNNING_INSTANCE_COUNT="$(positive_int_or_default "${running_instance_count}" 0)"

  RESOURCE_AVAILABLE_CPU_CORES=$(( RESOURCE_SAFE_CPU_CORES - RESOURCE_RUNNING_CPU_CORES ))
  RESOURCE_AVAILABLE_MEMORY_MIB=$(( RESOURCE_SAFE_MEMORY_MIB - RESOURCE_RUNNING_MEMORY_MIB ))
  if (( RESOURCE_AVAILABLE_CPU_CORES < 1 )); then
    RESOURCE_AVAILABLE_CPU_CORES=1
  fi
  if (( RESOURCE_AVAILABLE_MEMORY_MIB < 256 )); then
    RESOURCE_AVAILABLE_MEMORY_MIB=256
  fi

  local recommended_min_memory hard_min_memory effective_cpu effective_memory
  local cpu_over=0 mem_over=0
  recommended_min_memory="$(guest_recommended_min_memory_mib "${GUEST_OS_FAMILY}")"
  hard_min_memory="$(guest_hard_min_memory_mib "${GUEST_OS_FAMILY}")"
  effective_cpu="${REQUESTED_CPU_CORES}"
  effective_memory="${REQUESTED_MEMORY_MIB}"

  if (( REQUESTED_CPU_CORES > RESOURCE_AVAILABLE_CPU_CORES )); then
    cpu_over=1
  fi
  if (( REQUESTED_MEMORY_MIB > RESOURCE_AVAILABLE_MEMORY_MIB )); then
    mem_over=1
  fi

  case "${RESOURCE_POLICY_MODE}" in
    off)
      ;;
    warn)
      if (( cpu_over || mem_over )); then
        RESOURCE_POLICY_ACTION="warn"
      fi
      ;;
    strict)
      if (( cpu_over || mem_over )); then
        RESOURCE_POLICY_ACTION="strict-block"
        if bool_enabled "${RESOURCE_POLICY_ENFORCE}"; then
          echo "资源策略阻止启动: 当前实例请求 ${REQUESTED_CPU_CORES} vCPU / ${REQUESTED_MEMORY_MIB} MiB，但安全可用预算仅剩 ${RESOURCE_AVAILABLE_CPU_CORES} vCPU / ${RESOURCE_AVAILABLE_MEMORY_MIB} MiB。" >&2
          echo "可调整实例配置，或设置 RESOURCE_POLICY_MODE=warn/auto 放宽策略。" >&2
          exit 1
        fi
      fi
      ;;
    auto|*)
      if (( cpu_over )); then
        effective_cpu="${RESOURCE_AVAILABLE_CPU_CORES}"
      fi
      if (( mem_over )); then
        effective_memory="${RESOURCE_AVAILABLE_MEMORY_MIB}"
      fi
      if (( effective_cpu < 1 )); then
        effective_cpu=1
      fi
      if (( effective_memory < hard_min_memory )); then
        effective_memory="${hard_min_memory}"
      fi
      if (( effective_cpu != REQUESTED_CPU_CORES || effective_memory != REQUESTED_MEMORY_MIB )); then
        RESOURCE_POLICY_ACTION="auto-adjust"
      fi
      ;;
  esac

  CPU_CORES="${effective_cpu}"
  MEMORY_MIB="${effective_memory}"

  RESOURCE_POLICY_SUMMARY="mode=${RESOURCE_POLICY_MODE};requested=${REQUESTED_CPU_CORES}C/${REQUESTED_MEMORY_MIB}M;effective=${CPU_CORES}C/${MEMORY_MIB}M;host=${RESOURCE_HOST_TOTAL_CPU_CORES}C/${RESOURCE_HOST_TOTAL_MEMORY_MIB}M;reserve=${RESOURCE_RESERVED_CPU_CORES_EFFECTIVE}C/${RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE}M;running=${RESOURCE_RUNNING_CPU_CORES}C/${RESOURCE_RUNNING_MEMORY_MIB}M;available=${RESOURCE_AVAILABLE_CPU_CORES}C/${RESOURCE_AVAILABLE_MEMORY_MIB}M;recommended_min_mem=${recommended_min_memory}M"
}

apply_runtime_resource_policy() {
  local running_cpu_cores running_memory_mib running_instance_count

  if [[ -n "${RESOURCE_RUNNING_CPU_OVERRIDE:-}" || -n "${RESOURCE_RUNNING_MEMORY_MIB_OVERRIDE:-}" || -n "${RESOURCE_RUNNING_INSTANCE_COUNT_OVERRIDE:-}" ]]; then
    running_cpu_cores="${RESOURCE_RUNNING_CPU_OVERRIDE:-0}"
    running_memory_mib="${RESOURCE_RUNNING_MEMORY_MIB_OVERRIDE:-0}"
    running_instance_count="${RESOURCE_RUNNING_INSTANCE_COUNT_OVERRIDE:-0}"
  else
    read -r running_cpu_cores running_memory_mib running_instance_count \
      <<<"$(collect_running_vm_resource_totals "${LOADED_CONFIG_PATH:-}")"
  fi

  apply_runtime_resource_policy_for_totals "${running_cpu_cores}" "${running_memory_mib}" "${running_instance_count}"
}

print_resource_policy_summary() {
  [[ "${RESOURCE_POLICY_MODE:-off}" == "off" ]] && return 0
  echo "[info] 资源策略: mode=${RESOURCE_POLICY_MODE}, action=${RESOURCE_POLICY_ACTION:-none}"
  echo "[info] 宿主机资源: CPU=${RESOURCE_HOST_TOTAL_CPU_CORES:-?}, 内存=${RESOURCE_HOST_TOTAL_MEMORY_MIB:-?} MiB"
  echo "[info] 预留资源: CPU=${RESOURCE_RESERVED_CPU_CORES_EFFECTIVE:-?}, 内存=${RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE:-?} MiB"
  echo "[info] 已运行实例汇总: ${RESOURCE_RUNNING_INSTANCE_COUNT:-0} 个, CPU=${RESOURCE_RUNNING_CPU_CORES:-0}, 内存=${RESOURCE_RUNNING_MEMORY_MIB:-0} MiB"
  echo "[info] 当前实例资源: 请求 CPU=${REQUESTED_CPU_CORES:-?}, 内存=${REQUESTED_MEMORY_MIB:-?} MiB; 实际启动 CPU=${CPU_CORES:-?}, 内存=${MEMORY_MIB:-?} MiB"
  if [[ "${RESOURCE_POLICY_ACTION:-none}" == "warn" ]]; then
    echo "[warn] 当前请求超过安全预算，建议调低 CPU/内存，或切换为 RESOURCE_POLICY_MODE=auto/strict。"
  elif [[ "${RESOURCE_POLICY_ACTION:-none}" == "auto-adjust" ]]; then
    echo "[warn] 当前请求超过安全预算，已自动下调本次启动资源以降低多开卡顿风险。"
  elif [[ "${RESOURCE_POLICY_ACTION:-none}" == "strict-block" ]]; then
    echo "[warn] 当前请求超过安全预算；若直接启动，在 strict 模式下会被拒绝。"
  fi
}

normalize_host_forward_tcp() {
  local value="${1:-}"
  value="${value//：/:}"
  value="${value//$'\u3000'/ }"
  value="${value//$'\u00A0'/ }"
  value="$(printf '%s\n' "${value}" | sed -E 's/[，,;；、]+/ /g; s/[[:space:]]*:[[:space:]]*/:/g; s/[[:space:]]+/ /g; s/^ //; s/ $//')"
  printf '%s\n' "${value}"
}

valid_tcp_port() {
  local value="${1:-}"
  [[ "${value}" =~ ^[0-9]{1,5}$ ]] || return 1
  (( 10#${value} >= 1 && 10#${value} <= 65535 ))
}

random_host_forward_requested() {
  local value="${1:-}"
  local lowered="${value,,}"
  [[ "${value}" == "随机" || "${value}" == "*" || "${lowered}" == "auto" || "${lowered}" == "random" || "${lowered}" == "rand" ]]
}

allocate_random_tcp_port() {
  local exclude_csv="${1:-}"
  local python_bin=""

  if have_cmd python3; then
    python_bin="python3"
  elif have_cmd python; then
    python_bin="python"
  else
    return 1
  fi

  "${python_bin}" - "${exclude_csv}" <<'PY'
import random
import socket
import sys

excluded = {int(item) for item in sys.argv[1].split(",") if item}
for _ in range(128):
    try:
        sock = socket.socket()
        try:
            sock.bind(("127.0.0.1", 0))
            port = sock.getsockname()[1]
        finally:
            sock.close()
    except PermissionError:
        for _ in range(512):
            port = random.randint(20000, 60999)
            if port not in excluded:
                print(port)
                sys.exit(0)
        sys.exit(1)
    if port not in excluded:
        print(port)
        sys.exit(0)

sys.exit(1)
PY
}

kvm_usable() {
  if [[ ! -e /dev/kvm ]]; then
    return 1
  fi

  if ! have_cmd timeout || ! have_cmd "${QEMU_BIN}"; then
    [[ -r /dev/kvm && -w /dev/kvm ]]
    return
  fi

  timeout 2s "${QEMU_BIN}" -accel kvm -display none -machine none -S >/dev/null 2>&1
  case "$?" in
    124) return 0 ;;
    *) return 1 ;;
  esac
}

bool_enabled() {
  case "${1:-0}" in
    1|true|TRUE|yes|YES|on|ON) return 0 ;;
    *) return 1 ;;
  esac
}

instance_process_state() {
  local pid="${1:-}" state=""

  [[ -n "${pid}" ]] || return 1
  state="$(ps -p "${pid}" -o stat= 2>/dev/null | awk 'NR==1 {print $1}' | tr -d '[:space:]')"
  [[ -n "${state}" ]] || return 1
  printf '%s\n' "${state}"
}

instance_process_status_code() {
  local state=""

  state="$(instance_process_state "${1:-}" 2>/dev/null || true)"
  [[ -n "${state}" ]] || return 1
  printf '%s\n' "${state:0:1}"
}

instance_pid_if_running() {
  local pid cmd detected_pid="" state_code=""

  if [[ -f "${PID_FILE_ABS}" ]]; then
    pid="$(cat "${PID_FILE_ABS}" 2>/dev/null || true)"
    if [[ -n "${pid}" ]] && kill -0 "${pid}" 2>/dev/null; then
      state_code="$(instance_process_status_code "${pid}" 2>/dev/null || true)"
      case "${state_code}" in
        Z|X|x) ;;
        *)
          if [[ -n "${state_code}" ]]; then
            printf '%s\n' "${pid}"
            return 0
          fi
          ;;
      esac
    fi
  fi

  while read -r pid cmd; do
    [[ -z "${pid}" || -z "${cmd}" ]] && continue
    [[ "${cmd}" == *qemu-system* ]] || continue
    [[ "${cmd}" == *"${DISK_IMAGE_ABS}"* ]] || continue
    state_code="$(instance_process_status_code "${pid}" 2>/dev/null || true)"
    case "${state_code}" in
      Z|X|x|"") continue ;;
    esac
    detected_pid="${pid}"
    break
  done < <(ps -ww -eo pid=,args= 2>/dev/null)

  if [[ -n "${detected_pid}" ]] && kill -0 "${detected_pid}" 2>/dev/null; then
    mkdir -p "$(dirname "${PID_FILE_ABS}")"
    printf '%s\n' "${detected_pid}" > "${PID_FILE_ABS}"
    printf '%s\n' "${detected_pid}"
    return 0
  fi

  rm -f "${PID_FILE_ABS}" 2>/dev/null || true
  return 1
}

instance_runtime_state() {
  local pid state_code=""

  if pid="$(instance_pid_if_running)"; then
    state_code="$(instance_process_status_code "${pid}" 2>/dev/null || true)"
    case "${state_code}" in
      T|t)
        printf '%s\n' "suspended"
        ;;
      *)
        printf '%s\n' "running"
        ;;
    esac
    return 0
  fi

  if [[ -f "${DISK_IMAGE_ABS}" ]]; then
    printf '%s\n' "stopped"
  else
    printf '%s\n' "uninstalled"
  fi
}

pick_accel() {
  case "${ACCEL_MODE}" in
    auto)
      if kvm_usable; then
        QEMU_MACHINE="${MACHINE_TYPE},accel=kvm"
        QEMU_CPU="host"
      else
        QEMU_MACHINE="${MACHINE_TYPE},accel=tcg"
        QEMU_CPU="qemu64"
      fi
      ;;
    kvm)
      if ! kvm_usable; then
        echo "ACCEL_MODE=kvm，但当前环境无法使用 KVM。" >&2
        exit 1
      fi
      QEMU_MACHINE="${MACHINE_TYPE},accel=kvm"
      QEMU_CPU="host"
      ;;
    tcg)
      QEMU_MACHINE="${MACHINE_TYPE},accel=tcg"
      QEMU_CPU="qemu64"
      ;;
    *)
      echo "不支持的 ACCEL_MODE: ${ACCEL_MODE}" >&2
      exit 1
      ;;
  esac
}

pick_display_args() {
  DISPLAY_ARGS=()
  DISPLAY_HINT=""
  local gl_opt="off"

  if bool_enabled "${DISPLAY_GL}"; then
    gl_opt="on"
  fi

  if bool_enabled "${AND_VM_NO_POPUP}"; then
    DISPLAY_ARGS=(-display none -vnc "$(build_vnc_display_arg)")
    DISPLAY_HINT="VNC 127.0.0.1:$((5900 + VNC_DISPLAY)) [no-popup]"
    return
  fi

  case "${DISPLAY_MODE}" in
    gtk)
      DISPLAY_ARGS=(-display "gtk,gl=${gl_opt}")
      DISPLAY_HINT="GTK(gl=${gl_opt})"
      ;;
    vnc)
      DISPLAY_ARGS=(-display none -vnc "$(build_vnc_display_arg)")
      DISPLAY_HINT="VNC 127.0.0.1:$((5900 + VNC_DISPLAY))"
      ;;
    auto)
      if [[ -n "${DISPLAY:-}" ]]; then
        DISPLAY_ARGS=(-display "gtk,gl=${gl_opt}")
        DISPLAY_HINT="GTK(gl=${gl_opt})"
      else
        DISPLAY_ARGS=(-display none -vnc "$(build_vnc_display_arg)")
        DISPLAY_HINT="VNC 127.0.0.1:$((5900 + VNC_DISPLAY))"
      fi
      ;;
    *)
      echo "不支持的 DISPLAY_MODE: ${DISPLAY_MODE}" >&2
      exit 1
      ;;
  esac
}

build_net_args() {
  local netdev="user,id=net0"

  if bool_enabled "${ADB_FORWARD_ENABLED}"; then
    netdev+=",hostfwd=tcp::${ADB_HOST_PORT}-:${ADB_GUEST_PORT}"
  fi

  if [[ -n "${HOST_FORWARD_TCP}" ]]; then
    local mapping host_port guest_port normalized_forward exclude_csv resolved_host_forward
    local -a used_host_ports=() resolved_mappings=()
    normalized_forward="$(normalize_host_forward_tcp "${HOST_FORWARD_TCP}")"
    if bool_enabled "${ADB_FORWARD_ENABLED}"; then
      used_host_ports+=("${ADB_HOST_PORT}")
    fi
    for mapping in ${normalized_forward}; do
      if [[ "${mapping}" == *:* ]]; then
        host_port="${mapping%%:*}"
        guest_port="${mapping##*:}"
      else
        host_port="auto"
        guest_port="${mapping}"
      fi
      if ! valid_tcp_port "${guest_port}"; then
        echo "忽略无效的 HOST_FORWARD_TCP 映射: ${mapping}" >&2
        continue
      fi

      if random_host_forward_requested "${host_port}"; then
        exclude_csv="$(IFS=,; printf '%s' "${used_host_ports[*]}")"
        host_port="$(allocate_random_tcp_port "${exclude_csv}" || true)"
      fi

      if valid_tcp_port "${host_port}" && ! printf '%s\n' "${used_host_ports[@]}" | grep -qx "${host_port}"; then
        netdev+=",hostfwd=tcp::${host_port}-:${guest_port}"
        used_host_ports+=("${host_port}")
        resolved_mappings+=("${host_port}:${guest_port}")
      else
        echo "忽略无效的 HOST_FORWARD_TCP 映射: ${mapping}" >&2
      fi
    done
    resolved_host_forward="$(IFS=' '; printf '%s' "${resolved_mappings[*]}")"
    HOST_FORWARD_TCP="${resolved_host_forward}"
  fi

  NETDEV_ARGS=(-netdev "${netdev}" -device "${NET_DEVICE},netdev=net0")
}

create_disk_if_missing() {
  if [[ -f "${DISK_IMAGE_ABS}" ]]; then
    return 0
  fi

  ensure_runtime_dirs

  if have_cmd qemu-img; then
    qemu-img create -f qcow2 "${DISK_IMAGE_ABS}" "${DISK_SIZE_GIB}G" >/dev/null
  else
    truncate -s "${DISK_SIZE_GIB}G" "${DISK_IMAGE_ABS}"
  fi
}

detect_disk_image_format() {
  if [[ -n "${DISK_IMAGE_FORMAT:-}" ]]; then
    printf '%s\n' "${DISK_IMAGE_FORMAT}"
    return 0
  fi
  detect_image_file_format "${DISK_IMAGE_ABS}"
}

require_qemu() {
  if ! have_cmd "${QEMU_BIN}"; then
    echo "未找到 QEMU: ${QEMU_BIN}" >&2
    exit 1
  fi
}

require_install_media() {
  if [[ -z "${INSTALL_MEDIA_ABS}" || ! -f "${INSTALL_MEDIA_ABS}" ]]; then
    echo "缺少安装镜像: ${INSTALL_MEDIA_ABS:-未配置}" >&2
    exit 1
  fi
  if [[ "${INSTALL_MEDIA_ABS}" == "${DISK_IMAGE_ABS}" ]]; then
    echo "安装镜像不能与实例系统盘使用同一路径: ${INSTALL_MEDIA_ABS}" >&2
    exit 1
  fi
}

require_iso() {
  require_install_media
}

print_vm_summary() {
  cat <<EOF
GUEST_OS_FAMILY=${GUEST_OS_FAMILY}
GUEST_OS_VARIANT=${GUEST_OS_VARIANT}
VM_NAME=${VM_NAME}
INSTALL_ISO=${INSTALL_ISO_ABS}
INSTALL_MEDIA=${INSTALL_MEDIA_ABS}
INSTALL_MEDIA_PATH=${INSTALL_MEDIA_PATH}
INSTALL_MEDIA_TYPE=${INSTALL_MEDIA_TYPE}
INSTALL_MEDIA_KIND=${INSTALL_MEDIA_KIND}
INSTALL_MEDIA_FORMAT=${INSTALL_MEDIA_FORMAT}
DISK_IMAGE=${DISK_IMAGE_ABS}
DISK_IMAGE_FORMAT=${DISK_IMAGE_FORMAT:-}
CPU_CORES=${CPU_CORES}
MEMORY_MIB=${MEMORY_MIB}
REQUESTED_CPU_CORES=${REQUESTED_CPU_CORES:-${CPU_CORES}}
REQUESTED_MEMORY_MIB=${REQUESTED_MEMORY_MIB:-${MEMORY_MIB}}
DISPLAY_MODE=${DISPLAY_MODE}
DISPLAY_WIDTH=${DISPLAY_WIDTH}
DISPLAY_HEIGHT=${DISPLAY_HEIGHT}
VNC_QUALITY=${VNC_QUALITY}
VNC_COMPRESSION=${VNC_COMPRESSION}
DISPLAY_HINT=${DISPLAY_HINT:-unknown}
ADB_FORWARD_ENABLED=${ADB_FORWARD_ENABLED}
ADB_HOST_PORT=${ADB_HOST_PORT}
ADB_GUEST_PORT=${ADB_GUEST_PORT}
HOST_FORWARD_TCP=${HOST_FORWARD_TCP}
VIRTUAL_HW_PROFILE=${VIRTUAL_HW_PROFILE}
BOOT_FIRMWARE=${BOOT_FIRMWARE}
WINDOWS_VIRTIO_ISO=${WINDOWS_VIRTIO_ISO_ABS}
SERIAL_LOG=${SERIAL_LOG_ABS}
QMP_SOCKET=${QMP_SOCKET_ABS}
GUEST_AGENT_SOCKET=${GUEST_AGENT_SOCKET_ABS}
VNC_WS_PORT=${VNC_WS_PORT}
QMP_ENABLED=${QMP_ENABLED}
GUEST_AGENT_ENABLED=${GUEST_AGENT_ENABLED}
ACCEL_MODE=${ACCEL_MODE}
DISK_INTERFACE=${DISK_INTERFACE}
RESOURCE_POLICY_MODE=${RESOURCE_POLICY_MODE}
RESOURCE_POLICY_ACTION=${RESOURCE_POLICY_ACTION:-none}
EOF
}

build_gpu_device_arg() {
  local device="${GPU_DEVICE}"
  local device_key="${device%%,*}"
  local lower_key="${device_key,,}"
  local extra=()

  case "${lower_key}" in
    vga|virtio-vga|virtio-vga-gl|secondary-vga)
      extra+=("xres=${DISPLAY_WIDTH}" "yres=${DISPLAY_HEIGHT}")
      ;;
  esac

  if [[ "${#extra[@]}" -eq 0 ]]; then
    printf '%s\n' "${device}"
    return 0
  fi

  local joined
  joined="$(IFS=,; printf '%s' "${extra[*]}")"
  printf '%s,%s\n' "${device}" "${joined}"
}

write_instance_metadata() {
  local mode="${1:-run}"

  cat > "${INSTANCE_META_ABS}" <<EOF
GUEST_OS_FAMILY=${GUEST_OS_FAMILY}
GUEST_OS_VARIANT=${GUEST_OS_VARIANT}
VM_NAME=${VM_NAME}
VM_DIR=${VM_DIR_ABS}
INSTALL_ISO=${INSTALL_ISO_ABS}
INSTALL_MEDIA=${INSTALL_MEDIA_ABS}
INSTALL_MEDIA_PATH=${INSTALL_MEDIA_PATH}
INSTALL_MEDIA_TYPE=${INSTALL_MEDIA_TYPE}
INSTALL_MEDIA_KIND=${INSTALL_MEDIA_KIND}
INSTALL_MEDIA_FORMAT=${INSTALL_MEDIA_FORMAT}
DISK_IMAGE=${DISK_IMAGE_ABS}
DISK_IMAGE_FORMAT=${DISK_IMAGE_FORMAT:-}
CPU_CORES=${CPU_CORES}
MEMORY_MIB=${MEMORY_MIB}
REQUESTED_CPU_CORES=${REQUESTED_CPU_CORES:-${CPU_CORES}}
REQUESTED_MEMORY_MIB=${REQUESTED_MEMORY_MIB:-${MEMORY_MIB}}
EFFECTIVE_CPU_CORES=${CPU_CORES}
EFFECTIVE_MEMORY_MIB=${MEMORY_MIB}
DISK_SIZE_GIB=${DISK_SIZE_GIB}
DISPLAY_MODE=${DISPLAY_MODE}
DISPLAY_WIDTH=${DISPLAY_WIDTH}
DISPLAY_HEIGHT=${DISPLAY_HEIGHT}
VNC_QUALITY=${VNC_QUALITY}
VNC_COMPRESSION=${VNC_COMPRESSION}
DISPLAY_HINT=${DISPLAY_HINT}
ADB_FORWARD_ENABLED=${ADB_FORWARD_ENABLED}
ADB_HOST_PORT=${ADB_HOST_PORT}
ADB_GUEST_PORT=${ADB_GUEST_PORT}
HOST_FORWARD_TCP=${HOST_FORWARD_TCP}
VIRTUAL_HW_PROFILE=${VIRTUAL_HW_PROFILE}
BOOT_FIRMWARE=${BOOT_FIRMWARE}
WINDOWS_VIRTIO_ISO=${WINDOWS_VIRTIO_ISO_ABS}
SERIAL_LOG=${SERIAL_LOG_ABS}
LAUNCHER_LOG=${VM_DIR_ABS}/runtime/launcher.log
QMP_SOCKET=${QMP_SOCKET_ABS}
GUEST_AGENT_SOCKET=${GUEST_AGENT_SOCKET_ABS}
PID_FILE=${PID_FILE_ABS}
LAST_MODE=${mode}
GUEST_AGENT_ENABLED=${GUEST_AGENT_ENABLED}
ACCEL_MODE=${ACCEL_MODE}
DISK_INTERFACE=${DISK_INTERFACE}
RESOURCE_POLICY_MODE=${RESOURCE_POLICY_MODE}
RESOURCE_POLICY_ACTION=${RESOURCE_POLICY_ACTION:-none}
RESOURCE_POLICY_SUMMARY=${RESOURCE_POLICY_SUMMARY:-}
HOST_TOTAL_CPU_CORES=${RESOURCE_HOST_TOTAL_CPU_CORES:-}
HOST_TOTAL_MEMORY_MIB=${RESOURCE_HOST_TOTAL_MEMORY_MIB:-}
RESOURCE_RESERVED_CPU_CORES=${RESOURCE_RESERVED_CPU_CORES_EFFECTIVE:-}
RESOURCE_RESERVED_MEMORY_MIB=${RESOURCE_RESERVED_MEMORY_MIB_EFFECTIVE:-}
RESOURCE_RUNNING_CPU_CORES=${RESOURCE_RUNNING_CPU_CORES:-}
RESOURCE_RUNNING_MEMORY_MIB=${RESOURCE_RUNNING_MEMORY_MIB:-}
RESOURCE_RUNNING_INSTANCE_COUNT=${RESOURCE_RUNNING_INSTANCE_COUNT:-}
RESOURCE_AVAILABLE_CPU_CORES=${RESOURCE_AVAILABLE_CPU_CORES:-}
RESOURCE_AVAILABLE_MEMORY_MIB=${RESOURCE_AVAILABLE_MEMORY_MIB:-}
EOF
}

save_launch_script() {
  mkdir -p "$(dirname "${LAST_LAUNCH_SCRIPT_ABS}")"
  {
    echo '#!/usr/bin/env bash'
    echo 'set -euo pipefail'
    printf '%q ' "${QEMU_CMD[@]}"
    echo
  } > "${LAST_LAUNCH_SCRIPT_ABS}"
  chmod +x "${LAST_LAUNCH_SCRIPT_ABS}"
}

compose_qemu_cmd() {
  local mode="${1}"
  local boot_order="${2}"
  local system_disk_format
  local attach_install_media=0
  local install_media_as_disk=0

  RESOURCE_POLICY_ENFORCE=1
  apply_runtime_resource_policy
  pick_accel
  pick_display_args
  build_net_args
  prepare_uefi_vars_file

  rm -f "${QMP_SOCKET_ABS}" "${PID_FILE_ABS}"
  rm -f "${GUEST_AGENT_SOCKET_ABS}"
  mkdir -p "$(dirname "${SERIAL_LOG_ABS}")"
  : > "${SERIAL_LOG_ABS}"

  QEMU_CMD=(
    "${QEMU_BIN}"
    -name "${VM_NAME}"
    -machine "${QEMU_MACHINE}"
    -cpu "${QEMU_CPU}"
    -smp "${CPU_CORES}"
    -m "${MEMORY_MIB}"
    -device "$(build_gpu_device_arg)"
  )

  if [[ "${BOOT_FIRMWARE:-bios}" == "uefi" ]]; then
    QEMU_CMD+=(
      -drive "if=pflash,format=raw,readonly=on,file=${FIRMWARE_CODE_PATH}"
      -drive "if=pflash,format=raw,file=${UEFI_VARS_ABS}"
    )
  fi

  QEMU_CMD+=("${DISPLAY_ARGS[@]}")
  system_disk_format="$(detect_disk_image_format)"
  if [[ -n "${INSTALL_MEDIA_ABS}" && ( "${mode}" = "install" || "${mode}" = "live" || "${mode}" = "auto" ) ]]; then
    attach_install_media=1
    if [[ "${INSTALL_MEDIA_KIND}" == "disk" ]]; then
      install_media_as_disk=1
      boot_order="c"
    fi
  fi

  QEMU_CMD+=(
    -usb
    -device usb-tablet
  )

  if (( install_media_as_disk )); then
    QEMU_CMD+=(
      -drive "file=${INSTALL_MEDIA_ABS},if=ide,index=0,media=disk,readonly=on,format=${INSTALL_MEDIA_FORMAT:-raw}"
    )
    if [[ "${DISK_INTERFACE}" == "ide" ]]; then
      QEMU_CMD+=(
        -drive "file=${DISK_IMAGE_ABS},if=ide,index=1,media=disk,format=${system_disk_format}"
      )
    else
      QEMU_CMD+=(
        -drive "file=${DISK_IMAGE_ABS},if=${DISK_INTERFACE},format=${system_disk_format}"
      )
    fi
  else
    QEMU_CMD+=(
      -drive "file=${DISK_IMAGE_ABS},if=${DISK_INTERFACE},format=${system_disk_format}"
    )
  fi

  if (( attach_install_media )) && [[ "${INSTALL_MEDIA_KIND}" == "cdrom" ]]; then
    QEMU_CMD+=(-cdrom "${INSTALL_MEDIA_ABS}")
  fi

  if [[ "${GUEST_OS_FAMILY}" == "windows" && -n "${WINDOWS_VIRTIO_ISO_ABS}" && -f "${WINDOWS_VIRTIO_ISO_ABS}" \
        && ( "${mode}" = "install" || "${mode}" = "live" || ( "${mode}" = "auto" && -n "${INSTALL_MEDIA_ABS}" ) ) ]]; then
    QEMU_CMD+=(
      -drive "if=none,id=virtio_win_cdrom,media=cdrom,readonly=on,file=${WINDOWS_VIRTIO_ISO_ABS}"
      -device "usb-storage,drive=virtio_win_cdrom,removable=true"
    )
  fi

  QEMU_CMD+=(
    -boot "order=${boot_order}"
  )

  QEMU_CMD+=("${NETDEV_ARGS[@]}")
  QEMU_CMD+=(
    -serial "file:${SERIAL_LOG_ABS}"
    -pidfile "${PID_FILE_ABS}"
  )

  if bool_enabled "${GUEST_AGENT_ENABLED}"; then
    QEMU_CMD+=(
      -device virtio-serial-pci
      -chardev "socket,path=${GUEST_AGENT_SOCKET_ABS},server=on,wait=off,id=qga0"
      -device "virtserialport,chardev=qga0,name=org.qemu.guest_agent.0"
    )
  fi

  if bool_enabled "${QMP_ENABLED}"; then
    QEMU_CMD+=(
      -qmp "unix:${QMP_SOCKET_ABS},server=on,wait=off"
    )
  fi

  write_instance_metadata "${mode}"
  save_launch_script
}

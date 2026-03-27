#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

usage() {
  cat <<'EOF'
用法:
  ./scripts/cleanup-local.sh [--uv] [--disks] [--force-stop] [-y|--yes] [实例名...]

说明:
  - 不带 --uv / --disks 时，默认同时清理两者
  - uv 清理只删除仓库内的 .venv / venv / .uv 目录
  - 不带实例名时，会清理全部已配置实例的虚拟磁盘
  - 若实例正在运行，可加 --force-stop 先停止再删磁盘

示例:
  ./scripts/cleanup-local.sh
  ./scripts/cleanup-local.sh --uv
  ./scripts/cleanup-local.sh --disks android
  ./scripts/cleanup-local.sh --disks --force-stop android -y
EOF
}

instance_config_path_local() {
  local name="${1:-default}"
  if [[ -z "${name}" || "${name}" == "default" ]]; then
    printf '%s\n' "${DEFAULT_CONFIG}"
  else
    printf '%s\n' "${INSTANCES_DIR}/${name}.env"
  fi
}

instance_display_name_local() {
  local config_path="${1:-}"
  if [[ "${config_path}" == "${DEFAULT_CONFIG}" ]]; then
    printf '%s\n' "default"
  else
    basename "${config_path}" .env
  fi
}

list_config_files_local() {
  if [[ -f "${DEFAULT_CONFIG}" ]]; then
    printf '%s\n' "${DEFAULT_CONFIG}"
  fi
  if [[ -d "${INSTANCES_DIR}" ]]; then
    find "${INSTANCES_DIR}" -maxdepth 1 -type f -name '*.env' | sort
  fi
}

safe_realpath() {
  realpath -m "${1}"
}

ensure_repo_child_path() {
  local target="${1:-}" resolved=""
  resolved="$(safe_realpath "${target}")"
  case "${resolved}" in
    "${REPO_ROOT}"/*) ;;
    *)
      echo "拒绝删除仓库外路径: ${target}" >&2
      exit 1
      ;;
  esac
  if [[ "${resolved}" == "${REPO_ROOT}" ]]; then
    echo "拒绝删除仓库根目录: ${target}" >&2
    exit 1
  fi
  printf '%s\n' "${resolved}"
}

repo_relpath() {
  local resolved="${1:-}"
  resolved="$(safe_realpath "${resolved}")"
  if [[ "${resolved}" == "${REPO_ROOT}" ]]; then
    printf '%s\n' "."
  else
    printf '%s\n' "${resolved#${REPO_ROOT}/}"
  fi
}

stop_loaded_instance_if_needed() {
  local instance_name="${1:-default}" pid=""

  if ! pid="$(instance_pid_if_running)"; then
    rm -f "${PID_FILE_ABS}" "${QMP_SOCKET_ABS}"
    return 0
  fi

  if (( ! FORCE_STOP )); then
    echo "实例正在运行，请先停止或重试时加 --force-stop: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  echo "[info] 先停止实例: ${instance_name} (PID=${pid})"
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
}

queue_running_instance_if_needed() {
  local instance_name="${1:-default}" config_path="${2:-}" pid=""

  if ! pid="$(instance_pid_if_running)"; then
    rm -f "${PID_FILE_ABS}" "${QMP_SOCKET_ABS}"
    return 0
  fi

  if (( ! FORCE_STOP )); then
    echo "实例正在运行，请先停止或重试时加 --force-stop: ${instance_name} (PID=${pid})" >&2
    exit 1
  fi

  if [[ -z "${SEEN_STOP_CONFIGS[${config_path}]:-}" ]]; then
    STOP_TARGET_CONFIGS+=("${config_path}")
    STOP_TARGET_NAMES+=("${instance_name} (PID=${pid})")
    SEEN_STOP_CONFIGS["${config_path}"]=1
  fi
}

add_uv_target() {
  local dir="${1:-}" abs=""
  [[ -n "${dir}" ]] || return 0
  abs="$(ensure_repo_child_path "${dir}")"
  [[ -d "${abs}" ]] || return 0
  if [[ -z "${SEEN_UV_PATHS[${abs}]:-}" ]]; then
    UV_TARGETS+=("${abs}")
    SEEN_UV_PATHS["${abs}"]=1
  fi
}

add_disk_target() {
  local instance_name="${1:-}" path="${2:-}" abs=""
  [[ -n "${path}" ]] || return 0
  abs="$(ensure_repo_child_path "${path}")"
  [[ -f "${abs}" ]] || return 0
  if [[ -z "${SEEN_DISK_PATHS[${abs}]:-}" ]]; then
    DISK_TARGETS+=("${abs}")
    DISK_TARGET_OWNERS+=("${instance_name}")
    SEEN_DISK_PATHS["${abs}"]=1
  fi
}

collect_uv_targets() {
  while IFS= read -r -d '' dir; do
    add_uv_target "${dir}"
  done < <(
    find "${REPO_ROOT}" \
      \( -type d \( -name '.git' -o -name '.andvm' -o -name '.build' -o -name 'third_party' \) -prune \) -o \
      \( -type d \( -name '.venv' -o -name 'venv' -o -name '.uv' \) -print0 \)
  )
}

collect_disk_targets_from_config() {
  local config_path="${1:-}" instance_name=""
  [[ -f "${config_path}" ]] || return 0

  load_config "${config_path}"
  instance_name="$(instance_display_name_local "${config_path}")"
  queue_running_instance_if_needed "${instance_name}" "${config_path}"

  add_disk_target "${instance_name}" "${DISK_IMAGE_ABS}"
  if [[ -d "${VM_DIR_ABS}/disks" ]]; then
    while IFS= read -r -d '' disk_file; do
      add_disk_target "${instance_name}" "${disk_file}"
    done < <(find "${VM_DIR_ABS}/disks" -maxdepth 1 -type f -print0)
  fi
}

collect_disk_targets() {
  local instance_name="" config_path=""

  if (( ${#REQUESTED_INSTANCES[@]} > 0 )); then
    for instance_name in "${REQUESTED_INSTANCES[@]}"; do
      config_path="$(instance_config_path_local "${instance_name}")"
      if [[ ! -f "${config_path}" ]]; then
        echo "实例配置不存在，无法删除虚拟磁盘: ${instance_name}" >&2
        exit 1
      fi
      collect_disk_targets_from_config "${config_path}"
    done
    return 0
  fi

  while IFS= read -r config_path; do
    [[ -n "${config_path}" ]] || continue
    collect_disk_targets_from_config "${config_path}"
  done < <(list_config_files_local)
}

confirm_or_abort() {
  local answer=""
  (( ASSUME_YES )) && return 0
  printf '确认删除以上内容吗？[y/N] '
  read -r answer || true
  case "${answer,,}" in
    y|yes) ;;
    *)
      echo "已取消。"
      exit 0
      ;;
  esac
}

MODE_SPECIFIED=0
CLEAN_UV=0
CLEAN_DISKS=0
FORCE_STOP=0
ASSUME_YES=0
declare -a REQUESTED_INSTANCES=()

while (( $# > 0 )); do
  case "${1}" in
    --uv)
      CLEAN_UV=1
      MODE_SPECIFIED=1
      ;;
    --disks)
      CLEAN_DISKS=1
      MODE_SPECIFIED=1
      ;;
    --force-stop)
      FORCE_STOP=1
      ;;
    -y|--yes)
      ASSUME_YES=1
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    --)
      shift
      REQUESTED_INSTANCES+=("$@")
      break
      ;;
    -*)
      echo "未知参数: ${1}" >&2
      usage >&2
      exit 1
      ;;
    *)
      REQUESTED_INSTANCES+=("${1}")
      ;;
  esac
  shift
done

if (( ! MODE_SPECIFIED )); then
  CLEAN_UV=1
  CLEAN_DISKS=1
fi

declare -a UV_TARGETS=()
declare -a DISK_TARGETS=()
declare -a DISK_TARGET_OWNERS=()
declare -a STOP_TARGET_CONFIGS=()
declare -a STOP_TARGET_NAMES=()
declare -A SEEN_UV_PATHS=()
declare -A SEEN_DISK_PATHS=()
declare -A SEEN_STOP_CONFIGS=()

if (( CLEAN_UV )); then
  collect_uv_targets
fi

if (( CLEAN_DISKS )); then
  collect_disk_targets
fi

if (( ${#UV_TARGETS[@]} == 0 && ${#DISK_TARGETS[@]} == 0 )); then
  echo "没有找到可删除的 uv 环境或虚拟磁盘。"
  exit 0
fi

echo "计划删除:"
if (( CLEAN_UV )); then
  if (( ${#UV_TARGETS[@]} == 0 )); then
    echo "  - uv 环境: 无"
  else
    echo "  - uv 环境:"
    for dir in "${UV_TARGETS[@]}"; do
      echo "    * $(repo_relpath "${dir}")"
    done
  fi
fi

if (( CLEAN_DISKS )); then
  if (( ${#DISK_TARGETS[@]} == 0 )); then
    echo "  - 虚拟磁盘: 无"
  else
    echo "  - 虚拟磁盘:"
    for idx in "${!DISK_TARGETS[@]}"; do
      echo "    * [${DISK_TARGET_OWNERS[$idx]}] $(repo_relpath "${DISK_TARGETS[$idx]}")"
    done
  fi
fi

if (( ${#STOP_TARGET_NAMES[@]} > 0 )); then
  echo "  - 运行中的实例（确认后会先停止）:"
  for item in "${STOP_TARGET_NAMES[@]}"; do
    echo "    * ${item}"
  done
fi

confirm_or_abort

deleted_uv=0
deleted_disks=0

for idx in "${!STOP_TARGET_CONFIGS[@]}"; do
  load_config "${STOP_TARGET_CONFIGS[$idx]}"
  stop_loaded_instance_if_needed "$(instance_display_name_local "${STOP_TARGET_CONFIGS[$idx]}")"
done

for dir in "${UV_TARGETS[@]}"; do
  rm -rf -- "${dir}"
  deleted_uv=$(( deleted_uv + 1 ))
  echo "[ok] 已删除 uv 环境: $(repo_relpath "${dir}")"
done

for idx in "${!DISK_TARGETS[@]}"; do
  rm -f -- "${DISK_TARGETS[$idx]}"
  deleted_disks=$(( deleted_disks + 1 ))
  echo "[ok] 已删除虚拟磁盘 [${DISK_TARGET_OWNERS[$idx]}]: $(repo_relpath "${DISK_TARGETS[$idx]}")"
done

echo "清理完成：uv 环境 ${deleted_uv} 个，虚拟磁盘 ${deleted_disks} 个。"

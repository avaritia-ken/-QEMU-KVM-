#!/usr/bin/env bash
set -euo pipefail
shopt -s nullglob

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

usage() {
  cat <<'EOF'
用法:
  ./scripts/reset-local.sh [--light|--full] [--images] [--configs] [--force-stop] [-y|--yes]

说明:
  - 默认模式为 --light
  - --light：删除仓库内 uv 环境、实例虚拟磁盘、.build
  - --full：删除仓库内 uv 环境、.andvm、.build
  - --images：在 --full 基础上额外删除 iso/ 下常见镜像与压缩包
  - --configs：在 --full 基础上额外删除 configs/instances/*.env
  - --force-stop：发现实例运行中时，确认后先自动停止再继续
  - -y / --yes：跳过确认

示例:
  ./scripts/reset-local.sh
  ./scripts/reset-local.sh --light --force-stop
  ./scripts/reset-local.sh --full
  ./scripts/reset-local.sh --full --images --configs -y
EOF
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

add_delete_target() {
  local path="${1:-}" delete_type="${2:-}" category="${3:-}" detail="${4:-}"
  local abs=""
  [[ -n "${path}" ]] || return 0
  abs="$(ensure_repo_child_path "${path}")"
  case "${delete_type}" in
    file) [[ -f "${abs}" ]] || return 0 ;;
    dir) [[ -d "${abs}" ]] || return 0 ;;
    *)
      echo "未知删除类型: ${delete_type}" >&2
      exit 1
      ;;
  esac
  if [[ -z "${SEEN_DELETE_PATHS[${abs}]:-}" ]]; then
    DELETE_PATHS+=("${abs}")
    DELETE_TYPES+=("${delete_type}")
    DELETE_CATEGORIES+=("${category}")
    DELETE_DETAILS+=("${detail}")
    SEEN_DELETE_PATHS["${abs}"]=1
  fi
}

collect_uv_targets() {
  local dir=""
  while IFS= read -r -d '' dir; do
    add_delete_target "${dir}" "dir" "uv 环境" "$(repo_relpath "${dir}")"
  done < <(
    find "${REPO_ROOT}" \
      \( -type d \( -name '.git' -o -name '.andvm' -o -name '.build' -o -name 'third_party' \) -prune \) -o \
      \( -type d \( -name '.venv' -o -name 'venv' -o -name '.uv' \) -print0 \)
  )
}

queue_running_instance_if_needed() {
  local instance_name="${1:-default}" config_path="${2:-}" pid=""
  if ! pid="$(instance_pid_if_running)"; then
    rm -f "${PID_FILE_ABS}" "${QMP_SOCKET_ABS}"
    return 0
  fi
  if [[ -z "${SEEN_RUNNING_CONFIGS[${config_path}]:-}" ]]; then
    RUNNING_CONFIGS+=("${config_path}")
    RUNNING_NAMES+=("${instance_name}")
    RUNNING_PIDS+=("${pid}")
    SEEN_RUNNING_CONFIGS["${config_path}"]=1
  fi
}

collect_disk_targets() {
  local config_path="" instance_name="" disk_file=""
  while IFS= read -r config_path; do
    [[ -n "${config_path}" ]] || continue
    load_config "${config_path}"
    instance_name="$(instance_display_name_local "${config_path}")"
    queue_running_instance_if_needed "${instance_name}" "${config_path}"
    add_delete_target "${DISK_IMAGE_ABS}" "file" "实例磁盘" "[${instance_name}] $(repo_relpath "${DISK_IMAGE_ABS}")"
    if [[ -d "${VM_DIR_ABS}/disks" ]]; then
      while IFS= read -r -d '' disk_file; do
        add_delete_target "${disk_file}" "file" "实例磁盘" "[${instance_name}] $(repo_relpath "${disk_file}")"
      done < <(find "${VM_DIR_ABS}/disks" -maxdepth 1 -type f -print0)
    fi
  done < <(list_config_files_local)
}

collect_running_instances_only() {
  local config_path="" instance_name=""
  while IFS= read -r config_path; do
    [[ -n "${config_path}" ]] || continue
    load_config "${config_path}"
    instance_name="$(instance_display_name_local "${config_path}")"
    queue_running_instance_if_needed "${instance_name}" "${config_path}"
  done < <(list_config_files_local)
}

collect_image_targets() {
  local file=""
  if [[ ! -d "${REPO_ROOT}/iso" ]]; then
    return 0
  fi
  while IFS= read -r -d '' file; do
    add_delete_target "${file}" "file" "安装镜像" "$(repo_relpath "${file}")"
  done < <(
    find "${REPO_ROOT}/iso" -maxdepth 1 -type f \
      \( -iname '*.iso' -o -iname '*.img' -o -iname '*.qcow2' -o -iname '*.qcow' -o -iname '*.raw' \
         -o -iname '*.vmdk' -o -iname '*.vdi' -o -iname '*.vhd' -o -iname '*.vhdx' \
         -o -iname '*.zip' -o -iname '*.7z' -o -iname '*.xz' -o -iname '*.gz' \) -print0
  )
}

collect_named_instance_configs() {
  local file=""
  if [[ ! -d "${INSTANCES_DIR}" ]]; then
    return 0
  fi
  while IFS= read -r -d '' file; do
    add_delete_target "${file}" "file" "实例配置" "$(repo_relpath "${file}")"
  done < <(find "${INSTANCES_DIR}" -maxdepth 1 -type f -name '*.env' -print0)
}

print_plan() {
  local idx=""
  echo "计划执行："
  echo "  - 模式: ${RESET_MODE}"
  if (( ${#RUNNING_NAMES[@]} > 0 )); then
    echo "  - 运行中的实例："
    for idx in "${!RUNNING_NAMES[@]}"; do
      echo "    * ${RUNNING_NAMES[$idx]} (PID=${RUNNING_PIDS[$idx]})"
    done
    if (( FORCE_STOP )); then
      echo "    * 确认后会先停止以上实例"
    fi
  fi
  if (( ${#DELETE_PATHS[@]} == 0 )); then
    echo "  - 待删除路径: 无"
    return 0
  fi
  echo "  - 待删除路径："
  for idx in "${!DELETE_PATHS[@]}"; do
    echo "    * [${DELETE_CATEGORIES[$idx]}] ${DELETE_DETAILS[$idx]}"
  done
}

confirm_or_abort() {
  local answer=""
  (( ASSUME_YES )) && return 0
  printf '确认继续吗？[y/N] '
  read -r answer || true
  case "${answer,,}" in
    y|yes) ;;
    *)
      echo "已取消。"
      exit 0
      ;;
  esac
}

stop_running_instances_if_needed() {
  local idx="" name=""
  (( ${#RUNNING_NAMES[@]} > 0 )) || return 0
  if (( ! FORCE_STOP )); then
    echo "检测到运行中的实例，请先手动停止，或使用 --force-stop 重新执行。" >&2
    for idx in "${!RUNNING_NAMES[@]}"; do
      echo "  - ${RUNNING_NAMES[$idx]} (PID=${RUNNING_PIDS[$idx]})" >&2
    done
    exit 1
  fi
  for idx in "${!RUNNING_NAMES[@]}"; do
    name="${RUNNING_NAMES[$idx]}"
    echo "[info] 先停止实例: ${name}"
    bash "${REPO_ROOT}/vm.sh" stop "${name}" >/dev/null || true
  done
}

RESET_MODE="light"
INCLUDE_IMAGES=0
INCLUDE_CONFIGS=0
FORCE_STOP=0
ASSUME_YES=0

while (( $# > 0 )); do
  case "${1}" in
    --light)
      RESET_MODE="light"
      ;;
    --full)
      RESET_MODE="full"
      ;;
    --images)
      INCLUDE_IMAGES=1
      ;;
    --configs)
      INCLUDE_CONFIGS=1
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
    *)
      echo "未知参数: ${1}" >&2
      usage >&2
      exit 1
      ;;
  esac
  shift
done

declare -a DELETE_PATHS=()
declare -a DELETE_TYPES=()
declare -a DELETE_CATEGORIES=()
declare -a DELETE_DETAILS=()
declare -a RUNNING_CONFIGS=()
declare -a RUNNING_NAMES=()
declare -a RUNNING_PIDS=()
declare -A SEEN_DELETE_PATHS=()
declare -A SEEN_RUNNING_CONFIGS=()

collect_uv_targets

case "${RESET_MODE}" in
  light)
    collect_disk_targets
    add_delete_target "${REPO_ROOT}/.build" "dir" "构建产物" ".build"
    ;;
  full)
    collect_running_instances_only
    add_delete_target "${REPO_ROOT}/.andvm" "dir" "运行数据" ".andvm"
    add_delete_target "${REPO_ROOT}/.build" "dir" "构建产物" ".build"
    if (( INCLUDE_IMAGES )); then
      collect_image_targets
    fi
    if (( INCLUDE_CONFIGS )); then
      collect_named_instance_configs
    fi
    ;;
  *)
    echo "未知模式: ${RESET_MODE}" >&2
    exit 1
    ;;
esac

if (( ${#RUNNING_NAMES[@]} > 0 && ! FORCE_STOP )); then
  echo "检测到运行中的实例，请先手动停止，或使用 --force-stop 重新执行：" >&2
  for idx in "${!RUNNING_NAMES[@]}"; do
    echo "  - ${RUNNING_NAMES[$idx]} (PID=${RUNNING_PIDS[$idx]})" >&2
  done
  exit 1
fi

if (( ${#DELETE_PATHS[@]} == 0 )); then
  echo "没有找到需要删除的内容。"
  exit 0
fi

print_plan
confirm_or_abort
stop_running_instances_if_needed

deleted_count=0
for idx in "${!DELETE_PATHS[@]}"; do
  case "${DELETE_TYPES[$idx]}" in
    file)
      rm -f -- "${DELETE_PATHS[$idx]}"
      ;;
    dir)
      rm -rf -- "${DELETE_PATHS[$idx]}"
      ;;
  esac
  deleted_count=$(( deleted_count + 1 ))
  echo "[ok] 已删除 [${DELETE_CATEGORIES[$idx]}] ${DELETE_DETAILS[$idx]}"
done

echo "重置完成：共删除 ${deleted_count} 个路径。"

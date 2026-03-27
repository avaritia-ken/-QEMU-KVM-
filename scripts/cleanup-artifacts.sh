#!/usr/bin/env bash
set -euo pipefail
shopt -s nullglob

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

usage() {
  cat <<'EOF'
用法:
  ./scripts/cleanup-artifacts.sh [--iso] [--exports] [--snapshots] [-y|--yes] [实例名...]

说明:
  - 不带任何分类参数时，默认清理：iso + exports + snapshots
  - 指定实例名时：
      - exports 仅删除匹配 <实例名>-* 的导出包
      - snapshots 仅删除对应实例的快照目录
      - iso 不受实例名影响，仍按全局处理
  - 该脚本不会删除实例配置，也不会删除当前实例主系统盘

示例:
  ./scripts/cleanup-artifacts.sh
  ./scripts/cleanup-artifacts.sh --iso
  ./scripts/cleanup-artifacts.sh --exports work
  ./scripts/cleanup-artifacts.sh --snapshots work test-vm
  ./scripts/cleanup-artifacts.sh --exports --snapshots -y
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

add_target() {
  local path="${1:-}" type="${2:-}" category="${3:-}" detail="${4:-}"
  local abs=""
  [[ -n "${path}" ]] || return 0
  abs="$(ensure_repo_child_path "${path}")"
  case "${type}" in
    file) [[ -f "${abs}" ]] || return 0 ;;
    dir) [[ -d "${abs}" ]] || return 0 ;;
    *)
      echo "未知目标类型: ${type}" >&2
      exit 1
      ;;
  esac
  if [[ -z "${SEEN_TARGETS[${abs}]:-}" ]]; then
    TARGET_PATHS+=("${abs}")
    TARGET_TYPES+=("${type}")
    TARGET_CATEGORIES+=("${category}")
    TARGET_DETAILS+=("${detail}")
    SEEN_TARGETS["${abs}"]=1
  fi
}

collect_iso_targets() {
  local file=""
  if [[ ! -d "${REPO_ROOT}/iso" ]]; then
    return 0
  fi
  while IFS= read -r -d '' file; do
    add_target "${file}" "file" "安装镜像" "$(repo_relpath "${file}")"
  done < <(
    find "${REPO_ROOT}/iso" -maxdepth 1 -type f \
      \( -iname '*.iso' -o -iname '*.img' -o -iname '*.qcow2' -o -iname '*.qcow' -o -iname '*.raw' \
         -o -iname '*.vmdk' -o -iname '*.vdi' -o -iname '*.vhd' -o -iname '*.vhdx' \
         -o -iname '*.zip' -o -iname '*.7z' -o -iname '*.xz' -o -iname '*.gz' \) -print0
  )
}

collect_export_targets() {
  local export_root="${REPO_ROOT}/.andvm/exports" path="" name="" matched=0
  [[ -d "${export_root}" ]] || return 0

  if (( ${#REQUESTED_NAMES[@]} == 0 )); then
    while IFS= read -r -d '' path; do
      add_target "${path}" "file" "导出包" "$(repo_relpath "${path}")"
    done < <(find "${export_root}" -mindepth 1 -maxdepth 1 -type f -print0)
    return 0
  fi

  for name in "${REQUESTED_NAMES[@]}"; do
    matched=0
    while IFS= read -r -d '' path; do
      matched=1
      add_target "${path}" "file" "导出包" "$(repo_relpath "${path}")"
    done < <(find "${export_root}" -mindepth 1 -maxdepth 1 -type f -name "${name}-*" -print0)
    if (( ! matched )); then
      SKIPPED_NOTES+=("未找到实例 ${name} 对应的导出包")
    fi
  done
}

collect_snapshot_targets() {
  local snapshot_root="${REPO_ROOT}/.andvm/snapshots" path="" name=""
  [[ -d "${snapshot_root}" ]] || return 0

  if (( ${#REQUESTED_NAMES[@]} == 0 )); then
    while IFS= read -r -d '' path; do
      add_target "${path}" "dir" "快照目录" "$(repo_relpath "${path}")"
    done < <(find "${snapshot_root}" -mindepth 1 -maxdepth 1 -type d -print0)
    return 0
  fi

  for name in "${REQUESTED_NAMES[@]}"; do
    path="${snapshot_root}/${name}"
    if [[ -d "${path}" ]]; then
      add_target "${path}" "dir" "快照目录" "$(repo_relpath "${path}")"
    else
      SKIPPED_NOTES+=("未找到实例 ${name} 对应的快照目录")
    fi
  done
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

CLEAN_ISO=0
CLEAN_EXPORTS=0
CLEAN_SNAPSHOTS=0
ASSUME_YES=0
declare -a REQUESTED_NAMES=()

while (( $# > 0 )); do
  case "${1}" in
    --iso|--images)
      CLEAN_ISO=1
      ;;
    --exports)
      CLEAN_EXPORTS=1
      ;;
    --snapshots)
      CLEAN_SNAPSHOTS=1
      ;;
    -y|--yes)
      ASSUME_YES=1
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    -*)
      echo "未知参数: ${1}" >&2
      usage >&2
      exit 1
      ;;
    *)
      REQUESTED_NAMES+=("${1}")
      ;;
  esac
  shift
done

if (( ! CLEAN_ISO && ! CLEAN_EXPORTS && ! CLEAN_SNAPSHOTS )); then
  CLEAN_ISO=1
  CLEAN_EXPORTS=1
  CLEAN_SNAPSHOTS=1
fi

declare -a TARGET_PATHS=()
declare -a TARGET_TYPES=()
declare -a TARGET_CATEGORIES=()
declare -a TARGET_DETAILS=()
declare -a SKIPPED_NOTES=()
declare -A SEEN_TARGETS=()

(( CLEAN_ISO )) && collect_iso_targets
(( CLEAN_EXPORTS )) && collect_export_targets
(( CLEAN_SNAPSHOTS )) && collect_snapshot_targets

if (( ${#TARGET_PATHS[@]} == 0 )); then
  echo "没有找到可删除的 iso / exports / snapshots 内容。"
  if (( ${#SKIPPED_NOTES[@]} > 0 )); then
    printf '%s\n' "${SKIPPED_NOTES[@]}"
  fi
  exit 0
fi

echo "计划删除:"
for idx in "${!TARGET_PATHS[@]}"; do
  echo "  * [${TARGET_CATEGORIES[$idx]}] ${TARGET_DETAILS[$idx]}"
done
if (( ${#SKIPPED_NOTES[@]} > 0 )); then
  echo "补充说明:"
  printf '  - %s\n' "${SKIPPED_NOTES[@]}"
fi

confirm_or_abort

deleted_count=0
for idx in "${!TARGET_PATHS[@]}"; do
  case "${TARGET_TYPES[$idx]}" in
    file)
      rm -f -- "${TARGET_PATHS[$idx]}"
      ;;
    dir)
      rm -rf -- "${TARGET_PATHS[$idx]}"
      ;;
  esac
  deleted_count=$(( deleted_count + 1 ))
  echo "[ok] 已删除 [${TARGET_CATEGORIES[$idx]}] ${TARGET_DETAILS[$idx]}"
done

echo "清理完成：共删除 ${deleted_count} 项。"

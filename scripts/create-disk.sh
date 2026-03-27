#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

load_config "${1:-}"
ensure_runtime_dirs

if [[ -f "${DISK_IMAGE_ABS}" ]]; then
  echo "磁盘已存在: ${DISK_IMAGE_ABS}"
  exit 0
fi

create_disk_if_missing
echo "磁盘已创建: ${DISK_IMAGE_ABS}"


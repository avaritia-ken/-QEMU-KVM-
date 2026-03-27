#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

load_config "${1:-}"

if ! have_cmd adb; then
  echo "未找到 adb" >&2
  exit 1
fi

if ! bool_enabled "${ADB_FORWARD_ENABLED}"; then
  echo "当前配置未启用 ADB 转发。" >&2
  exit 1
fi

echo "尝试连接 adb -> 127.0.0.1:${ADB_HOST_PORT}"
adb connect "127.0.0.1:${ADB_HOST_PORT}"

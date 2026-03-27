#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

load_config "${1:-}"
ensure_runtime_dirs
require_qemu
create_disk_if_missing
compose_qemu_cmd "run" "c"

echo "启动已安装系统..."
echo "客户机系统: ${GUEST_OS_FAMILY} / ${GUEST_OS_VARIANT}"
echo "显示方式: ${DISPLAY_HINT}"
print_resource_policy_summary
if bool_enabled "${ADB_FORWARD_ENABLED}"; then
  echo "ADB 转发: 127.0.0.1:${ADB_HOST_PORT} -> guest:${ADB_GUEST_PORT}"
else
  echo "ADB 转发: 已关闭"
fi
[[ -n "${HOST_FORWARD_TCP}" ]] && echo "额外端口转发: ${HOST_FORWARD_TCP}"

exec "${QEMU_CMD[@]}"

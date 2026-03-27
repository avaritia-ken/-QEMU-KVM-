#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

load_config "${1:-}"
ensure_runtime_dirs
require_qemu
create_disk_if_missing
compose_qemu_cmd "auto" "dc"

echo "一键启动虚拟机..."
echo "客户机系统: ${GUEST_OS_FAMILY} / ${GUEST_OS_VARIANT}"
if [[ -n "${INSTALL_MEDIA_ABS}" ]]; then
  echo "安装镜像: ${INSTALL_MEDIA_ABS} (${INSTALL_MEDIA_KIND:-cdrom})"
fi
echo "显示方式: ${DISPLAY_HINT}"
echo "虚拟硬件: ${VIRTUAL_HW_PROFILE} (${BOOT_FIRMWARE})"
print_resource_policy_summary
if bool_enabled "${ADB_FORWARD_ENABLED}"; then
  echo "ADB 转发: 127.0.0.1:${ADB_HOST_PORT} -> guest:${ADB_GUEST_PORT}"
else
  echo "ADB 转发: 已关闭"
fi
[[ -n "${HOST_FORWARD_TCP}" ]] && echo "额外端口转发: ${HOST_FORWARD_TCP}"
if [[ -n "${INSTALL_MEDIA_ABS}" ]]; then
  echo "启动策略: 已附带安装镜像；若系统尚未安装或需要维护，可继续从安装镜像启动。"
else
  echo "启动策略: 仅从硬盘启动。"
fi
if [[ "${GUEST_OS_FAMILY}" == "windows" ]]; then
  if [[ -n "${WINDOWS_VIRTIO_ISO_ABS}" && -f "${WINDOWS_VIRTIO_ISO_ABS}" ]]; then
    echo "Windows VirtIO 驱动盘: ${WINDOWS_VIRTIO_ISO_ABS}"
  else
    echo "Windows VirtIO 驱动盘: 未找到，若使用 VirtIO 磁盘请先把 virtio-win*.iso 放到 iso/ 目录"
  fi
fi

exec "${QEMU_CMD[@]}"

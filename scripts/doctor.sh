#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

load_config "${1:-}"
ensure_runtime_dirs
pick_display_args
apply_runtime_resource_policy

echo "== Host =="
uname -a
echo

echo "== VM Config =="
print_vm_summary
echo

echo "== Checks =="
if have_cmd "${QEMU_BIN}"; then
  echo "[ok] QEMU: $(command -v "${QEMU_BIN}")"
else
  echo "[x] 缺少 ${QEMU_BIN}"
fi

if have_cmd qemu-img; then
  echo "[ok] qemu-img: $(command -v qemu-img)"
else
  echo "[warn] qemu-img 未安装，将使用 truncate 创建 raw sparse disk"
fi

if kvm_usable; then
  echo "[ok] /dev/kvm 可用"
elif [[ -e /dev/kvm ]]; then
  echo "[warn] /dev/kvm 存在但当前环境不可用，将退回 TCG"
else
  echo "[warn] /dev/kvm 不可用，将退回 TCG"
fi

if have_cmd adb; then
  echo "[ok] adb: $(command -v adb)"
else
  echo "[warn] adb 不在 PATH 中"
fi

if [[ -n "${INSTALL_MEDIA_ABS}" && -f "${INSTALL_MEDIA_ABS}" ]]; then
  echo "[ok] 安装镜像已存在: ${INSTALL_MEDIA_ABS} (${INSTALL_MEDIA_KIND:-cdrom})"
  if [[ -n "${INSTALL_MEDIA_SHA1:-}" ]] && have_cmd sha1sum; then
    actual_sha1="$(sha1sum "${INSTALL_MEDIA_ABS}" | awk '{print $1}')"
    if [[ "${actual_sha1}" == "${INSTALL_MEDIA_SHA1}" ]]; then
      echo "[ok] SHA1 校验通过"
    else
      echo "[warn] SHA1 不匹配: ${actual_sha1}"
    fi
  fi
else
  if [[ -n "${INSTALL_MEDIA_ABS}" ]]; then
    echo "[warn] 安装镜像不存在: ${INSTALL_MEDIA_ABS}"
  else
    echo "[info] 当前未配置安装镜像"
  fi
  if [[ "${GUEST_OS_FAMILY}" == "android" ]]; then
    echo "       运行 ./scripts/download-android-x86.sh 或 make download 下载 Android ISO"
  fi
fi

if [[ -f "${DISK_IMAGE_ABS}" ]]; then
  echo "[ok] 磁盘已存在: ${DISK_IMAGE_ABS}"
else
  echo "[info] 磁盘尚未创建，运行 make disk"
fi

echo "[info] 显示方式: ${DISPLAY_HINT}"
echo "[info] 加速模式: ${ACCEL_MODE}"
print_resource_policy_summary
if bool_enabled "${ADB_FORWARD_ENABLED}"; then
  echo "[info] ADB 端口转发: 127.0.0.1:${ADB_HOST_PORT} -> guest:${ADB_GUEST_PORT}"
fi
if [[ -n "${HOST_FORWARD_TCP}" ]]; then
  echo "[info] 额外 TCP 转发: ${HOST_FORWARD_TCP}"
fi

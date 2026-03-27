#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
DEFAULT_CONFIG="${ROOT_DIR}/configs/default.env"
BASE_CONFIG="${ROOT_DIR}/configs/android-x86.env"
INSTANCES_DIR="${ROOT_DIR}/configs/instances"

CONFIG_PATH="${DEFAULT_CONFIG}"
CONFIG_DESC="configs/default.env"
if [[ ! -f "${CONFIG_PATH}" ]]; then
  mapfile -t INSTANCE_CONFIGS < <(find "${INSTANCES_DIR}" -maxdepth 1 -type f -name '*.env' 2>/dev/null | sort)
  if [[ "${#INSTANCE_CONFIGS[@]}" -eq 1 ]]; then
    CONFIG_PATH="${INSTANCE_CONFIGS[0]}"
    CONFIG_DESC="${CONFIG_PATH#${ROOT_DIR}/}"
  else
    CONFIG_PATH="${BASE_CONFIG}"
    CONFIG_DESC="configs/android-x86.env"
  fi
fi

# shellcheck disable=SC1090
source "${CONFIG_PATH}"

ISO_PATH="${INSTALL_ISO_PATH:-${ANDROID_ISO_PATH:-}}"
if [[ -z "${ISO_PATH}" ]]; then
  echo "未配置安装镜像路径: ${CONFIG_PATH}" >&2
  exit 1
fi
if [[ "${ISO_PATH}" = /* ]]; then
  ISO_ABS_PATH="${ISO_PATH}"
else
  ISO_ABS_PATH="${ROOT_DIR}/${ISO_PATH}"
fi

echo "== and_vm 一键启动 =="
if [[ "${CONFIG_PATH}" != "${DEFAULT_CONFIG}" ]]; then
  echo "[0/3] 未发现默认实例配置，回退使用 ${CONFIG_DESC}"
fi

if [[ ! -f "${ISO_ABS_PATH}" ]]; then
  echo "[1/3] 未发现 Android ISO，开始自动下载..."
  if ! "${ROOT_DIR}/scripts/download-android-x86.sh" "${CONFIG_PATH}"; then
    cat <<EOF

自动下载失败。

请手动把官方 ISO 放到：
  ${ISO_ABS_PATH}

参考地址：
  https://mirrors.cernet.edu.cn/os/Android-x86
  https://mirror.nju.edu.cn/osdn/android-x86/71931/android-x86_64-9.0-r2.iso
  https://mirrors.bfsu.edu.cn/osdn/android-x86/71931/android-x86_64-9.0-r2.iso
  https://mirrors.tuna.tsinghua.edu.cn/osdn/android-x86/71931/android-x86_64-9.0-r2.iso
  https://www.android-x86.org/releases/releasenote-9-0-r2.html
  https://sourceforge.net/projects/android-x86/files/Release%209.0/android-x86_64-9.0-r2.iso/download

然后重新执行：
  sh start.sh
EOF
    exit 1
  fi
else
  echo "[1/3] Android ISO 已存在"
fi

echo "[2/3] 准备虚拟磁盘..."
"${ROOT_DIR}/scripts/create-disk.sh" "${CONFIG_PATH}"

echo "[3/3] 启动虚拟机..."
exec "${ROOT_DIR}/scripts/run-auto.sh" "${CONFIG_PATH}"

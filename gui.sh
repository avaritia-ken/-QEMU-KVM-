#!/usr/bin/env bash
if [ -z "${BASH_VERSION:-}" ]; then
  exec bash "$0" "$@"
fi

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")" && pwd)"
APP_DIR="${ROOT_DIR}/apps/desktop-qt"
BUILD_DIR="${ROOT_DIR}/.build/desktop-qt"
PRO_FILE="${APP_DIR}/and_vm_qt.pro"

pick_qmake() {
  if command -v qmake6 >/dev/null 2>&1; then
    command -v qmake6
    return
  fi
  if command -v qmake >/dev/null 2>&1; then
    command -v qmake
    return
  fi
  if [ -x "/home/avaritia/anaconda3/bin/qmake" ]; then
    printf '%s\n' "/home/avaritia/anaconda3/bin/qmake"
    return
  fi
  return 1
}

QMAKE_BIN="$(pick_qmake || true)"
if [ -z "${QMAKE_BIN}" ]; then
  echo "未找到 qmake/qmake6，无法构建 Qt 桌面端。" >&2
  exit 1
fi

QT_ROOT="$(cd "$(dirname "${QMAKE_BIN}")/.." && pwd)"
export QT_PLUGIN_PATH="${QT_ROOT}/plugins${QT_PLUGIN_PATH:+:${QT_PLUGIN_PATH}}"
export QT_QPA_PLATFORM_PLUGIN_PATH="${QT_ROOT}/plugins/platforms"
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-xcb}"

mkdir -p "${BUILD_DIR}"

echo "使用 qmake: ${QMAKE_BIN}"
echo "构建目录: ${BUILD_DIR}"

"${QMAKE_BIN}" "${PRO_FILE}" -o "${BUILD_DIR}/Makefile"
make -C "${BUILD_DIR}" -j"$(nproc)"

exec "${BUILD_DIR}/and_vm_qt"

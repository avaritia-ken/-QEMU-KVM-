#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

load_config "${1:-}"
ensure_runtime_dirs
pick_display_args

echo "== VM Status =="
print_vm_summary
echo

if [[ -f "${INSTANCE_META_ABS}" ]]; then
  echo "== Instance Meta =="
  cat "${INSTANCE_META_ABS}"
  echo
fi

runtime_state="$(instance_runtime_state)"
if pid="$(instance_pid_if_running)"; then
  if [[ "${runtime_state}" == "suspended" ]]; then
    echo "[warn] QEMU 已挂起，PID=${pid}"
  else
    echo "[ok] QEMU 正在运行，PID=${pid}"
  fi
  # shellcheck disable=SC2086
  read -r cpu_percent rss_kib vsz_kib threads elapsed <<<"$(ps -p "${pid}" -o %cpu= -o rss= -o vsz= -o nlwp= -o etime= 2>/dev/null || true)"
  echo "[info] 运行状态: ${runtime_state}"
  echo "[info] CPU: ${cpu_percent:-0}%"
  echo "[info] RSS: ${rss_kib:-0} KiB"
  echo "[info] VSZ: ${vsz_kib:-0} KiB"
  echo "[info] 线程数: ${threads:-0}"
  echo "[info] 已运行: ${elapsed:--}"
else
  echo "[info] 未发现运行中的 QEMU 进程"
fi

if bool_enabled "${QMP_ENABLED}"; then
  if [[ -S "${QMP_SOCKET_ABS}" ]]; then
    echo "[ok] QMP socket: ${QMP_SOCKET_ABS}"
  else
    echo "[info] QMP socket 不存在"
  fi
else
  echo "[info] QMP 已禁用"
fi

if bool_enabled "${GUEST_AGENT_ENABLED}"; then
  if [[ -S "${GUEST_AGENT_SOCKET_ABS}" ]]; then
    echo "[ok] Guest Agent socket: ${GUEST_AGENT_SOCKET_ABS}"
  else
    echo "[info] Guest Agent socket 未就绪: ${GUEST_AGENT_SOCKET_ABS}"
  fi
else
  echo "[info] Guest Agent 已禁用"
fi

if [[ -f "${SERIAL_LOG_ABS}" ]]; then
  echo "[ok] Serial log: ${SERIAL_LOG_ABS}"
else
  echo "[info] Serial log 不存在"
fi

if [[ -f "${LAST_LAUNCH_SCRIPT_ABS}" ]]; then
  echo "[ok] 上次启动命令: ${LAST_LAUNCH_SCRIPT_ABS}"
fi

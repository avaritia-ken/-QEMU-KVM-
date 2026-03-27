#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
# shellcheck disable=SC1091
source "${SCRIPT_DIR}/common.sh"

load_config "${1:-}"
ensure_runtime_dirs

tmp_path="${ANDROID_ISO_ABS}.part"

if [[ -f "${ANDROID_ISO_ABS}" ]]; then
  if have_cmd sha1sum; then
    actual_sha1="$(sha1sum "${ANDROID_ISO_ABS}" | awk '{print $1}')"
    if [[ "${actual_sha1}" == "${ANDROID_ISO_SHA1}" ]]; then
      echo "ISO 已存在且校验通过: ${ANDROID_ISO_ABS}"
      exit 0
    fi
    echo "现有 ISO 校验失败，将重新下载。"
  else
    echo "ISO 已存在: ${ANDROID_ISO_ABS}"
    exit 0
  fi
fi

echo "开始下载 Android-x86 ISO..."
echo "保存位置: ${ANDROID_ISO_ABS}"

rm -f "${tmp_path}"

download_ok=0
urls=("${ANDROID_ISO_URL}")

if [[ -n "${ANDROID_ISO_MIRRORS:-}" ]]; then
  while IFS= read -r line; do
    [[ -z "${line}" ]] && continue
    urls+=("${line}")
  done <<< "${ANDROID_ISO_MIRRORS}"
fi

download_with_url() {
  local url="$1"
  echo "尝试镜像: ${url}"

  if have_cmd curl; then
    curl -L --fail --silent --show-error --output "${tmp_path}" "${url}"
  elif have_cmd wget; then
    wget -O "${tmp_path}" "${url}"
  else
    echo "缺少 curl/wget，无法下载。" >&2
    return 127
  fi
}

for url in "${urls[@]}"; do
  [[ -z "${url}" ]] && continue
  rm -f "${tmp_path}"
  if download_with_url "${url}"; then
    download_ok=1
    break
  fi
done

if [[ "${download_ok}" -ne 1 ]]; then
  rm -f "${tmp_path}"
  echo "下载失败：所有已配置镜像都不可用，可能是网络或 DNS 问题。" >&2
  exit 1
fi

if [[ ! -s "${tmp_path}" ]]; then
  rm -f "${tmp_path}"
  echo "下载失败：镜像文件为空。" >&2
  exit 1
fi

mv "${tmp_path}" "${ANDROID_ISO_ABS}"

if have_cmd sha1sum; then
  actual_sha1="$(sha1sum "${ANDROID_ISO_ABS}" | awk '{print $1}')"
  if [[ "${actual_sha1}" != "${ANDROID_ISO_SHA1}" ]]; then
    echo "SHA1 校验失败: ${actual_sha1}" >&2
    exit 1
  fi
fi

echo "下载完成: ${ANDROID_ISO_ABS}"
echo "已自动保存到 iso 文件夹。"

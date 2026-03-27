#!/usr/bin/env bash
set -euo pipefail
shopt -s nullglob

TARGET_DIR="."

usage() {
  cat <<'USAGE'
Usage:
  ./scripts/check-open-source.sh [--path DIR]

Description:
  Validate whether a repo (or exported public snapshot) is ready for GitHub publishing.
USAGE
}

while (( $# > 0 )); do
  case "${1}" in
    --path)
      TARGET_DIR="${2:-}"
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown argument: ${1}" >&2
      usage >&2
      exit 1
      ;;
  esac
  shift
done

TARGET_DIR="$(realpath -m "${TARGET_DIR}")"
[[ -d "${TARGET_DIR}" ]] || { echo "Path does not exist: ${TARGET_DIR}" >&2; exit 1; }

fail=0
warn=0

ok() { echo "[ok] $*"; }
warnf() { echo "[warn] $*"; warn=$((warn+1)); }
failf() { echo "[fail] $*"; fail=$((fail+1)); }

check_exists() {
  local path="$1" label="$2"
  if [[ -e "${TARGET_DIR}/${path}" ]]; then ok "${label}"; else failf "Missing ${label}: ${path}"; fi
}

check_exists "README.md" "README.md exists"
check_exists "README.en.md" "README.en.md exists"
check_exists "LICENSE" "LICENSE exists"
check_exists "docs/assets" "docs/assets exists"
check_exists ".gitignore" ".gitignore exists"

if [[ -f "${TARGET_DIR}/README.md" ]]; then
  if grep -q '^# OmniVM$' "${TARGET_DIR}/README.md"; then ok 'README.md title is OmniVM'; else failf 'README.md title is not "# OmniVM"'; fi
fi
if [[ -f "${TARGET_DIR}/README.en.md" ]]; then
  if grep -q '^# OmniVM$' "${TARGET_DIR}/README.en.md"; then ok 'README.en.md title is OmniVM'; else failf 'README.en.md title is not "# OmniVM"'; fi
fi

assets_count=$(find "${TARGET_DIR}/docs/assets" -maxdepth 1 -type f 2>/dev/null | wc -l | tr -d ' ')
if [[ "${assets_count}" =~ ^[0-9]+$ ]] && (( assets_count > 0 )); then
  ok "docs/assets has ${assets_count} file(s)"
else
  failf 'docs/assets has no screenshot files'
fi

if [[ -f "${TARGET_DIR}/.gitignore" ]]; then
  for rule in '/.andvm' '/.build' '/docs/p' '/iso/*.iso' '/.publish' '/configs/default.env' '/configs/instances/*.env'; do
    if grep -Fxq "${rule}" "${TARGET_DIR}/.gitignore"; then
      ok ".gitignore contains ${rule}"
    else
      warnf ".gitignore missing recommended rule: ${rule}"
    fi
  done
fi

for bad_dir in .andvm .build docs/p; do
  if [[ -e "${TARGET_DIR}/${bad_dir}" ]]; then
    warnf "Found directory that is usually excluded from public snapshots: ${bad_dir}"
  fi
done

for private_config in configs/default.env configs/instances/*.env; do
  if compgen -G "${TARGET_DIR}/${private_config}" >/dev/null; then
    warnf "Found local config that is usually private: ${private_config}"
  fi
done

found_large=0
while IFS= read -r -d '' file; do
  warnf "Found large local media file still present: ${file#${TARGET_DIR}/}"
  found_large=1
done < <(find "${TARGET_DIR}/iso" -maxdepth 1 -type f \( -iname '*.iso' -o -iname '*.img' -o -iname '*.qcow2' -o -iname '*.qcow' -o -iname '*.raw' -o -iname '*.vmdk' -o -iname '*.vdi' -o -iname '*.vhd' -o -iname '*.vhdx' -o -iname '*.zip' -o -iname '*.7z' -o -iname '*.xz' -o -iname '*.gz' \) -print0 2>/dev/null)
if (( ! found_large )); then
  ok 'No large local media files detected under iso/'
fi

echo
echo "Summary: ${fail} fail, ${warn} warn"
if (( fail > 0 )); then
  exit 1
fi

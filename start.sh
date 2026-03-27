#!/bin/sh
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ "$#" -gt 0 ]; then
  exec bash "${ROOT_DIR}/vm.sh" up "$1"
fi
exec bash "${ROOT_DIR}/run.sh"

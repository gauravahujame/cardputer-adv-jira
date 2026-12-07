#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
[[ $# -eq 1 ]] || { echo 'Usage: scripts/monitor.sh PORT' >&2; exit 2; }
if [[ -x .venv/bin/pio ]]; then exec .venv/bin/pio device monitor -p "$1" -b 115200; fi
echo 'Bootstrap PlatformIO first' >&2
exit 2

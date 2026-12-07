#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
if [[ -x .venv/bin/pio ]]; then
  .venv/bin/pio run -e cardputer-adv
elif command -v pio >/dev/null; then
  pio run -e cardputer-adv
else
  echo 'PlatformIO missing: run scripts/bootstrap.sh on a network-enabled host.' >&2
  exit 2
fi

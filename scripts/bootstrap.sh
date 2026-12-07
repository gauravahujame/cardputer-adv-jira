#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
python3 -m venv .venv
.venv/bin/python -m pip install --disable-pip-version-check 'platformio==6.1.18'
.venv/bin/pio pkg install -e cardputer-adv
echo 'Toolchain ready. Run scripts/build.sh.'

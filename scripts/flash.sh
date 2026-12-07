#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PLATFORMIO_CORE_DIR="$PWD/.pio-core"
if [[ $# -ne 3 || "$3" != '--confirm-overwrite' ]]; then
  echo 'Usage: scripts/flash.sh PORT dist/cardputer-adv-standalone.bin --confirm-overwrite' >&2
  echo 'Standalone flashing replaces bootloader, partition table and app; back up data first.' >&2
  exit 2
fi
port="$1"
image="$2"
[[ "$image" == 'dist/cardputer-adv-standalone.bin' ]] || { echo 'Only the verified standalone artifact may be flashed' >&2; exit 2; }
[[ -f "$image" ]] || { echo 'Image missing' >&2; exit 2; }
python3 scripts/release.py verify
if [[ -x .venv/bin/pio ]]; then
  esptool="$PLATFORMIO_CORE_DIR/packages/tool-esptoolpy/esptool.py"
  [[ -f "$esptool" ]] || { echo 'esptool missing' >&2; exit 2; }
  .venv/bin/python "$esptool" --chip esp32s3 --port "$port" write_flash 0x0 "$image"
else
  echo 'Bootstrap PlatformIO first' >&2
  exit 2
fi

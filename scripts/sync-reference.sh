#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p reference/upstream reference/datasheets
while read -r name url commit branch; do
  [[ -z "$name" || "$name" == \#* ]] && continue
  path="reference/upstream/$name"
  if [[ ! -d "$path/.git" ]]; then git clone --filter=blob:none "$url" "$path"; fi
  git -C "$path" fetch origin "$commit"
  git -C "$path" checkout --detach "$commit"
  [[ "$(git -C "$path" rev-parse HEAD)" == "$commit" ]]
done < reference/upstream.lock
curl -L --fail --retry 3 -o reference/datasheets/Cardputer-ADV-schematic.pdf 'https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1178/Sch_M5CardputerAdv_v1.0_2025_06_20_17_19_58.pdf'
curl -L --fail --retry 3 -o reference/datasheets/Stamp-S3A-schematic.pdf 'https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1150/Sch_StampS3_v0.3.3.pdf'
curl -L --fail --retry 3 -o reference/datasheets/ESP32-S3-datasheet.pdf 'https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf'
curl -L --fail --retry 3 -o reference/datasheets/BMI270-datasheet.pdf 'https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.PDF'
curl -L --fail --retry 3 -o reference/datasheets/TCA8418-datasheet.pdf 'https://www.ti.com/lit/ds/symlink/tca8418.pdf'
file reference/datasheets/*.pdf
cd reference/datasheets
shasum -a 256 -c SHA256SUMS

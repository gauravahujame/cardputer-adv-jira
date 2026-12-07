# Source registry

Verified against published pages and local source on 2026-12-07. `scripts/sync-reference.sh` reconstructs the offline copies. Commit IDs are immutable pins, not release tags.

| Source | URL | Version / commit | Use |
|---|---|---|---|
| Cardputer ADV product and pin map | https://docs.m5stack.com/en/core/Cardputer-Adv | page checked 2026-12-07 | specifications, revision table, GPIO |
| ADV schematic | https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1178/Sch_M5CardputerAdv_v1.0_2025_06_20_17_19_58.pdf | v1.0, 2025-06-20 | hardware wiring |
| Stamp S3A schematic | https://m5stack-doc.oss-cn-shenzhen.aliyuncs.com/1150/Sch_StampS3_v0.3.3.pdf | v0.3.3 | MCU module |
| ESP32-S3 datasheet | https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf | v2.0 | silicon and flash |
| BMI270 datasheet | https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmi270-ds000.PDF | BST-BMI270-DS000-08 | IMU |
| TCA8418 datasheet | https://www.ti.com/lit/ds/symlink/tca8418.pdf | Rev. G | keyboard expander |
| M5Cardputer | https://github.com/m5stack/M5Cardputer | bf64d3178ab43928fa02365fbe3937cec99716ad (library 1.1.1) | keyboard and board wrapper |
| M5Unified | https://github.com/m5stack/M5Unified | fb20bf98cf73416bf15e004cd4b2237972900f7d (library 0.3.1) | power, audio, IMU |
| M5GFX | https://github.com/m5stack/M5GFX | 504242a08f9f0518455596316cd83e92c66aeb10 (library 0.3.1) | display detection |
| Official ADV demo | https://github.com/m5stack/M5Cardputer-UserDemo/tree/CardputerADV | 9d7190317d49ff87fa98db345b049ed77c5a1780 | ADV reference implementation |
| M5Launcher | https://github.com/bmorcelli/Launcher | a36e7439b87489bc7b5afaddd69ff7f00cbea1ae | launcher compatibility research |
| M5Apps | https://github.com/d4rkmen/M5Apps | e35868a3ae9d5799f95531031b7e5bb5fa9b37b4 | separate installer behavior |
| PlatformIO ADV recipe | https://docs.m5stack.com/en/core/Cardputer-Adv | espressif32 6.7.0 | build recipe |
| PlatformIO ESP32 board | https://docs.platformio.org/en/latest/boards/espressif32/esp32-s3-devkitc-1.html | checked 2026-12-07 | board base, 8 MB / no PSRAM |
| PlatformIO platform pinning | https://docs.platformio.org/en/latest/projectconf/sections/env/options/platform/platform.html | checked 2026-12-07 | exact version syntax |
| Arduino ESP32 | https://docs.espressif.com/projects/arduino-esp32/en/latest/ | PlatformIO package 3.20016.0 (Arduino core 2.0.16), confirmed installed 2026-12-07 | Wi-Fi and SPI APIs |
| IRremote (unused transitive dependency) | https://github.com/Arduino-IRremote/Arduino-IRremote | 4.7.1 | pinned to satisfy M5Cardputer manifest |
| ESP32-S3 TRM / datasheet | https://www.espressif.com/en/support/documents/technical-documents | current page checked 2026-12-07 | silicon reference |
| Espressif partition tables | https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/partition-tables.html | checked 2026-12-07 | table offset and sector size |

The product page changed the stated battery capacity from 1750 to 1500 mAh on 2026-07-13; keep capacity out of runtime logic. The checkouts under `reference/upstream/` were present locally and their HEAD IDs were verified. Five official PDFs are stored in `reference/datasheets/` with SHA-256 hashes in `SHA256SUMS`.

---
name: firmware-packaging
description: Generate, inspect and validate Cardputer ADV application binaries, merged firmware images and launcher-compatible release packages.
---

# ADV firmware packaging

1. Read `docs/partition-tables.md` and `docs/firmware-compatibility.md`. Run `scripts/build.sh`; require `.pio/build/cardputer-adv/{firmware,bootloader,partitions}.bin` and the matching PlatformIO packages.
2. Run `scripts/package.sh`. The release script parses the built partition binary, compares it to `partitions.csv`, checks the app size, and merges the bootloader, table, OTA initialization and app using `build-layout.json` captured from PlatformIO.
3. Run `scripts/verify.sh` and `(cd dist && shasum -a 256 -c SHA256SUMS)`. Inspect `dist/manifest.json` and `dist/INSTALL.md` for target, offsets, sizes and checksums. A release is complete only when both artifacts verify.
4. Treat `cardputer-adv-app.bin` as an app-partition image and `cardputer-adv-standalone.bin` as a direct-flash image at zero. Review `reference/upstream/M5Launcher` and `reference/upstream/M5Apps` separately before claiming installer compatibility. This starter has no flash filesystem image.

Physical flashing requires explicit authorization; a merged image overwrites boot and partition data.

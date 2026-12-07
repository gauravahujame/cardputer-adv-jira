# Validation status (2026-12-07)

**Verified source facts:** Cardputer ADV product pin map and revision comparison were checked against the official M5Stack product page. `scripts/sync-reference.sh` succeeded; the six upstream checkouts match `reference/upstream.lock`, and five official PDFs pass SHA-256 verification.

**Automated validation:** PlatformIO Core 6.1.18, platform espressif32 6.7.0 and Arduino ESP32 2.0.16 installed. `scripts/build.sh` compiled successfully with the pinned M5Cardputer, M5Unified and M5GFX commits and no observed compiler warnings. PlatformIO reported 48,496 bytes RAM (14.8% of 327,680) and 1,001,001 bytes program storage (31.8% of the 3,145,728-byte app partition). `scripts/test.sh` passed both tests. `scripts/package.sh` and `scripts/verify.sh` produced and verified the application and standalone images; `shasum -a 256 -c SHA256SUMS` passed in `dist/`. Esptool reported valid application and bootloader image checksums and validation hashes. Packaging compares the built partition binary and PlatformIO's resolved flash offsets with the reviewed layout.

**Release files:** `dist/cardputer-adv-app.bin`, `dist/cardputer-adv-standalone.bin`, `dist/manifest.json`, `dist/SHA256SUMS` and `dist/INSTALL.md`. The generated app image is 1,001,360 bytes; the merged image is 1,066,896 bytes. These build outputs are ignored by Git and can be regenerated with `scripts/package.sh`.

**Repository:** Git was initialized on `main`. All five repository-scoped skills are present, including `firmware-build`.

**Physical tests pending:** display orientation and text, all keys, battery ADC, SD insertion, asynchronous Wi-Fi scan, speaker/jack, BMI270 readings and hardware board detection. No physical device was flashed.

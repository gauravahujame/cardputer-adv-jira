# Cardputer ADV agent rules

Target only M5Stack Cardputer ADV (ESP32-S3FN8, 8 MB flash). Start with `docs/hardware.md` and `docs/sources.md`; read the relevant subsystem note before editing. Verify facts against ADV schematics, pinned library source, then official M5Stack/Espressif documentation. Never infer compatibility from Cardputer v1/v1.1/Zero.

Use M5Cardputer, M5Unified and M5GFX abstractions before raw GPIO. Keep input and display responsive; bound work and memory, avoid credentials, and handle missing SD, Wi-Fi and sensors. Keep peripheral polling and rendering in separate functions; extract modules when reused.

Use the available `.agents/skills/` workflows and `docs/firmware-build.md` as appropriate. After code changes run `scripts/build.sh`, review warnings and memory, then `scripts/test.sh`. For releases run `scripts/package.sh` and `scripts/verify.sh`. Derive offsets and size limits from the built partition table and metadata. Identify app-only, standalone and launcher artifacts separately.

Never erase or flash a physical device without explicit user authorization. Do not overwrite persistent data without explaining the impact. Record unverified assumptions and hardware tests still needed; compilation is not physical validation.

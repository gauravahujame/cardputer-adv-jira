---
name: firmware-build
description: Bootstrap, compile, test and inspect the pinned Cardputer ADV PlatformIO build.
---

# ADV firmware build

1. Read `docs/hardware.md`, `docs/sources.md`, `docs/firmware-build.md` and `platformio.ini`. Run `scripts/bootstrap.sh` if `.venv/bin/pio` or `.pio-core` is missing; stop on dependency resolution errors and inspect the pinned upstream sources.
2. Run `scripts/build.sh`. Require a successful `cardputer-adv` environment build and review every warning plus the reported RAM and flash utilization. Compare `.pio/build/cardputer-adv/firmware.bin` with the app size in `partitions.csv`.
3. Run `scripts/test.sh`. For a release, run `scripts/package.sh` and `scripts/verify.sh`; verify `dist/manifest.json` records the same partition offsets and image sizes as the built artifacts.
4. Record build status, warnings, utilization and pending physical ADV tests. Compilation alone does not validate peripherals. Never flash automatically.

---
name: cardputer-development
description: Develop or modify firmware for M5Stack Cardputer ADV, including hardware peripherals, keyboard, display, audio, sensors, networking and storage.
---

# Cardputer ADV development

1. Read `AGENTS.md`, `docs/hardware.md`, `docs/sources.md`, then the subsystem note under `docs/`. Check each required pin against `docs/pinout.md` and the stored ADV schematic. Finish with a list of verified interfaces and unresolved facts.
2. Inspect the pinned implementation before calling an API: `reference/upstream/M5Cardputer/src/`, `reference/upstream/M5Unified/src/`, and `reference/upstream/M5GFX/src/`. For ADV-specific behavior, inspect `reference/upstream/UserDemo/main/hal/`. Confirm `M5.getBoard()` selects `board_M5CardputerADV` for keyboard and display behavior.
3. Implement through M5Cardputer/M5Unified/M5GFX first. Keep input polling in `loop()`, network scans asynchronous, and absent SD/sensors nonfatal. Use direct GPIO only after tracing the abstraction and shared bus. The output must run without PSRAM or credentials.
4. Run `scripts/build.sh` and `scripts/test.sh`; inspect warnings and RAM/flash use. For a release run `scripts/package.sh` and `scripts/verify.sh`. Record physical ADV tests separately; never flash without authorization.

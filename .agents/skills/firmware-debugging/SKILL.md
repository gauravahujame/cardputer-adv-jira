---
name: firmware-debugging
description: Diagnose Cardputer ADV firmware crashes, boot loops, watchdog resets, peripheral failures and memory problems.
---

# ADV firmware debugging

1. Record the exact ADV hardware, artifact filename/hash, installation method, and serial log (`scripts/monitor.sh PORT`, 115200 baud). Capture the reset reason and last completed initialization message.
2. Rebuild with `scripts/build.sh` and match the ELF at `.pio/build/cardputer-adv/firmware.elf` to the flashed binary. Decode an ESP32-S3 backtrace with PlatformIO's matching `toolchain-xtensa-esp32s3` addr2line; do not use an ELF from another build.
3. Check `M5.getBoard()` against `board_M5CardputerADV`; inspect `docs/pinout.md` and pinned sources for the failing peripheral. For boot failure, compare `dist/manifest.json`, the generated partition binary and the device's installation layout. For memory failure, note heap before and after the operation.
4. Reproduce with the smallest diagnostic page or action, change one cause, rebuild and recapture the log. Report observed evidence, hypothesis and remaining hardware test separately.

Preserve NVS and SD contents during diagnosis. Flashing, erasure or formatting needs explicit authorization.

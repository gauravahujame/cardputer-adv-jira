# Build workflow

1. Read [hardware](hardware.md), [sources](sources.md), `platformio.ini` and the relevant subsystem note.
2. Run `scripts/bootstrap.sh` on a network-enabled host. It installs PlatformIO Core 6.1.18 into `.venv` and platform packages into `.pio-core`.
3. Run `scripts/build.sh` and review all warnings, RAM use and flash size. Resolve errors against the pinned library sources under `reference/upstream/`.
4. Run `scripts/test.sh`, `scripts/package.sh`, then `scripts/verify.sh`. The package step compares the generated binary partition table with `partitions.csv` and refuses an oversized app.
5. Test the binary on an actual ADV only with user authorization to flash. Record observed peripheral results separately from compilation.

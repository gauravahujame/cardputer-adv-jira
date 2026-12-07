# Partition table

`partitions.csv` is the source layout for this starter's direct-flash image: NVS, OTA metadata and two application slots. The app is deliberately small enough to leave room for OTA-style installs. `scripts/capture-layout.py` records PlatformIO's resolved flash offsets during the build. `scripts/release.py` checks those offsets and the generated binary partition table against the CSV, then uses the captured offsets for merging. A launcher may use its own dynamic layout and different app address. Never infer that `partitions.csv` will be installed when loading only an application binary.

The reviewed ESP32-S3 bootloader and partition-table addresses are recorded in `flash-layout.json`; packaging compares them to PlatformIO's resolved build environment. It fails if either layout differs from the CSV or the captured metadata is missing. See [compatibility](firmware-compatibility.md).

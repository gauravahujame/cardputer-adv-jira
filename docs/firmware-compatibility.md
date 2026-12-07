# Firmware compatibility

| Artifact | Contents | Installation |
|---|---|---|
| Application-only | ESP app image | Existing compatible app partition, including a launcher-managed slot if it fits |
| Standalone merged | Bootloader, partition table, boot metadata and app | Direct flash at address zero; replaces boot and partition data |
| Launcher package | Launcher-specific metadata and optional data images | Not produced by this starter |
| Filesystem image | Partition-specific data | Not needed or produced |

The pinned [M5Launcher source](../reference/upstream/M5Launcher/) and [launcher wiki](https://github.com/bmorcelli/Launcher/wiki/Obtaining-binaries-to-launch) support app images and merged images, but partition selection is dynamic. This project's app image has no filesystem dependency. Its ADV behavior and fit still require testing on the exact installed launcher version. [M5Apps](../reference/upstream/M5Apps/README.md) is a separate installer with single and multiple partition formats; do not label this release M5Apps-compatible without an installer test.

For direct flashing, back up user data first. The merged image includes a new partition table and can make existing data inaccessible. `scripts/flash.sh` requires explicit device and artifact arguments and an acknowledgement flag. No script formats a filesystem automatically.

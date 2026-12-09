#!/usr/bin/env python3
"""Package and verify ADV images using the checked-in flash layout and built partition CSV."""

import configparser
import csv
import hashlib
import json
import shutil
import struct
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio/build/cardputer-adv"
DIST = ROOT / "dist"


def fail(message):
    raise SystemExit(message)


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def number(value):
    return int(value.strip(), 0)


def partitions():
    result = []
    with (ROOT / "partitions.csv").open(newline="") as stream:
        for row in csv.reader(line for line in stream if not line.lstrip().startswith("#")):
            if not row or not row[0].strip():
                continue
            name, kind, subtype, offset, size = [part.strip() for part in row[:5]]
            result.append(dict(name=name, type=kind, subtype=subtype,
                               offset=number(offset), size=number(size)))
    return result


def layout():
    data = json.loads((ROOT / "flash-layout.json").read_text())
    config = configparser.ConfigParser(interpolation=None)
    config.read(ROOT / "platformio.ini")
    assert config["env:cardputer-adv"]["board_build.flash_size"] == "8MB"
    assert data["flash_size_bytes"] == 8 * 1024 * 1024
    entries = partitions()
    assert entries[0]["offset"] >= data["partition_table_offset"] + 0x1000
    for item in entries:
        assert item["offset"] + item["size"] <= data["flash_size_bytes"]
    assert all(a["offset"] + a["size"] <= b["offset"] for a, b in zip(entries, entries[1:]))
    return data, entries


def image(path):
    if not path.is_file() or path.stat().st_size < 32 or path.read_bytes()[:1] != b"\xe9":
        fail(f"Invalid ESP image: {path}")


def built_partitions(path):
    """Read the generated ESP partition binary (32-byte entries, 0x50AA magic)."""
    blob = path.read_bytes()
    found = []
    for start in range(0, len(blob), 32):
        chunk = blob[start:start + 32]
        if len(chunk) < 32 or chunk[:2] != b"\xaa\x50":
            break
        _, kind, subtype, offset, size, label, _ = struct.unpack("<HBBII16sI", chunk)
        found.append((label.split(b"\0", 1)[0].decode(), kind, subtype, offset, size))
    if not found:
        fail("Generated partition table is empty or invalid")
    return found


def make():
    config, entries = layout()
    app = next(item for item in entries if item["type"] == "app")
    captured_path = BUILD / "build-layout.json"
    if not captured_path.is_file():
        fail("Build layout missing: run scripts/build.sh")
    captured = json.loads(captured_path.read_text())
    if captured["app_offset"] != app["offset"] or captured["flash_size"] != "8MB":
        fail("PlatformIO build layout differs from project partition/flash configuration")
    extra = {Path(item["path"]).name: item for item in captured["extra_images"]}
    if set(extra) != {"bootloader.bin", "partitions.bin", "boot_app0.bin"}:
        fail(f"Unexpected PlatformIO flash images: {sorted(extra)}")
    if (extra["bootloader.bin"]["offset"] != config["bootloader_offset"] or
            extra["partitions.bin"]["offset"] != config["partition_table_offset"] or
            extra["boot_app0.bin"]["offset"] != config["boot_app0_offset"]):
        fail("PlatformIO flash offsets differ from reviewed flash-layout.json")
    built = BUILD / "firmware.bin"
    image(built)
    if built.stat().st_size > app["size"]:
        fail("Application exceeds partition")
    bootloader = Path(extra["bootloader.bin"]["path"])
    table = Path(extra["partitions.bin"]["path"])
    bootapp = Path(extra["boot_app0.bin"]["path"])
    for path in (bootloader, table, bootapp):
        if not path.is_file():
            fail(f"Required build artifact missing: {path}")
    image(bootloader)
    if table.stat().st_size > 0x1000:
        fail("Partition table overlaps application")
    generated = built_partitions(table)
    expected = [(entry["name"], 0 if entry["type"] == "app" else 1,
                 0x10 if entry["subtype"] == "ota_0" else
                 0x11 if entry["subtype"] == "ota_1" else
                 0 if entry["subtype"] == "ota" else
                 2 if entry["subtype"] == "nvs" else -1,
                 entry["offset"], entry["size"]) for entry in entries]
    if generated != expected:
        fail(f"Generated partition table differs from CSV: {generated}")
    DIST.mkdir(exist_ok=True)
    app_out = DIST / "cardputer-adv-app.bin"
    merged = DIST / "cardputer-adv-standalone.bin"
    shutil.copyfile(built, app_out)
    esptool = ROOT / ".pio-core/packages/tool-esptoolpy/esptool.py"
    tool_python = ROOT / ".venv/bin/python"
    if not esptool.is_file():
        fail(f"esptool missing: {esptool}")
    if not tool_python.is_file():
        fail(f"PlatformIO Python missing: {tool_python}")
    subprocess.run([str(tool_python), str(esptool), "--chip", config["chip"],
                    "merge_bin", "-o", str(merged), "--flash_size", "8MB",
                    hex(extra["bootloader.bin"]["offset"]), str(bootloader),
                    hex(extra["partitions.bin"]["offset"]), str(table),
                    hex(extra["boot_app0.bin"]["offset"]), str(bootapp),
                    hex(captured["app_offset"]), str(built)], check=True)
    git_result = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT,
                                capture_output=True, text=True)
    commit = git_result.stdout.strip() if git_result.returncode == 0 else None
    components = [
        {"name": name, "offset": offset, "bytes": path.stat().st_size,
         "sha256": sha256(path)}
        for name, offset, path in (
            ("bootloader", extra["bootloader.bin"]["offset"], bootloader),
            ("partition-table", extra["partitions.bin"]["offset"], table),
            ("ota-initialization", extra["boot_app0.bin"]["offset"], bootapp),
            ("application", captured["app_offset"], built),
        )
    ]
    manifest = {
        "target": "M5Stack Cardputer ADV only", "chip": config["chip"],
        "git_commit": commit, "flash_size_bytes": config["flash_size_bytes"],
        "partition_table": entries, "layout_evidence": config["evidence"],
        "build_layout": {**captured, "extra_images": [
            {"offset": item["offset"], "path": Path(item["path"]).name}
            for item in captured["extra_images"]
        ]},
        "hardware_validated": False, "launcher_validated": False,
        "merged_components": components,
        "artifacts": [
            {"file": app_out.name, "type": "application-only", "flash_offset": app["offset"],
             "bytes": app_out.stat().st_size, "sha256": sha256(app_out)},
            {"file": merged.name, "type": "standalone-merged", "flash_offset": 0,
             "bytes": merged.stat().st_size, "sha256": sha256(merged)}
        ]
    }
    (DIST / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (DIST / "SHA256SUMS").write_text("".join(f"{a['sha256']}  {a['file']}\n" for a in manifest["artifacts"]))
    (DIST / "INSTALL.md").write_text(
        "# Installation\n\nTarget: Cardputer ADV only. Back up device data first.\n\n"
        f"Application-only: install `{app_out.name}` to a compatible app partition of at least {app['size']} bytes; "
        "an existing launcher may choose a different offset. Test with that launcher before claiming support.\n\n"
        f"Standalone: flash `{merged.name}` at address 0 only after reviewing the partition change; "
        "this overwrites bootloader, partition table and application.\n"
    )
    verify()


def verify():
    config, entries = layout()
    if not (DIST / "manifest.json").is_file():
        fail("No release manifest: run scripts/package.sh after a successful build")
    manifest = json.loads((DIST / "manifest.json").read_text())
    assert manifest["chip"] == config["chip"]
    assert manifest["partition_table"] == entries
    merged = DIST / "cardputer-adv-standalone.bin"
    for component in manifest["merged_components"]:
        with merged.open("rb") as stream:
            stream.seek(component["offset"])
            data = stream.read(component["bytes"])
        assert len(data) == component["bytes"]
        assert hashlib.sha256(data).hexdigest() == component["sha256"]
    for artifact in manifest["artifacts"]:
        path = DIST / artifact["file"]
        assert path.stat().st_size == artifact["bytes"]
        assert sha256(path) == artifact["sha256"]
        if artifact["type"] == "application-only":
            image(path)
            app = next(item for item in entries if item["type"] == "app")
            assert path.stat().st_size <= app["size"]
        else:
            assert path.stat().st_size <= config["flash_size_bytes"]
    print("Release verified: checksums, image headers, partition size and flash limit")


if __name__ == "__main__":
    import sys
    if len(sys.argv) != 2 or sys.argv[1] not in ("package", "verify"):
        fail("Usage: release.py package|verify")
    (make if sys.argv[1] == "package" else verify)()

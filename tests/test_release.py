import importlib.util
import struct
import tempfile
import unittest
from pathlib import Path

spec = importlib.util.spec_from_file_location("release", Path(__file__).resolve().parents[1] / "scripts/release.py")
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)


class LayoutTests(unittest.TestCase):
    def test_layout_is_ordered_and_fits_flash(self):
        config, entries = release.layout()
        self.assertEqual(config["chip"], "esp32s3")
        self.assertEqual(len([entry for entry in entries if entry["type"] == "app"]), 2)

    def test_generated_partition_table_decodes_offsets(self):
        entry = struct.pack("<HBBII16sI", 0x50AA, 0, 0x10, 0x10000,
                            0x300000, b"app0\0", 0)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "partitions.bin"
            path.write_bytes(entry + bytes(32))
            self.assertEqual(release.built_partitions(path),
                             [("app0", 0, 0x10, 0x10000, 0x300000)])

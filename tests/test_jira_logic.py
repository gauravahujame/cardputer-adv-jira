import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


class JiraLogicTest(unittest.TestCase):
    def test_mocked_pages_filters_dedup_and_errors(self):
        with tempfile.TemporaryDirectory() as temp:
            binary = pathlib.Path(temp) / "jira_logic"
            subprocess.run([
                "c++", "-std=c++17", "-I", str(ROOT / "src"),
                "-I", str(ROOT / ".pio" / "libdeps" / "cardputer-adv" / "ArduinoJson" / "src"),
                str(ROOT / "tests" / "jira_logic.cpp"), "-o", str(binary),
            ], check=True)
            subprocess.run([str(binary)], check=True)

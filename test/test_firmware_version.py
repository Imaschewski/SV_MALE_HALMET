import importlib.util
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("firmware_version", ROOT / "scripts" / "firmware_version.py")
firmware = importlib.util.module_from_spec(spec)
spec.loader.exec_module(firmware)


class VersionTests(unittest.TestCase):
    def test_central_version(self):
        version = firmware.parse_version((ROOT / "VERSION").read_text(encoding="ascii"))
        self.assertEqual(firmware.version_string(version), (ROOT / "VERSION").read_text().strip())

    def test_parse(self):
        self.assertEqual((1, 2, 3), firmware.parse_version("1.2.3\n"))
        self.assertEqual((0, 0, 65535), firmware.parse_version("0.0.65535"))

    def test_invalid_versions(self):
        for value in ("1.2", "v1.2.3", "01.2.3", "1.2.3-dirty", "1.2.3\n2.0.0", "1.2.65536", "-1.0.0"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                firmware.parse_version(value)

    def test_bumps_and_resets(self):
        for action, expected in (("patch", (1, 2, 4)), ("minor", (1, 3, 0)), ("major", (2, 0, 0))):
            self.assertEqual(expected, firmware.bump_version((1, 2, 3), action))
        with self.assertRaises(ValueError):
            firmware.bump_version((65535, 2, 3), "major")

    def test_explicit_cli_only_changes_version_file(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            path = root / "VERSION"
            for action, expected in (("patch", "1.2.4"), ("minor", "1.3.0"), ("major", "2.0.0")):
                path.write_text("1.2.3\n")
                with patch.object(firmware, "ROOT", root), patch.object(sys, "argv", ["firmware_version.py", action]):
                    firmware.main()
                self.assertEqual(expected, path.read_text().strip())
            self.assertEqual(["VERSION"], [item.name for item in root.iterdir()])

    def test_git_is_repository_local_and_dirty(self):
        for status, dirty in (("", False), (" M src/main.cpp\n", True), ("?? new.file\n", True)):
            outputs = [subprocess.CompletedProcess([], 0, "abcdef0" + "1" * 33 + "\n", ""),
                       subprocess.CompletedProcess([], 0, status, "")]
            with patch.object(firmware.subprocess, "run", side_effect=outputs) as run:
                self.assertEqual(("abcdef0", dirty), firmware.git_info(ROOT))
                self.assertTrue(all(call.kwargs["cwd"] == ROOT for call in run.call_args_list))

    def test_git_unavailable_is_explicit_unknown(self):
        for error in (FileNotFoundError("git"), subprocess.CalledProcessError(1, ["git"])):
            with patch.object(firmware.subprocess, "run", side_effect=error):
                with self.assertWarnsRegex(UserWarning, "using unknown"):
                    self.assertEqual(("unknown", False), firmware.git_info(ROOT))

    def test_generated_fields_and_wire_flags(self):
        text = firmware.header_text((4, 5, 6), "0123abc", True)
        for field in ("MAJOR 4", "MINOR 5", "PATCH 6", 'STRING "4.5.6"',
                      'BUILD_ID "0123abc-dirty"', "GIT_HASH 0x0123abcu", "BUILD_FLAGS 3u"):
            self.assertIn("FIRMWARE_" + ("VERSION_" if field.startswith(("MAJOR", "MINOR", "PATCH", "STRING")) else "") + field, text)
        unknown = firmware.header_text((1, 0, 0), "unknown", False)
        self.assertIn('FIRMWARE_BUILD_ID "unknown"', unknown)
        self.assertIn("FIRMWARE_GIT_HASH 0x0000000u", unknown)
        self.assertIn("FIRMWARE_BUILD_FLAGS 0u", unknown)

    def test_build_reads_without_bumping(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "VERSION").write_text("7.8.9\n")

            class Environment(dict):
                def subst(self, name):
                    return str(root if name == "$PROJECT_DIR" else root / "build")

                def AppendUnique(self, **kwargs):
                    self.includes = kwargs["CPPPATH"]

            environment = Environment()
            with patch.object(firmware, "git_info", return_value=("7654321", True)):
                firmware.configure_build(environment)
                header = root / "build" / "generated" / "firmware_build.h"
                modified = header.stat().st_mtime_ns
                firmware.configure_build(environment)
            self.assertIn('FIRMWARE_VERSION_STRING "7.8.9"', header.read_text())
            self.assertEqual(modified, header.stat().st_mtime_ns)
            self.assertEqual("7.8.9\n", (root / "VERSION").read_text())
            self.assertEqual([str(header.parent)], environment.includes)
            cache = root / "build" / "CMakeCache.txt"
            cache.write_text("test cache")
            os.utime(cache, ns=(1, 1))
            environment["PIOFRAMEWORK"] = ["espidf", "arduino"]
            with patch.object(firmware, "git_info", return_value=("7654321", True)):
                firmware.configure_build(environment)
            self.assertFalse(cache.exists())


if __name__ == "__main__":
    unittest.main()

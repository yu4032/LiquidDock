"""Exercise the actual launcher-namespace shell guard on temporary files."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

SOURCE = (Path(__file__).resolve().parents[2] /
          "src/main/kotlin/com/hellovoid/liquiddock/os4/Os4WidgetMaterials.kt").read_text()


class MamlBootstrapTest(unittest.TestCase):
    def check_state(self, inventory=None, mapping=None, symlink=None, missing_dir=False):
        # Execute exactly the inner shell sent to nsenter, with only the DE directory
        # redirected to our fixture. No root, device, or real launcher data is touched.
        match = re.search(r"private fun verifyEmptyMamlState\(\): Boolean \{.*?nsenter .*?-c '\n(.*?)\n\s*'\n", SOURCE, re.S)
        self.assertIsNotNone(match, "no safe empty-inventory bootstrap path exists")
        script = match.group(1).replace("${'$'}", "$")
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp) / "files"
            if not missing_dir:
                directory.mkdir()
                if inventory is not None:
                    (directory / "liquiddock-widget-sources.txt").write_bytes(inventory)
                if mapping is not None:
                    (directory / "liquiddock-widget-overrides.conf").write_bytes(mapping)
                if symlink:
                    (directory / symlink).symlink_to(directory / "nonexistent")
            script = script.replace("/data/user_de/0/com.miui.home/files", str(directory))
            result = subprocess.run(["sh", "-eu", "-c", script], capture_output=True, text=True)
            return result.returncode == 0 and result.stdout.strip() == "RESULT_OK"

    def test_first_install_no_inventory_or_mapping(self):
        self.assertTrue(self.check_state())

    def test_empty_inventory_with_empty_mapping(self):
        self.assertTrue(self.check_state(b"", b"version=1\nend=1\n"))

    def test_existing_inventory_requires_real_scan(self):
        self.assertFalse(self.check_state(b"/data/user/0/com.miui.home/files/maml/res/widget_2x2\n"))

    def test_old_mapping_is_not_ignored(self):
        self.assertFalse(self.check_state(mapping=b"version=1\nold-row\nend=1\n"))

    def test_invalid_mapping_is_not_ignored(self):
        self.assertFalse(self.check_state(mapping=b""))

    def test_missing_launcher_directory_is_not_success(self):
        self.assertFalse(self.check_state(missing_dir=True))

    def test_dangling_inventory_and_mapping_links_are_not_absence(self):
        for filename in ("liquiddock-widget-sources.txt", "liquiddock-widget-overrides.conf"):
            with self.subTest(filename=filename):
                self.assertFalse(self.check_state(symlink=filename))

    def test_absent_inventory_is_a_complete_empty_scan(self):
        match = re.search(r"private fun readInventory\(.*?nsenter .*?-c '\n(.*?)\n\s*'\n", SOURCE, re.S)
        self.assertIsNotNone(match)
        script = match.group(1).replace("${'$'}", "$")
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp) / "files"
            directory.mkdir()
            script = script.replace("/data/user_de/0/com.miui.home/files", str(directory))
            result = subprocess.run(["sh", "-eu", "-c", script], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stdout, "WIDGETS1\nDONE\n")
            (directory / "liquiddock-widget-sources.txt").symlink_to(directory / "missing")
            result = subprocess.run(["sh", "-eu", "-c", script], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertNotIn("DONE", result.stdout)

    def test_empty_cache_path_uses_guard_without_recording_fingerprint(self):
        branch = re.search(r"if \(sourceList.isEmpty\(\)\) \{(.*?)\n\s*\}", SOURCE, re.S)
        self.assertIsNotNone(branch)
        self.assertIn("return verifyEmptyMamlState()", branch.group(1))
        self.assertNotIn("rememberPublication", branch.group(1))


if __name__ == "__main__":
    unittest.main()

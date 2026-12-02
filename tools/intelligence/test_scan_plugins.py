import tempfile
import unittest
from pathlib import Path
from scan_plugins import scan, load_vibe

class ScannerTests(unittest.TestCase):
    def test_bundle_and_nonplugin(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            bundle = root / "EQ.vst3"
            bundle.mkdir()
            (bundle / "embedded.dll").touch()
            (root / "legacy.dll").touch()
            (root / "ignore.txt").touch()
            result = scan([root, root])
            self.assertEqual(len(result["items"]), 2)
            self.assertEqual(result["loadedBinaries"], 0)
            self.assertTrue(all(not x["verified"] for x in result["items"]))
            self.assertEqual(next(x for x in result["items"] if x["bundle"])["name"], "EQ")
    def test_budget(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for i in range(20):
                (root / f"{i}.vst3").touch()
            result = scan([root], max_entries=3)
            self.assertTrue(result["truncated"])
            self.assertLessEqual(result["visited"], 3)
    def test_symlink(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            try:
                (root / "loop").symlink_to(root, target_is_directory=True)
            except OSError:
                self.skipTest("symlink permission unavailable")
            self.assertEqual(scan([root])["visited"], 2)
    def test_wrong_upstream(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "scanner.py"
            path.write_text("raise RuntimeError('must never execute')", encoding="utf-8")
            with self.assertRaises(ValueError):
                load_vibe(path)

if __name__ == "__main__":
    unittest.main()

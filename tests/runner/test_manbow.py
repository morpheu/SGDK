import tempfile
import unittest
from pathlib import Path

import manbow


class DifferencesTest(unittest.TestCase):
    def test_equal_values_have_no_difference(self):
        self.assertEqual([], manbow.differences({"1": {"lost": 3}}, {"1": {"lost": 3}}))

    def test_changed_and_missing_leaves_are_listed(self):
        found = manbow.differences({"a": 1, "b": {"c": 2}}, {"a": 4, "b": {}})
        self.assertEqual(["/a: 1 -> 4", "/b/c: 2 -> None"], found)


class CaptureTest(unittest.TestCase):
    def test_changed_and_missing_files_are_listed_by_kind(self):
        with tempfile.TemporaryDirectory() as directory:
            base, current = Path(directory, "base"), Path(directory, "current")
            for side, state in ((base, b"1"), (current, b"2")):
                side.mkdir()
                (side / "state.bin").write_bytes(state)
                (side / "same.ppm").write_bytes(b"pixels")
            (base / "gone.ppm").write_bytes(b"pixels")
            self.assertEqual({"state": ["state.bin"], "screens": ["gone.ppm"]},
                             manbow.compare_captures(base, current))


class OutputTest(unittest.TestCase):
    def test_a_directory_in_the_repository_is_inside_it(self):
        self.assertTrue(manbow.inside(manbow.sdk.OUT / "manbow", manbow.sdk.ROOT))
        self.assertFalse(manbow.inside(manbow.sdk.ROOT.parent / "elsewhere", manbow.sdk.ROOT))


if __name__ == "__main__":
    unittest.main()

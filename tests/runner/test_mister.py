import tempfile
import unittest
from pathlib import Path

import emulator
import mister


class MisterTest(unittest.TestCase):
    def test_reads_png(self):
        pixels = bytes(range(2 * 2 * 3))
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "image.png"
            emulator.write_png(path, 2, 2, pixels)
            self.assertEqual(mister.read_png(path.read_bytes()), (2, 2, pixels))

    def test_screens_are_compared_by_the_levels_of_the_console(self):
        screen = (1, 1, bytes([0xE8, 0x40, 0]))
        self.assertIsNone(mister.difference(screen, (1, 1, bytes([0xFF, 0x54, 0]))))
        self.assertEqual(mister.difference(screen, (1, 1, bytes([0xCE, 0x54, 0]))),
                         "1 pixels differ from the emulator")
        self.assertIn("expected 1x1", mister.difference(screen, (2, 1, bytes(6))))

    def test_cases_with_input_or_sound_are_left_out(self):
        cases = {"screen": {"expect": {}}, "pad": {"input": [], "expect": {}},
                 "sound": {"expect": {"audio": []}}}
        self.assertEqual(list(mister.selected(cases)), ["screen"])


if __name__ == "__main__":
    unittest.main()

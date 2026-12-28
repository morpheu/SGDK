"""Host tests of the emulator checks, without an emulator."""
import unittest

import emulator

EXPECTED = {"counter_advance": 60, "frame_sha256": "abc"}


def observed(end=70, frame="abc"):
    return {"counter_start": 10, "counter_end": end, "frame_sha256": frame}


class Checks(unittest.TestCase):
    def test_long_from_word_swapped_ram(self):
        ram = bytes([0x34, 0x12, 0x78, 0x56])
        self.assertEqual(emulator.read_u32(ram, 0xE0FF0000, "little"), 0x12345678)

    def test_matching_run_passes(self):
        self.assertEqual(emulator.evaluate(EXPECTED, observed()), [])

    def test_wrong_memory_value_fails(self):
        expected = {**EXPECTED, "memory": {"last": {"fixtureSeen": 0xFF}}}
        run = {**observed(), "memory": {"last": {"fixtureSeen": 0x7F}}}
        self.assertEqual(emulator.evaluate(expected, run),
                         ["fixtureSeen at the last checkpoint is 0x007f, expected 0x00ff"])

    def test_screen_that_must_change(self):
        expected = {"counter_advance": 60, "frame_not_sha256": ["abc"]}
        self.assertEqual(emulator.evaluate(expected, observed()), ["screen did not change"])
        self.assertEqual(emulator.evaluate(expected, observed(frame="x")), [])

    def test_stuck_counter_and_wrong_screen_fail(self):
        self.assertEqual(len(emulator.evaluate(EXPECTED, observed(end=10, frame="x"))), 2)


if __name__ == "__main__":
    unittest.main()

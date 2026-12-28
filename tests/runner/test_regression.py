"""Host tests of the size expectations."""
import unittest

import regression

EXPECTED = {"minimal": {"rom_unpadded": 100}}


class Sizes(unittest.TestCase):
    def test_equal_sizes_pass(self):
        self.assertEqual(regression.evaluate(EXPECTED, {"minimal": {"rom_unpadded": 100}}), [])

    def test_differences_are_signed(self):
        failures = regression.evaluate(EXPECTED, {"minimal": {"rom_unpadded": 96}})
        self.assertEqual(failures, ["minimal rom_unpadded: 96, expected 100 (-4)"])

    def test_missing_fixture_fails(self):
        self.assertEqual(len(regression.evaluate(EXPECTED, {})), 1)


if __name__ == "__main__":
    unittest.main()

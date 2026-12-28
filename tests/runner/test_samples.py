import unittest

import samples


class SamplesTest(unittest.TestCase):
    def test_failed_builds_are_listed(self):
        results = "a/b release passed\na/b debug failed\nc release passed\nc debug passed\n"
        self.assertEqual(samples.failures(samples.parse(results)), ["a/b (debug)"])


if __name__ == "__main__":
    unittest.main()

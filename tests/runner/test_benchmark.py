import unittest

import benchmark


class Summary(unittest.TestCase):
    def test_median_and_worst_of_each_score(self):
        one = [[10, 30]] + [[5]] * 9
        two = [[20, 40]] + [[5]] * 9
        three = [[12, 35]] + [[5]] * 9
        rows = benchmark.summarize([one, two, three])
        self.assertEqual([(r["subtest"], r["median"], r["worst"]) for r in rows[:2]],
                         [("1", 12, 10), ("total", 35, 30)])

    def test_change_needs_a_base_value(self):
        self.assertEqual(benchmark.change(200, 210), 5.0)
        self.assertIsNone(benchmark.change(0, 3))


if __name__ == "__main__":
    unittest.main()

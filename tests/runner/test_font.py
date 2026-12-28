import unittest

import font


class FontTest(unittest.TestCase):
    def test_source_matches_the_image(self):
        expected = font.source(font.to_1bpp(font.read_pixels(font.IMAGE)))
        self.assertEqual(font.SOURCE.read_text(), expected,
                         "run python3 tests/runner/font.py")

    def test_bit_order(self):
        pixels = [[0] * 8 for _ in range(8)]
        pixels[1][0] = pixels[2][7] = font.COLOUR
        self.assertEqual(font.to_1bpp(pixels), bytes([0, 0x80, 0x01, 0, 0, 0, 0, 0]))

    def test_other_colours_are_refused(self):
        with self.assertRaises(ValueError):
            font.to_1bpp([[3] * 8] * 8)


if __name__ == "__main__":
    unittest.main()

"""Write level.png, the level used by the map fixtures.

    python3 tests/fixtures/mapdata/generate.py

1024x512 pixels of 16x16 blocks. There are 48 different blocks. They come in runs,
so that the level data can be compressed, with single marks which make a camera
at a wrong position show a different screen.
"""
import struct
import zlib
from pathlib import Path

WIDTH, HEIGHT = 1024, 512
# 15 colours which stay different with 3 bits for each channel
PALETTE = [(36 * (i % 8), 36 * ((i * 3 + i // 8) % 8), 36 * ((7 - i) % 8)) if i else (0, 0, 0)
           for i in range(16)]


def pixel(block, x, y):
    """A border, a diagonal and the block number as a row of bits."""
    if x == 0 or y == 0:
        return 1 + block % 15
    if x == y:
        return 15
    if 6 <= y < 10 and 2 <= x < 14 and block >> ((x - 2) // 2) & 1:
        return 14
    return 1 + (block // 3 + (x > 7) + 2 * (y > 7)) % 13


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def main():
    layout = []
    for row in range(HEIGHT // 16):
        for column in range(WIDTH // 16):
            run = (column // 4) * 5 + (row // 4) * 13 + column // 16
            mark = (column * 7 + row * 3) % 23 == 0
            layout.append((column + row * 5) % 48 if mark else run % 48)
    rows = bytearray()
    for y in range(HEIGHT):
        rows.append(0)
        rows.extend(pixel(layout[(y // 16) * (WIDTH // 16) + x // 16], x % 16, y % 16)
                    for x in range(WIDTH))
    Path(__file__).with_name("level.png").write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 3, 0, 0, 0))
        + chunk(b"PLTE", bytes(channel for colour in PALETTE for channel in colour))
        + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    main()

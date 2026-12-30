"""Write the input files of the "resources" fixture into res/.

    python3 tests/fixtures/resources/generate.py

tiles.png is 64x64 pixels: four asymmetric tiles, each one also mirrored in x, in
y and in both. data.bin is 1000 bytes which compress well. The formulas are
repeated in src/main.c, which checks what the resource compiler made of them.
"""
import struct
import zlib
from pathlib import Path

RES = Path(__file__).parent / "res"
# 16 colours, as levels 0..7 of red, green and blue
LEVELS = [(i % 8, (i * 3 + i // 8) % 8, (7 - i) % 8) for i in range(16)]


def shape(kind, x, y):
    return (x + 2 * y + 5 * kind + (x * y if x > y else 0)) % 16


def pixel(x, y):
    tx, ty = x // 8, y // 8
    px, py = x % 8, y % 8
    if ty & 1:
        px = 7 - px
    if ty & 2:
        py = 7 - py
    return shape(tx % 4, px, py)


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def main():
    rows = b"".join(b"\x00" + bytes(pixel(x, y) for x in range(64)) for y in range(64))
    (RES / "tiles.png").write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", 64, 64, 8, 3, 0, 0, 0))
        + chunk(b"PLTE", bytes(36 * level for colour in LEVELS for level in colour))
        + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
    (RES / "data.bin").write_bytes(bytes((i // 9 + i % 5) % 256 for i in range(1000)))


if __name__ == "__main__":
    main()

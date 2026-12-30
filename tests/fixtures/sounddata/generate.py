"""Write the tones used by the sound fixtures.

    python3 tests/fixtures/sounddata/generate.py

Square waves with a period of 32 samples, so their frequency is the playback
rate of the driver divided by 32, and a VGM file which plays 440 Hz on the first
PSG channel for one second and loops.
"""
import struct
import wave
from pathlib import Path

HERE = Path(__file__).parent
PSG_CLOCK = 3579545
PERIOD, SAMPLES, PSG_HZ = 32, 8192, 440


def tone(rate):
    """SAMPLES is a multiple of 256 and of the period: the resource compiler adds
    no silence, so the loop has no gap."""
    with wave.open(str(HERE / f"tone{rate}.wav"), "wb") as out:
        out.setparams((1, 1, rate, 0, "NONE", ""))
        out.writeframes(bytes(208 if i % PERIOD < PERIOD // 2 else 48 for i in range(SAMPLES)))


def vgm():
    period = round(PSG_CLOCK / (32 * PSG_HZ))
    setup = bytes([0x50, 0x80 | (period & 15), 0x50, period >> 4, 0x50, 0x90])
    body = bytes([0x62]) * 60  # 60 waits of 735 samples
    data = setup + body + b"\x66"
    header = bytearray(0x40)
    header[0:4] = b"Vgm "
    for offset, value in ((0x04, len(header) + len(data) - 4), (0x08, 0x150), (0x0C, PSG_CLOCK),
                          (0x18, 60 * 735), (0x1C, len(header) + len(setup) - 0x1C),
                          (0x20, 60 * 735), (0x24, 60), (0x34, 0x40 - 0x34)):
        struct.pack_into("<I", header, offset, value)
    (HERE / "tone.vgm").write_bytes(bytes(header) + data)


if __name__ == "__main__":
    for rate in (13300, 16000, 22050):
        tone(rate)
    vgm()

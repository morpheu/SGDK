"""YM2612_reset writes the same registers, in the same order, on the host."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[2] / "src/ym2612.c"

# Stand-ins for the hardware access, around the functions taken from the source.
PROLOGUE = """
#include <stdint.h>
#include <stdio.h>
typedef uint8_t u8; typedef uint16_t u16;
#define TRUE 1
#define NO_INLINE
static u16 Z80_getAndRequestBus(u16 wait) { puts("request"); return 0; }
static void Z80_releaseBus(void) { puts("release"); }
static void YM2612_write(const u16 port, const u8 data) { printf("%u %02X\\n", port, data); }
"""


def expected() -> list[str]:
    log = ["request"]

    def write(part: int, register: int, value: int) -> None:
        log.extend((f"{part * 2} {register:02X}", f"{part * 2 + 1} {value:02X}"))

    for register in (0x22, 0x27, 0x2B):  # LFO, timers and channel 3 mode, DAC
        write(0, register, 0x00)
    for part in range(2):
        for channel in range(3):
            for slot in range(4):
                for register, value in ((0x30, 0), (0x40, 0x7F), (0x50, 0), (0x60, 0),
                                        (0x70, 0), (0x80, 0xFF), (0x90, 0)):
                    write(part, register | (slot * 4) | channel, value)
    for part in range(2):
        for channel in range(3):
            for register, value in ((0xA0, 0), (0xA4, 0), (0xA8, 0), (0xAC, 0),
                                    (0xB0, 0), (0xB4, 0xC0)):
                write(part, register | channel, value)
    log.append("0 28")  # key off, one address for all channels
    for channel in range(3):
        log.extend((f"1 {channel:02X}", f"1 {4 | channel:02X}"))
    log.append("release")
    return log


@unittest.skipUnless(shutil.which("cc"), "needs a host C compiler")
class Ym2612ResetTest(unittest.TestCase):
    def test_register_writes(self):
        text = SOURCE.read_text()
        functions = text[text.index('#include "z80_ctrl.h"'):text.index("u8 YM2612_read(")]
        functions = functions.split("\n", 1)[1]
        with tempfile.TemporaryDirectory() as directory:
            program = Path(directory, "reset.c")
            program.write_text(PROLOGUE + functions +
                               "int main(void) { YM2612_reset(); return 0; }\n")
            binary = Path(directory, "reset")
            subprocess.run(["cc", "-std=gnu99", "-w", "-o", str(binary), str(program)], check=True)
            output = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
        self.assertEqual(expected(), output.stdout.split("\n")[:-1])


if __name__ == "__main__":
    unittest.main()

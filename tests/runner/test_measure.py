"""Host tests of the size measurement, without a toolchain."""
import unittest

import measure

MAP = """
Discarded input sections
 .text          0x00000000       0x99 out/release/dropped.o

Linker script and memory map

.text           0x00000000       0x40
 .text.asm.memcpy
                0x00000000       0x10 /sgdk/lib/libmd.a(memory_a.o)
 .text          0x00000010       0x20 /tmp/lto.ltrans0.ltrans.o
 *fill*         0x00000030        0x4
 .rodata_bin    0x00000034        0xc /sgdk/lib/libmd.a(libres.o)

.stab
"""
NM = """00000010 00000008 t run.constprop.0.isra.0
00000018 00000004 t twice
00000020 a ignored_size
00000034 t first_data
00000038 T second_data
"""
LIBRARY = """lib/libmd.a:sys.o:00000000 T run
lib/libmd.a:a.o:00000000 t twice
lib/libmd.a:b.o:00000000 t twice
lib/libmd.a:libres.o:00000000 r first_data
"""


class Attribution(unittest.TestCase):
    def items(self, size=0x40, contributions=None):
        found = measure.attribute(
            ".text", 0, size, contributions or measure.parse_map(MAP),
            measure.parse_symbols(NM), measure.parse_owners(LIBRARY))
        return {(item["name"], item["owner"], item["category"]): item["bytes"] for item in found}

    def test_every_byte_is_counted_once(self):
        self.assertEqual(sum(self.items().values()), 0x40)

    def test_owners_and_categories(self):
        items = self.items()
        self.assertEqual(items["memcpy", "libmd:memory_a.o", "code"], 0x10)
        self.assertEqual(items["run.constprop.0.isra.0", "libmd:sys.o", "code"], 8)
        self.assertEqual(items["twice", measure.AMBIGUOUS, "code"], 4)
        self.assertEqual(items[".text", measure.UNATTRIBUTED, "code"], 0x20 - 12)
        self.assertEqual(items["", "", "gaps"], 4)
        self.assertEqual(items["first_data", "libmd:libres.o", "resources"], 4)
        self.assertEqual(items["second_data", measure.UNKNOWN, "resources"], 8)

    def test_overlap_is_rejected(self):
        with self.assertRaises(ValueError):
            self.items(contributions=[(".text", 0, 8, "a.o"), (".text", 4, 8, "b.o")])

    def test_delta_is_candidate_minus_baseline(self):
        def result(size):
            return {"totals": {"rom_unpadded": size}, "rom_categories": {"code": size},
                    "rom": [{"name": "f", "owner": "o", "category": "code", "bytes": size}],
                    "ram": []}

        self.assertEqual(measure.delta(result(10), result(6))["rom"], {"code o f": -4})
        self.assertEqual(measure.delta(result(10), result(10))["rom"], {})


if __name__ == "__main__":
    unittest.main()

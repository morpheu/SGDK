"""Attribute the bytes of a linked fixture. Reads text files only.

The linker map gives non-overlapping input sections. LTO merges the C code into
one object, so that object, and the resource sections, are divided by symbol.
Every byte of a section ends up in exactly one item.
"""
from __future__ import annotations

import re
from collections import defaultdict
from pathlib import Path

UNATTRIBUTED = "unattributed"  # bytes that no symbol covers
UNKNOWN = "unknown"            # symbol name that no object defines
AMBIGUOUS = "ambiguous"        # symbol name defined by several objects

INPUT_SECTION = re.compile(
    r"^ (\.\S+)(?:\n\s+|\s+)0x([0-9a-f]+)\s+0x([0-9a-f]+) (\S+)$", re.MULTILINE)
# Suffixes that GCC adds to the names of cloned or renamed symbols.
SUFFIX = re.compile(r"(\.(isra|constprop|lto_priv|part|cold|\d+))+$")


def parse_sections(text: str) -> dict[str, tuple[int, int]]:
    """objdump -h output to {name: (address, size)}."""
    found = re.findall(r"^\s*\d+\s+(\.\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)", text, re.MULTILINE)
    return {name: (int(address, 16), int(size, 16)) for name, size, address in found}


def parse_symbols(text: str) -> list[tuple[int, int | None, str]]:
    """nm -S -n output to (address, size or None, name). Absolute values are skipped."""
    symbols = []
    for line in text.splitlines():
        parts = line.split()
        if len(parts) == 4:
            address, size, kind, name = parts
        elif len(parts) == 3:
            (address, kind, name), size = parts, None
        else:
            continue
        if kind not in "aA" and not name.startswith("."):
            symbols.append((int(address, 16), int(size, 16) if size else None, name))
    return sorted(symbols, key=lambda symbol: (symbol[0], -(symbol[1] or 0), symbol[2]))


def parse_owners(*texts: str) -> dict[str, str]:
    """nm -A output (archive or objects) to {symbol: object}."""
    owners: dict[str, set[str]] = defaultdict(set)
    for text in texts:
        for line in text.splitlines():
            parts = line.split()
            if len(parts) != 3:
                continue
            location, _, name = parts
            fields = location.split(":")[:-1]
            if fields[0].endswith(".a"):
                owner = f"{Path(fields[0]).stem}:{fields[1]}"
            else:
                owner = Path(fields[0]).name
            owners[SUFFIX.sub("", name)].add(owner)
    return {name: found.pop() if len(found) == 1 else AMBIGUOUS
            for name, found in owners.items()}


def parse_map(text: str) -> list[tuple[str, int, int, str]]:
    """Linker map to (input section, address, size, object)."""
    body = text.split("Linker script and memory map", 1)[-1].split("\n.stab", 1)[0]
    result = []
    for section, address, size, path in INPUT_SECTION.findall(body):
        archive = re.match(r".*/(\w+)\.a\((.+)\)$", path)
        if archive:
            owner = f"{archive[1]}:{archive[2]}"
        elif ".ltrans" in path:
            owner = "lto"
        else:
            owner = Path(path).name
        if int(size, 16):
            result.append((section, int(address, 16), int(size, 16), owner))
    return sorted(result, key=lambda entry: entry[1])


def category(output_section: str, input_section: str) -> str:
    if output_section == ".data":
        return "data"
    if output_section == ".bss":
        return "bss"
    if input_section.startswith(".text.keepboot"):
        return "boot"
    if input_section.startswith(".rodata_bin"):
        return "resources"
    if input_section.startswith(".rodata"):
        return "constants"
    return "code"


def attribute(output_section: str, start: int, size: int, contributions: list,
              symbols: list, owners: dict[str, str]) -> list[dict]:
    """Divide one output section into items whose sizes add up to its size."""
    items: list[dict] = []

    def add(name: str, owner: str, kind: str, count: int) -> None:
        if count:
            items.append({"name": name, "owner": owner, "category": kind, "bytes": count})

    cursor, end = start, start + size
    for section, address, length, owner in contributions:
        if not start <= address < end:
            continue
        if address < cursor or address + length > end:
            raise ValueError(f"overlapping input section {section} at {address:#x}")
        add("", "", "gaps", address - cursor)
        cursor = address + length
        kind = category(output_section, section)
        if owner != "lto" and kind != "resources":
            name = re.sub(r"^\.(text\.asm|text|rodata|data|bss)\.?", "", section)
            add(name or section, owner, kind, length)
            continue
        inside = [symbol for symbol in symbols if address <= symbol[0] < cursor]
        position, claimed = address, 0
        for index, (at, sized, name) in enumerate(inside):
            if at < position:  # alias of the previous symbol
                continue
            if sized is None:
                if kind != "resources":
                    continue
                later = [other[0] for other in inside[index + 1:] if other[0] > at]
                sized = (later[0] if later else cursor) - at
            sized = min(sized, cursor - at)
            add(name, owners.get(SUFFIX.sub("", name), UNKNOWN), kind, sized)
            position, claimed = at + sized, claimed + sized
        add(section, UNATTRIBUTED, kind, length - claimed)
    add("", "", "gaps", end - cursor)
    return items


def measure(directory: Path, library_symbols: str) -> dict:
    """Measure one fixture from the files written by build-fixtures.sh."""
    sections = parse_sections((directory / "sections.txt").read_text())
    contributions = parse_map((directory / "rom.map").read_text())
    symbols = parse_symbols((directory / "nm.txt").read_text())
    owners = parse_owners(library_symbols, (directory / "objects.txt").read_text())
    found = {name: attribute(name, *sections.get(name, (0, 0)), contributions, symbols, owners)
             for name in (".text", ".data", ".bss")}

    rom = found[".text"] + found[".data"]  # initialized data is also stored in ROM
    ram = [dict(item) for item in found[".data"] + found[".bss"]]
    unpadded = (directory / "unpadded.bin").stat().st_size
    packaged = (directory / "rom.bin").stat().st_size
    attributed = sum(item["bytes"] for item in rom)
    if attributed != unpadded:
        raise ValueError(f"{directory.name}: attributed {attributed} of {unpadded} ROM bytes")

    return {
        "totals": {
            "rom_unpadded": unpadded,
            "rom_packaged": packaged,
            "rom_padding": packaged - unpadded,
            "rom_without_owner": sum(item["bytes"] for item in rom
                                     if item["owner"] in (UNATTRIBUTED, UNKNOWN, AMBIGUOUS)),
            "ram_static": sections.get(".data", (0, 0))[1] + sections.get(".bss", (0, 0))[1],
            "ram_data": sections.get(".data", (0, 0))[1],
            "ram_bss": sections.get(".bss", (0, 0))[1],
        },
        "rom_categories": group(rom, "category"),
        "rom_owners": group(rom, "owner"),
        "rom": rom,
        "ram": ram,
    }


def group(items: list[dict], key: str) -> dict[str, int]:
    totals: dict[str, int] = defaultdict(int)
    for item in items:
        totals[item[key] or "gaps"] += item["bytes"]
    return dict(sorted(totals.items(), key=lambda pair: (-pair[1], pair[0])))


def delta(base: dict, candidate: dict) -> dict:
    """Candidate minus baseline. Only non-zero differences are listed."""
    def items(entries: list[dict]) -> dict[str, int]:
        totals: dict[str, int] = defaultdict(int)
        for item in entries:
            label = f"{item['category']} {item['owner']} {item['name']}".strip()
            totals[label] += item["bytes"]
        return totals

    def changed(before: dict, after: dict) -> dict[str, int]:
        return {key: after.get(key, 0) - before.get(key, 0)
                for key in sorted(before.keys() | after.keys())
                if after.get(key, 0) != before.get(key, 0)}

    return {
        "totals": {key: candidate["totals"][key] - base["totals"][key]
                   for key in base["totals"]},
        "rom_categories": changed(base["rom_categories"], candidate["rom_categories"]),
        "rom": changed(items(base["rom"]), items(candidate["rom"])),
        "ram": changed(items(base["ram"]), items(candidate["ram"])),
    }

#!/usr/bin/env python3
"""Run the fixtures on a MiSTer and compare their screens with the emulator's.

Each ROM built by the emulator checks is copied to the MiSTer, loaded in the
MegaDrive core and captured with the core's screenshot command. The screen must
equal the one Genesis Plus GX drew for the same ROM. Cases which need
controller input or check sound are not run.

A screen cannot be captured at a given frame, so a screen which keeps changing
must equal one of the frames the emulator draws. Crash screens show addresses
which differ between the two cores, so they are only required to appear.

The core which is running on the MiSTer is replaced. Only games/MegaDrive/
sgdk-test and the screenshots taken here are written or removed there.

Exit status: 0 passed, 1 failed, 2 MiSTer unavailable.
"""
from __future__ import annotations

import argparse
import json
import shutil
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path

import emulator
import report
import sdk

GAMES = "/media/fat/games/MegaDrive"
DIRECTORY = "sgdk-test"
SCREENSHOTS = "/media/fat/screenshots/MegaDrive"
WORK = sdk.OUT / "mister"
# {core} is the dated name of the standard core: "MegaDrive" alone can load a
# variant such as MegaDrive_Paprium
MGL = """<mistergamedescription>
    <rbf>_Console/{core}</rbf>
    <file delay="2" type="f" index="1" path="{directory}/rom.bin"/>
</mistergamedescription>
"""
# loading the core and the ROM, before the frames of the case run
LOAD_SECONDS = 8
# the 8 levels of a channel as each of them shows them
EMULATOR_LEVELS = (0, 32, 64, 96, 136, 168, 200, 232)
MISTER_LEVELS = (0, 49, 84, 114, 142, 172, 206, 255)
# frames of the emulator searched for a screen which keeps changing: more than
# the 256 positions of the sprite fixture
SERIES = 260


def read_png(data: bytes) -> tuple[int, int, bytes]:
    """Width, height and RGB pixels of an 8 bit RGB image without interlacing."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a PNG image")
    position, compressed, header = 8, b"", None
    while position < len(data):
        length = struct.unpack(">I", data[position:position + 4])[0]
        kind = data[position + 4:position + 8]
        body = data[position + 8:position + 8 + length]
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            compressed += body
        position += 12 + length
    if header is None or header[2:4] != (8, 2) or header[6] != 0:
        raise ValueError(f"unsupported PNG format: {header}")
    width, height = header[:2]
    raw, stride = zlib.decompress(compressed), width * 3
    pixels, previous = bytearray(), bytes(stride)
    for y in range(height):
        start = y * (stride + 1)
        method, row = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        for x in range(stride):
            left = row[x - 3] if x >= 3 else 0
            up = previous[x]
            corner = previous[x - 3] if x >= 3 else 0
            if method == 1:
                row[x] = (row[x] + left) & 0xFF
            elif method == 2:
                row[x] = (row[x] + up) & 0xFF
            elif method == 3:
                row[x] = (row[x] + (left + up) // 2) & 0xFF
            elif method == 4:
                guess = left + up - corner
                nearest = min((left, up, corner), key=lambda value: abs(guess - value))
                row[x] = (row[x] + nearest) & 0xFF
        pixels += row
        previous = bytes(row)
    return width, height, bytes(pixels)


def levels(pixels: bytes, ramp: tuple[int, ...]) -> bytes:
    """The level of each channel, from the closest value of the ramp."""
    table = bytes(min(range(8), key=lambda level: abs(ramp[level] - value))
                  for value in range(256))
    return pixels.translate(table)


def difference(expected: tuple[int, int, bytes], found: tuple[int, int, bytes]) -> str | None:
    """Compare an emulator screen with a MiSTer screen by the levels of the console."""
    if expected[:2] != found[:2]:
        return "screen is {}x{}, expected {}x{}".format(*found[:2], *expected[:2])
    first, second = levels(expected[2], EMULATOR_LEVELS), levels(found[2], MISTER_LEVELS)
    different = sum(1 for i in range(0, len(first), 3) if first[i:i + 3] != second[i:i + 3])
    return f"{different} pixels differ from the emulator" if different else None


def emulator_series(name: str, rom: Path, first: int) -> list[Path]:
    """The frames the emulator draws from the first one on."""
    harness, core = emulator.build_emulator()
    output = WORK / "series" / name
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    frames = range(first, first + SERIES)
    subprocess.run([str(harness), str(core), str(rom), str(frames[-1]),
                    ",".join(f"dump@{frame}" for frame in frames), str(output)],
                   check=True, capture_output=True, timeout=emulator.TIMEOUT_SECONDS)
    return [output / f"frame_{frame}.ppm" for frame in frames]


def judge(name: str, case: dict, rom: Path, reference: Path, screen: Path) -> str | None:
    """Why the captured screen is wrong, or None."""
    found = read_png(screen.read_bytes())
    failure = difference(emulator.read_ppm(reference), found)
    if failure is None:
        return None
    if "frame_not_sha256" in case["expect"]:
        return "no crash screen" if len(set(found[2])) == 1 else None
    for frame in emulator_series(name, rom, case["checkpoints"][-1]):
        if difference(emulator.read_ppm(frame), found) is None:
            return None
    return failure


def selected(cases: dict) -> dict:
    return {name: case for name, case in cases.items()
            if "input" not in case and "audio" not in case["expect"]}


class Mister:
    def __init__(self, host: str) -> None:
        self.host = host
        self.options = ["-o", "BatchMode=yes", "-o", "ConnectTimeout=8",
                        "-o", "LogLevel=ERROR"]

    def run(self, command: str) -> str:
        try:
            return subprocess.run(["ssh", *self.options, self.host, command], check=True,
                                  capture_output=True, text=True, timeout=60).stdout.strip()
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired, OSError) as error:
            raise sdk.Unavailable(f"ssh {self.host} failed: {error}")

    def copy(self, source: str, target: str) -> None:
        try:
            subprocess.run(["scp", "-q", *self.options, source, target], check=True,
                           capture_output=True, timeout=60)
        except (subprocess.CalledProcessError, subprocess.TimeoutExpired, OSError) as error:
            raise sdk.Unavailable(f"copy to or from {self.host} failed: {error}")

    def load(self, path: str) -> None:
        self.run(f"echo 'load_core {path}' > /dev/MiSTer_cmd")

    def screen(self, rom: Path, seconds: float, output: Path) -> None:
        """Load the ROM, wait and save the screen to output."""
        self.copy(str(rom), f"{self.host}:{GAMES}/{DIRECTORY}/rom.bin")
        # the menu first: a ROM which fails to load must not leave the previous screen
        self.load("/media/fat/menu.rbf")
        time.sleep(3)
        self.load(f"{GAMES}/{DIRECTORY}/test.mgl")
        time.sleep(seconds)
        core = self.run("cat /tmp/CORENAME")
        if core != "MegaDrive":
            raise ValueError(f"the running core is {core!r}")
        marker = f"{GAMES}/{DIRECTORY}/marker"
        self.run(f"touch {marker}; sleep 1; echo screenshot > /dev/MiSTer_cmd; sleep 3")
        taken = self.run(f"find {SCREENSHOTS} -name '*-rom.png' -newer {marker}").split()
        if len(taken) != 1:
            raise ValueError(f"expected one new screenshot, found {taken}")
        self.copy(f"{self.host}:{taken[0]}", str(output))
        self.run(f"rm '{taken[0]}' {marker}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--host", default="root@mister")
    parser.add_argument("--case", action="append", help="run only this case (repeatable)")
    args = parser.parse_args()

    def body(result: dict) -> None:
        result["revision"] = sdk.run("git", "rev-parse", "HEAD").strip()
        cases = selected(json.loads(emulator.CASES.read_text()))
        if args.case:
            cases = {name: cases[name] for name in args.case}
        build = emulator.WORK / "build"
        mister = Mister(args.host)
        core = mister.run("ls /media/fat/_Console/MegaDrive_2*.rbf | tail -1")
        result["mister"] = {"host": args.host, "core": Path(core).name}
        WORK.mkdir(parents=True, exist_ok=True)
        mgl = WORK / "test.mgl"
        mgl.write_text(MGL.format(core=Path(core).stem, directory=DIRECTORY))
        mister.run(f"mkdir -p {GAMES}/{DIRECTORY}")
        mister.copy(str(mgl), f"{args.host}:{GAMES}/{DIRECTORY}/test.mgl")
        result["cases"] = {}
        try:
            for name, case in cases.items():
                rom = emulator.case_rom(name, case, build)
                last = case["checkpoints"][-1]
                reference = emulator.WORK / "cases" / name / f"frame_{last}.ppm"
                if not (rom.exists() and reference.exists()):
                    raise sdk.Unavailable(f"run test-emulator first, {name} has no results")
                output = WORK / f"{name}.png"
                output.unlink(missing_ok=True)
                entry = {"rom": str(rom), "screen": str(output), "emulator": str(reference)}
                try:
                    mister.screen(rom, LOAD_SECONDS + last / 60, output)
                    failure = judge(name, case, rom, reference, output)
                except ValueError as error:
                    failure = str(error)
                entry["status"] = "failed" if failure else "passed"
                if failure:
                    entry["failure"] = failure
                result["cases"][name] = entry
                print(f"{name}: {entry['status']}" + (f" ({failure})" if failure else ""),
                      flush=True)
        finally:
            mister.load("/media/fat/menu.rbf")
        failed = [name for name, case in result["cases"].items() if case["status"] != "passed"]
        if failed:
            raise report.Failed("failed cases: " + ", ".join(failed))

    result, code = report.execute("mister-report", body)
    report.summarize("MiSTer checks", "mister-report", result)
    return code


if __name__ == "__main__":
    sys.exit(main())

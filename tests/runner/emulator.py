#!/usr/bin/env python3
"""Boot the fixtures in Genesis Plus GX and check memory and screen state.

Exit status: 0 passed, 1 failed, 2 required infrastructure unavailable. Cases are
in tests/cases/emulator.json. Expected values are never updated automatically.
"""
from __future__ import annotations

import argparse
import array
import hashlib
import json
import os
import shlex
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path

import report
import sdk

CORE_REPOSITORY = "https://github.com/ekeeke/Genesis-Plus-GX.git"
CORE_COMMIT = "2499cd3e3d1d8b7d0130d8b2825adb4cc608b2c0"
CORE_DIR = sdk.OUT / "gpgx"
WORK = sdk.OUT / "emulator"
CASES = sdk.ROOT / "tests" / "cases" / "emulator.json"
# "hang" never waits for VBlank. It proves that a stuck ROM is reported.
FIXTURES = {"minimal": "", "text": "FIXTURE_TEXT", "input": "FIXTURE_INPUT",
            "font": "FIXTURE_FONT", "routines": "", "resources": "", "video": "", "system": "", "joyapi": "", "soundapi": "", "spriteapi": "", "mapapi": "", "bmpapi": "",
            "soundpsg": "FIXTURE_SOUND=1", "soundpcm": "FIXTURE_SOUND=2", "sounddpcm2": "FIXTURE_SOUND=3", "soundpcm4": "FIXTURE_SOUND=4", "soundxgm": "FIXTURE_SOUND=5", "soundxgm2": "FIXTURE_SOUND=6", "soundxgm2pcm": "FIXTURE_SOUND=7",
            "mapjump": "FIXTURE_MAPJUMP", "mapscroll": "FIXTURE_MAP",
            "maplz4w": "FIXTURE_MAP", "mapaplib": "FIXTURE_MAP", "joypads": "FIXTURE_JOYPADS", "nodevices": "FIXTURE_JOYPADS",
            "noguns": "FIXTURE_LIGHTGUN", "notrackball": "FIXTURE_TRACKBALL", "lightgun": "FIXTURE_LIGHTGUN",
            "trackball": "FIXTURE_TRACKBALL", "phaser": "FIXTURE_PHASER",
            "sprite": "FIXTURE_SPRITE", "dma": "FIXTURE_DMA",
            "lz4w": "FIXTURE_IMAGE", "aplib": "FIXTURE_IMAGE",
            "dmaboundary": "", "plainlink": "",
            "addresserror": "FIXTURE_CRASH=1", "illegal": "FIXTURE_CRASH=2", "zerodivide": "FIXTURE_CRASH=3",
            "fullscreenerror": "FIXTURE_CRASH=1", "debugerror": "FIXTURE_CRASH=1", "hang": "FIXTURE_HANG",
            "xgmstop": "", "pcmstop": "", "compat": ""}
TIMEOUT_SECONDS = 60
SILENCE_RMS = 50             # of 16 bit samples
FREQUENCY_TOLERANCE = 0.02


def build_emulator() -> tuple[Path, Path]:
    """Fetch and build the pinned core, then compile the harness."""
    platform, extension = ("osx", "dylib") if sys.platform == "darwin" else ("unix", "so")
    core = CORE_DIR / f"genesis_plus_gx_libretro.{extension}"
    marker = CORE_DIR / ".commit"
    harness = WORK / "run"
    try:
        if not (core.exists() and marker.exists() and marker.read_text() == CORE_COMMIT):
            shutil.rmtree(CORE_DIR, ignore_errors=True)
            CORE_DIR.mkdir(parents=True)
            git = ["git", "-C", str(CORE_DIR)]
            sdk.run(*git, "init", "-q")
            sdk.run(*git, "fetch", "-q", "--depth", "1", CORE_REPOSITORY, CORE_COMMIT)
            sdk.run(*git, "checkout", "-q", "FETCH_HEAD")
            sdk.run("make", "-C", str(CORE_DIR), "-f", "Makefile.libretro",
                    f"platform={platform}", f"-j{os.cpu_count()}",
                    log=sdk.OUT / "emulator-core.log")
            marker.write_text(CORE_COMMIT)
        WORK.mkdir(parents=True, exist_ok=True)
        sdk.run("cc", "-std=gnu11", "-O2", "-Wall", "-Wextra",
                f"-I{CORE_DIR / 'libretro/libretro-common/include'}",
                "-o", str(harness), "tests/emulator/run.c", "-ldl",
                log=sdk.OUT / "emulator-harness.log")
    except subprocess.CalledProcessError as error:
        raise sdk.Unavailable("cannot build the emulator, see the emulator-*.log "
                              f"files in {sdk.OUT}") from error
    return harness, core


def read_u32(ram: bytes, address: int, byteorder: str = sys.byteorder) -> int:
    """Read a 68000 long from a RAM dump that stores 16-bit words in host order."""
    offset = address & 0xFFFF
    high, low = (int.from_bytes(ram[at:at + 2], byteorder) for at in (offset, offset + 2))
    return high << 16 | low


def read_u16(ram: bytes, address: int, byteorder: str = sys.byteorder) -> int:
    offset = address & 0xFFFF
    return int.from_bytes(ram[offset:offset + 2], byteorder)


def symbol_address(nm: str, name: str) -> int:
    for line in nm.splitlines():
        parts = line.split()
        if parts and parts[-1] == name:
            return int(parts[0], 16)
    raise report.Failed(f"symbol {name} is not in the ROM")


def read_word(ram: bytes, symbols: str, name: str, byteorder: str = sys.byteorder) -> int:
    """Read the word "symbol" or the word at index n of the array "symbol[n]"."""
    symbol, _, index = name.partition("[")
    offset = 2 * int(index.rstrip("]") or 0)
    return read_u16(ram, symbol_address(symbols, symbol) + offset, byteorder)


def read_ppm(path: Path) -> tuple[int, int, bytes]:
    magic, size, depth, pixels = path.read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    if (magic, depth) != (b"P6", b"255") or len(pixels) != width * height * 3:
        raise ValueError(f"invalid image: {path}")
    return width, height, pixels


def write_png(path: Path, width: int, height: int, pixels: bytes) -> None:
    def chunk(kind: bytes, data: bytes) -> bytes:
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data)))

    rows = b"".join(b"\0" + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))
    path.write_bytes(b"\x89PNG\r\n\x1a\n"
                     + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def evaluate(expected: dict, observed: dict) -> list[str]:
    """Return one message for each expectation that the run did not meet."""
    failures = []
    advanced = observed["counter_end"] - observed["counter_start"]
    if advanced != expected["counter_advance"]:
        failures.append(f"fixtureFrames advanced {advanced}, "
                        f"expected {expected['counter_advance']}")
    for checkpoint, values in expected.get("memory", {}).items():
        for name, value in values.items():
            found = observed["memory"][checkpoint][name]
            if found != value:
                failures.append(f"{name} at the {checkpoint} checkpoint is {found:#06x}, "
                                f"expected {value:#06x}")
    for window, found in zip(expected.get("audio", []), observed.get("audio", [])):
        message = check_audio(window, found)
        if message:
            failures.append(message)
    # Crash screens show addresses that change with the code, so they are only
    # required to differ from a given screen.
    if observed["frame_sha256"] in expected.get("frame_not_sha256", []):
        failures.append("screen did not change")
    if "frame_sha256" in expected and observed["frame_sha256"] != expected["frame_sha256"]:
        failures.append(f"screen is {observed['frame_sha256']}, "
                        f"expected {expected['frame_sha256']}")
    first = expected.get("first_frame_sha256")
    if first and observed["first_frame_sha256"] != first:
        failures.append(f"screen at the first checkpoint is {observed['first_frame_sha256']}, "
                        f"expected {first}")
    return failures


def measure_audio(samples, rate: float) -> dict:
    """Loudness and frequency of interleaved stereo samples.

    The frequency counts rises through the mean, ignoring ripple smaller than
    half of the loudness. It is only meaningful for a single tone.
    """
    mono = [(samples[i] + samples[i + 1]) / 2 for i in range(0, len(samples) - 1, 2)]
    if not mono:
        return {"rms": 0.0, "hz": 0.0}
    mean = sum(mono) / len(mono)
    rms = (sum((value - mean) ** 2 for value in mono) / len(mono)) ** 0.5
    rises, low = [], False
    for index, value in enumerate(mono):
        if value - mean < -rms / 2:
            low = True
        elif low and value - mean > rms / 2:
            rises.append(index)
            low = False
    hz = (len(rises) - 1) * rate / (rises[-1] - rises[0]) if len(rises) > 1 else 0.0
    return {"rms": round(rms, 1), "hz": round(hz, 1)}


def audio_window(output: Path, first: int, last: int) -> dict:
    """Measure the audio of the frames first to last."""
    counts = [int(line) for line in (output / "audio.frames").read_text().split()]
    rate = float((output / "audio.rate").read_text())
    samples = array.array("h", (output / "audio.raw").read_bytes())
    return measure_audio(samples[2 * counts[first - 2]:2 * counts[last - 1]], rate)


def check_audio(expected: dict, found: dict) -> str | None:
    where = "audio of frames {}-{}".format(*expected["frames"])
    if expected.get("silent"):
        return None if found["rms"] < SILENCE_RMS else f"{where} is not silent: {found}"
    if found["rms"] < SILENCE_RMS:
        return f"{where} is silent"
    if abs(found["hz"] - expected["hz"]) > expected["hz"] * FREQUENCY_TOLERANCE:
        return f"{where} has {found['hz']} Hz, expected {expected['hz']}"
    return None


def screen_hash(path: Path) -> str:
    width, height, pixels = read_ppm(path)
    return hashlib.sha256(f"{width}x{height}\n".encode() + pixels).hexdigest()


def case_rom(name: str, case: dict, build: Path) -> Path:
    """The ROM of a case. With "corrupt", a copy with the byte at that offset changed."""
    rom = build / case["fixture"] / "rom.bin"
    if "corrupt" not in case:
        return rom
    data = bytearray(rom.read_bytes())
    data[case["corrupt"]] ^= 0x5A
    copy = WORK / "corrupt" / name / "rom.bin"
    copy.parent.mkdir(parents=True, exist_ok=True)
    copy.write_bytes(data)
    return copy


def run_case(name: str, case: dict, harness: Path, core: Path, build: Path) -> dict:
    output = WORK / "cases" / name
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    fixture = build / case["fixture"]
    first, last = case["checkpoints"]
    windows = case["expect"].get("audio", [])
    script = ",".join([f"dump@{first}", f"dump@{last}", *(["audio"] if windows else []),
                       *case.get("input", [])])
    command = [str(harness), str(core), str(case_rom(name, case, build)), str(last), script,
               str(output)]
    result = {"fixture": case["fixture"], "checkpoints": [first, last],
              "artifacts": str(output), "replay": shlex.join(command)}
    try:
        subprocess.run(command, check=True, capture_output=True, text=True,
                       timeout=TIMEOUT_SECONDS)
        symbols = (fixture / "nm.txt").read_text()
        address = symbol_address(symbols, "fixtureFrames")
        for checkpoint in (first, last):
            write_png(output / f"frame_{checkpoint}.png",
                      *read_ppm(output / f"frame_{checkpoint}.ppm"))
        observed = {
            "counter_start": read_u32((output / f"ram_{first}.bin").read_bytes(), address),
            "counter_end": read_u32((output / f"ram_{last}.bin").read_bytes(), address),
            "frame_sha256": screen_hash(output / f"frame_{last}.ppm"),
            "first_frame_sha256": screen_hash(output / f"frame_{first}.ppm"),
        }
        observed["memory"] = {}
        for checkpoint, values in case["expect"].get("memory", {}).items():
            ram = (output / f"ram_{first if checkpoint == 'first' else last}.bin").read_bytes()
            observed["memory"][checkpoint] = {
                name: read_word(ram, symbols, name) for name in values}
        if windows:
            observed["audio"] = [audio_window(output, *window["frames"]) for window in windows]
        result.update(expected=case["expect"], observed=observed,
                      failures=evaluate(case["expect"], observed))
    except subprocess.TimeoutExpired:
        result["failures"] = [f"no result within {TIMEOUT_SECONDS} seconds"]
    except subprocess.CalledProcessError as error:
        result["failures"] = [f"emulator exited with {error.returncode}: {error.stderr.strip()}"]
    except OSError as error:
        result["failures"] = [f"missing result: {error}"]
    result["status"] = "failed" if result["failures"] else "passed"
    return result


def check_detection(cases: dict, harness: Path, core: Path, build: Path) -> dict:
    """The runner itself: a wrong expectation, a stuck ROM and missing input must fail."""
    text = cases["text"]
    wrong = {**text, "expect": {**text["expect"], "frame_sha256": "0" * 64}}
    stuck = {**cases["minimal"], "fixture": "hang"}
    results = {"wrong-expectation": run_case("wrong-expectation", wrong, harness, core, build),
               "stuck-rom": run_case("stuck-rom", stuck, harness, core, build),
               "no-input": run_case("no-input", {**cases["input"], "input": []},
                                    harness, core, build)}
    missed = [name for name, result in results.items() if result["status"] == "passed"]
    if missed:
        raise report.Failed("deliberate failures were not detected: " + ", ".join(missed))
    return {name: result["failures"] for name, result in results.items()}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--platform", help="Docker platform, for example linux/amd64")
    args = parser.parse_args()

    def body(result: dict) -> None:
        result["revision"] = sdk.run("git", "rev-parse", "HEAD").strip()
        result["emulator"] = {"core": CORE_COMMIT, "region": "ntsc-u", "reset": "cold boot"}
        staged = WORK / "input"
        result["inputs"] = sdk.stage(staged)
        toolchain = sdk.Toolchain(staged, args.platform)
        result.update(toolchain.describe())
        build = WORK / "build"
        toolchain.build(staged, build, FIXTURES)
        harness, core = build_emulator()
        cases = json.loads(CASES.read_text())
        result["cases"] = {name: run_case(name, case, harness, core, build)
                           for name, case in cases.items()}
        result["detection"] = check_detection(cases, harness, core, build)
        failed = [name for name, case in result["cases"].items() if case["status"] != "passed"]
        if failed:
            raise report.Failed("failed cases: " + ", ".join(failed))

    result, code = report.execute("emulator-report", body)
    for name, case in result.get("cases", {}).items():
        print(f"{name}: {case['status']}")
        for failure in case["failures"]:
            print(f"  {failure}")
        if case["failures"]:
            print(f"  evidence: {case['artifacts']}\n  replay: {case['replay']}")
    for name, failures in result.get("detection", {}).items():
        print(f"detects {name}: yes ({failures[0].split(',')[0]})")
    report.summarize("emulator checks", "emulator-report", result)
    return code


if __name__ == "__main__":
    sys.exit(main())

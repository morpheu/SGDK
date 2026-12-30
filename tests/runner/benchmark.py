"""Run the benchmark sample unattended in the emulator and report its scores.

    python3 tests/runner/benchmark.py [--base <revision>] [--repetitions N]

The scores are the ones the sample shows: higher is better. They come from an
emulator, so they compare two builds and say nothing exact about hardware. With
--base the same sample is also built with the SDK of that revision. Differences
are reported and do not fail the command.
"""
from __future__ import annotations

import argparse
import shutil
import statistics
import subprocess
from pathlib import Path

import emulator
import report
import sdk

WORK = sdk.OUT / "benchmark"
TESTS = ["memset", "memcpy", "memory allocation", "VRAM allocation", "maths basic",
         "maths advanced", "background", "bitmap", "large scroll", "sprites"]
SUBTESTS = 16
# The sample needs a few minutes of emulated time.
FRAMES = 90000
STEP = 3600
TIMEOUT_SECONDS = 600


def summarize(runs: list[list[list[int]]]) -> list[dict]:
    """Median and worst score of each test over the repetitions.

    A run is one list of subtest scores for each test, followed by nothing for
    the subtests a test does not have. The last entry of a test is its total.
    """
    rows = []
    for test, name in enumerate(TESTS):
        for sub in range(len(runs[0][test])):
            values = [run[test][sub] for run in runs]
            label = "total" if sub == len(runs[0][test]) - 1 else str(sub + 1)
            rows.append({"test": name, "subtest": label, "median": statistics.median(values),
                         "worst": min(values), "samples": values})
    return rows


def change(base: float, current: float) -> float | None:
    """Difference of current to base in percent, or None without a base value."""
    return round((current - base) * 100 / base, 2) if base else None


def read_scores(ram: bytes, symbols: str) -> list[list[int]]:
    scores = []
    for test in range(len(TESTS)):
        found = []
        for sub in range(SUBTESTS):
            value = emulator.read_word(ram, symbols, f"detailledScores[{test * SUBTESTS + sub}]")
            if not value:
                break
            found.append(value)
        total = emulator.read_word(ram, symbols, f"scores[{test}]")
        if not total:
            raise report.Failed(f"the {TESTS[test]} test has no score")
        scores.append([*found, total])
    return scores


def build(revision: str | None, label: str, platform: str | None) -> Path:
    staged, output = WORK / label / "input", WORK / label / "build"
    sdk.stage(staged, revision)
    # The sample always comes from the working tree, as the fixtures do.
    for name in sdk.working_files(["sample/benchmark"]):
        target = staged / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(sdk.ROOT / name, target)
    toolchain = sdk.Toolchain(staged, platform)
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    container = sdk.run(
        "docker", "create", *toolchain.options, "--network", "none", toolchain.tag,
        "/input/tests/docker/build-benchmark.sh", "/input", "/work/benchmark", "/output").strip()
    try:
        sdk.run("docker", "cp", f"{staged}/.", f"{container}:/input")
        sdk.run("docker", "start", "--attach", container, log=WORK / label / "build.log")
        sdk.run("docker", "cp", f"{container}:/output/.", str(output))
    finally:
        sdk.run("docker", "rm", "--force", container)
    return output


def measure(rom: Path, harness: Path, core: Path, output: Path) -> tuple[int, list[list[int]]]:
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    checkpoints = range(STEP, FRAMES + 1, STEP)
    script = ",".join(f"dump@{frame}" for frame in checkpoints)
    subprocess.run([str(harness), str(core), str(rom / "rom.bin"), str(FRAMES), script,
                    str(output)], check=True, capture_output=True, timeout=TIMEOUT_SECONDS)
    symbols = (rom / "nm.txt").read_text()
    for frame in checkpoints:
        ram = (output / f"ram_{frame}.bin").read_bytes()
        if emulator.read_word(ram, symbols, "benchmarkDone"):
            return frame, read_scores(ram, symbols)
    raise report.Failed(f"the benchmark did not finish in {FRAMES} frames")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--base", help="revision to compare with")
    parser.add_argument("--repetitions", type=int, default=3)
    parser.add_argument("--platform", help="Docker platform, for example linux/amd64")
    args = parser.parse_args()

    def body(result: dict) -> None:
        if args.repetitions < 1:
            raise report.Failed("at least one repetition is needed")
        result.update(region="NTSC", unit="sample score, higher is better",
                      repetitions=args.repetitions, base=args.base)
        harness, core = emulator.build_emulator()
        builds = {"current": None, **({"base": args.base} if args.base else {})}
        for label, revision in builds.items():
            rom = build(revision, label, args.platform)
            runs, frames = [], 0
            for index in range(args.repetitions):
                frames, scores = measure(rom, harness, core, WORK / label / f"run{index}")
                runs.append(scores)
            result[label] = {"done_by_frame": frames, "scores": summarize(runs)}
        base = {(row["test"], row["subtest"]): row["median"]
                for row in result.get("base", {}).get("scores", [])}
        for row in result["current"]["scores"]:
            key = (row["test"], row["subtest"])
            line = f"{row['test']:18} {row['subtest']:>5}  median {row['median']:>6}  worst {row['worst']:>6}"
            if key in base:
                row["change_percent"] = change(base[key], row["median"])
                line += f"  base {base[key]:>6}  {row['change_percent']:+.2f}%"
            print(line)

    result, status = report.execute("benchmark-report", body)
    report.summarize("benchmark", "benchmark-report", result)
    return status


if __name__ == "__main__":
    raise SystemExit(main())

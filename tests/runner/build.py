#!/usr/bin/env python3
"""Build SGDK and the fixtures twice, compare hashes and check the measurement.

Exit status: 0 passed, 1 failed, 2 required infrastructure unavailable. The same
outcome is in tests/out/build-report.json.
"""
from __future__ import annotations

import argparse
import sys

import measure
import report
import sdk

FIXTURES = {"minimal": "", "text": "FIXTURE_TEXT", "input": "FIXTURE_INPUT",
            "sprite": "FIXTURE_SPRITE", "dma": "FIXTURE_DMA",
            "lz4w": "FIXTURE_IMAGE", "aplib": "FIXTURE_IMAGE"}
PROBE_BYTES = 4096


def check_probe(build: "sdk.Path") -> dict:
    """A known block of retained data must be reported with its size."""
    library = (build / "lib/symbols.txt").read_text()
    difference = measure.delta(measure.measure(build / "minimal", library),
                               measure.measure(build / "probe", library))
    grown = difference["totals"]["rom_unpadded"]
    named = sum(count for label, count in difference["rom"].items()
                if label.endswith(" fixtureProbe"))
    result = {"expected_bytes": PROBE_BYTES, "rom_unpadded_delta": grown,
              "attributed_to_probe": named,
              "rom_packaged_delta": difference["totals"]["rom_packaged"]}
    if (grown, named, result["rom_packaged_delta"]) != (PROBE_BYTES, PROBE_BYTES, 0):
        raise report.Failed(f"retained data was not measured as expected: {result}")
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--platform", help="Docker platform, for example linux/amd64")
    args = parser.parse_args()
    fixtures = {**FIXTURES, "probe": f"FIXTURE_PROBE={PROBE_BYTES}"}

    def body(result: dict) -> None:
        staged = sdk.OUT / "input"
        result["revision"] = sdk.run("git", "rev-parse", "HEAD").strip()
        result["dirty"] = bool(sdk.run("git", "status", "--porcelain", "--",
                                       *sdk.SDK_INPUTS, *sdk.TEST_INPUTS).strip())
        result["inputs"] = sdk.stage(staged)
        result["fixtures"] = fixtures
        toolchain = sdk.Toolchain(staged, args.platform)
        result.update(toolchain.describe())
        builds = [sdk.OUT / "build1", sdk.OUT / "build2"]
        for output, work in zip(builds, sdk.WORK_DIRS):
            toolchain.build(staged, output, fixtures, work)
        first, second = map(sdk.hash_tree, builds)
        result["outputs"] = first
        result["differences"] = {
            name: [first.get(name), second.get(name)]
            for name in sorted(first.keys() | second.keys())
            if first.get(name) != second.get(name)
        }
        if result["differences"]:
            raise report.Failed("differs between builds: " + ", ".join(result["differences"]))
        result["probe"] = check_probe(builds[0])

    result, code = report.execute("build-report", body)
    report.summarize("reproducible build and size check", "build-report", result)
    return code


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Report ROM and RAM usage per fixture, or compare them with another revision.

  size.py report
  size.py compare --base <commit> [--expect-zero]

Deltas are candidate (working tree) minus baseline. Exit status: 0 passed,
1 failed, 2 required infrastructure unavailable.
"""
from __future__ import annotations

import argparse
import sys

import measure
import report
import sdk
from build import FIXTURES

UNITS = "bytes"


def measure_revision(name: str, revision: str | None, platform: str | None) -> dict:
    staged = sdk.OUT / name / "input"
    output = sdk.OUT / name / "build"
    inputs = sdk.stage(staged, revision)
    toolchain = sdk.Toolchain(staged, platform)
    toolchain.build(staged, output, FIXTURES)
    library = (output / "lib/symbols.txt").read_text()
    return {
        **toolchain.describe(),
        "inputs": inputs,
        "artifacts": str(output),
        "fixtures": {fixture: {"define": define, **measure.measure(output / fixture, library)}
                     for fixture, define in FIXTURES.items()},
    }


def feature_costs(fixtures: dict) -> dict:
    """Cost of each fixture relative to the minimal one, within one revision."""
    return {name: {key: data["totals"][key] - fixtures["minimal"]["totals"][key]
                   for key in ("rom_unpadded", "ram_static")}
            for name, data in fixtures.items() if name != "minimal"}


def print_report(result: dict) -> None:
    for name, data in result["fixtures"].items():
        totals = data["totals"]
        print(f"\n{name}: ROM {totals['rom_unpadded']} unpadded, "
              f"{totals['rom_packaged']} packaged; static RAM {totals['ram_static']} (bytes)")
        print(f"  ROM bytes without a known source object: {totals['rom_without_owner']}")
        print("  by category: " + ", ".join(
            f"{key} {value}" for key, value in data["rom_categories"].items()))
        print("  largest items:")
        for item in sorted(data["rom"], key=lambda entry: -entry["bytes"])[:10]:
            print(f"    {item['bytes']:6}  {item['name']}  [{item['owner'] or item['category']}]")
    for name, cost in result["feature_costs"].items():
        print(f"\n{name} minus minimal: ROM {cost['rom_unpadded']:+}, RAM {cost['ram_static']:+}")


def print_comparison(result: dict) -> None:
    for name, data in result["deltas"].items():
        totals = data["totals"]
        print(f"\n{name}: ROM {totals['rom_unpadded']:+} unpadded, "
              f"{totals['rom_packaged']:+} packaged; static RAM {totals['ram_static']:+} (bytes)")
        for label, value in sorted(data["rom"].items(), key=lambda pair: -abs(pair[1]))[:10]:
            print(f"    {value:+6}  {label}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=["report", "compare"])
    parser.add_argument("--base", help="commit to compare the working tree with")
    parser.add_argument("--expect-zero", action="store_true",
                        help="fail if any size differs")
    parser.add_argument("--platform", help="Docker platform, for example linux/amd64")
    args = parser.parse_args()
    if args.action == "compare" and not args.base:
        parser.error("compare needs --base <commit>")
    name = "size-report" if args.action == "report" else "compare-report"

    def body(result: dict) -> None:
        result["units"] = UNITS
        result["revision"] = sdk.run("git", "rev-parse", "HEAD").strip()
        result["dirty"] = bool(sdk.run("git", "status", "--porcelain", "--",
                                       *sdk.SDK_INPUTS, *sdk.TEST_INPUTS).strip())
        if args.action == "report":
            result.update(measure_revision("candidate", None, args.platform))
            result["feature_costs"] = feature_costs(result["fixtures"])
            return
        try:
            base = sdk.run("git", "rev-parse", "--verify", f"{args.base}^{{commit}}").strip()
        except sdk.subprocess.CalledProcessError as error:
            raise report.Failed(f"unknown base commit: {args.base}") from error
        result["base_revision"] = base
        result["baseline"] = measure_revision("baseline", base, args.platform)
        result["candidate"] = measure_revision("candidate", None, args.platform)
        before, after = result["baseline"]["fixtures"], result["candidate"]["fixtures"]
        result["deltas"] = {key: measure.delta(before[key], after[key]) for key in FIXTURES}
        if args.expect_zero:
            changed = [key for key, data in result["deltas"].items()
                       if any(data["totals"].values()) or data["rom"] or data["ram"]]
            if changed:
                raise report.Failed("sizes differ in: " + ", ".join(changed))

    result, code = report.execute(name, body)
    if "feature_costs" in result:
        print_report(result)
    if "deltas" in result:
        print_comparison(result)
    report.summarize(name.replace("-", " "), name, result)
    return code


if __name__ == "__main__":
    sys.exit(main())

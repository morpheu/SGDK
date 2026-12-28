#!/usr/bin/env python3
"""Check the working tree against the reviewed sizes and emulator expectations.

Sizes are in tests/cases/sizes.json, in bytes, and must match exactly: builds are
reproducible. Screens and counters are in tests/cases/emulator.json. Neither file
is ever updated automatically.

Exit status: 0 passed, 1 failed, 2 required infrastructure unavailable.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys

import report
import sdk
import size

EXPECTED = sdk.ROOT / "tests" / "cases" / "sizes.json"


def evaluate(expected: dict, observed: dict) -> list[str]:
    """Return one message for each size that differs from the reviewed value."""
    failures = []
    for fixture, values in expected.items():
        for key, value in values.items():
            found = observed.get(fixture, {}).get(key)
            if found is None:
                failures.append(f"{fixture} {key}: not measured")
            elif found != value:
                failures.append(f"{fixture} {key}: {found}, expected {value} ({found - value:+})")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--platform", help="Docker platform, for example linux/amd64")
    args = parser.parse_args()
    options = ["--platform", args.platform] if args.platform else []

    def body(result: dict) -> None:
        result["revision"] = sdk.run("git", "rev-parse", "HEAD").strip()
        result["units"] = size.UNITS
        expected = json.loads(EXPECTED.read_text())
        measured = size.measure_revision("candidate", None, args.platform)
        result.update({key: measured[key] for key in ("image", "tools", "inputs", "artifacts")})
        observed = {name: data["totals"] for name, data in measured["fixtures"].items()}
        result["expected_sizes"] = expected
        result["sizes"] = observed
        result["size_failures"] = evaluate(expected, observed)

        # A wrong expectation must be detected, or the check proves nothing.
        wrong = {"minimal": {"rom_unpadded": observed["minimal"]["rom_unpadded"] + 1}}
        if not evaluate(wrong, observed):
            raise report.Failed("a deliberately wrong size was not detected")

        emulator = subprocess.run([sys.executable, "tests/runner/emulator.py", *options],
                                  cwd=sdk.ROOT)
        result["emulator_report"] = str(sdk.OUT / "emulator-report.json")
        if emulator.returncode == report.EXIT_CODES["unavailable"]:
            raise sdk.Unavailable("the emulator checks could not run")
        failed = ["sizes"] if result["size_failures"] else []
        failed += ["emulator"] if emulator.returncode else []
        if failed:
            raise report.Failed("failed: " + ", ".join(failed))

    result, code = report.execute("regression-report", body)
    for failure in result.get("size_failures", []):
        print(f"size: {failure}")
    report.summarize("regression", "regression-report", result)
    return code


if __name__ == "__main__":
    sys.exit(main())

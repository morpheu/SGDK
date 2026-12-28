"""Compile every sample in release and debug.

    python3 tests/runner/samples.py [--platform linux/amd64]
"""
from __future__ import annotations

import argparse
import shutil

import report
import sdk

WORK = sdk.OUT / "samples"


def parse(results: str) -> dict[str, dict[str, str]]:
    samples: dict[str, dict[str, str]] = {}
    for line in results.splitlines():
        sample, profile, status = line.split()
        samples.setdefault(sample, {})[profile] = status
    return samples


def failures(samples: dict[str, dict[str, str]]) -> list[str]:
    return [f"{sample} ({profile})" for sample, profiles in sorted(samples.items())
            for profile, status in profiles.items() if status != "passed"]


def build(platform: str | None) -> dict[str, dict[str, str]]:
    staged, output = WORK / "input", WORK / "build"
    sdk.stage(staged)
    for name in sdk.working_files(["sample", "tools/xgmtool"]):
        target = staged / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(sdk.ROOT / name, target)
    toolchain = sdk.Toolchain(staged, platform)

    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    container = sdk.run(
        "docker", "create", *toolchain.options, "--network", "none", toolchain.tag,
        "/input/tests/docker/build-samples.sh", "/input", "/work/sample", "/output").strip()
    try:
        sdk.run("docker", "cp", f"{staged}/.", f"{container}:/input")
        sdk.run("docker", "start", "--attach", container, log=WORK / "build.log")
        sdk.run("docker", "cp", f"{container}:/output/.", str(output))
    finally:
        sdk.run("docker", "rm", "--force", container)
    return parse((output / "results.txt").read_text())


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--platform", help="Docker platform, for example linux/amd64")
    args = parser.parse_args()

    def body(result: dict) -> None:
        result["samples"] = build(args.platform)
        failed = failures(result["samples"])
        print(f"{len(result['samples'])} samples, {len(failed)} failed builds")
        if failed:
            raise report.Failed("samples did not compile: " + ", ".join(failed))

    result, status = report.execute("samples-report", body)
    report.summarize("samples", "samples-report", result)
    return status


if __name__ == "__main__":
    raise SystemExit(main())

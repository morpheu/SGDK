#!/usr/bin/env python3
"""Build SGDK and the fixtures twice from clean directories and compare hashes.

Exit status: 0 passed, 1 failed (build error or differing output),
2 required infrastructure unavailable. The same outcome is in the JSON report.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tests" / "out"
STAGE = OUT / "input"
FIXTURES = {"minimal": "", "text": "FIXTURE_TEXT"}
# Everything the build reads. Changing this list changes the recorded inputs.
INPUTS = [
    "bin/*.jar", "common.mk", "makefile.gen", "makelib.gen", "md.ld",
    "inc", "src", "res", "lib/libgcc.a", "tools/sjasm", "tools/bintos",
    "tests/docker", "tests/fixtures",
]
# Deliberately different paths, so that output depending on them is detected.
WORK_DIRS = ["/work/a", "/tmp/second-build-with-a-longer-path"]


class Unavailable(Exception):
    pass


def run(*command: str, log: Path | None = None) -> str:
    try:
        if log is None:
            return subprocess.run(command, cwd=ROOT, check=True, capture_output=True,
                                  text=True).stdout
        with log.open("w") as stream:
            subprocess.run(command, cwd=ROOT, check=True, stdout=stream,
                           stderr=subprocess.STDOUT)
        return ""
    except FileNotFoundError as error:
        raise Unavailable(f"{command[0]} not found") from error


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def stage_inputs() -> dict[str, str]:
    """Copy tracked and non-ignored files to a fresh directory and hash them."""
    names = run("git", "ls-files", "-z", "--cached", "--others", "--exclude-standard",
                "--", *INPUTS).split("\0")
    shutil.rmtree(STAGE, ignore_errors=True)
    hashes = {}
    for name in sorted(filter(None, names)):
        source = ROOT / name
        if not source.is_file():  # deleted in the working tree
            continue
        target = STAGE / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
        hashes[name] = sha256(target)
    return hashes


def build_image(platform: str | None, report: dict) -> str:
    tag = "sgdk-fork-toolchain" + (f":{platform.split('/')[-1]}" if platform else "")
    options = ["--platform", platform] if platform else []
    try:
        run("docker", "info")
        run("docker", "build", *options, "--target", "toolchain", "-t", tag,
            "-f", str(STAGE / "tests/docker/Dockerfile"), str(STAGE),
            log=OUT / "image.log")
    except subprocess.CalledProcessError as error:
        raise Unavailable("Docker or the toolchain image is unavailable, "
                          f"see {OUT / 'image.log'}") from error
    report["image"] = run("docker", "image", "inspect", "-f", "{{.Id}}", tag).strip()
    versions = run("docker", "run", "--rm", *options, tag, "sh", "-c",
                   "uname -m; m68k-linux-gnu-gcc -dumpfullversion; "
                   "m68k-linux-gnu-ld -v; make -v | head -1; java -version 2>&1 | head -1")
    report["tools"] = dict(zip(("arch", "gcc", "binutils", "make", "java"),
                               versions.splitlines()))
    return tag


def build_once(tag: str, platform: str | None, index: int) -> dict[str, str]:
    output = OUT / f"build{index + 1}"
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    options = ["--platform", platform] if platform else []
    run("docker", "run", "--rm", *options, "--network", "none",
        "-v", f"{STAGE}:/input:ro", "-v", f"{output}:/output", tag,
        "/input/tests/docker/build-fixtures.sh", "/input", WORK_DIRS[index], "/output",
        *(f"{name}={define}" for name, define in FIXTURES.items()),
        log=OUT / f"build{index + 1}.log")
    return {path.relative_to(output).as_posix(): sha256(path)
            for path in sorted(output.rglob("*")) if path.is_file()}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--platform", help="Docker platform, for example linux/amd64")
    args = parser.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    report: dict = {"schema_version": 1, "command": " ".join(["build.py", *sys.argv[1:]])}
    status, code = "passed", 0
    try:
        report["revision"] = run("git", "rev-parse", "HEAD").strip()
        report["dirty"] = bool(run("git", "status", "--porcelain", "--", *INPUTS).strip())
        report["inputs"] = stage_inputs()
        report["fixtures"] = FIXTURES
        tag = build_image(args.platform, report)
        first, second = (build_once(tag, args.platform, i) for i in range(2))
        report["outputs"] = first
        report["differences"] = {
            name: [first.get(name), second.get(name)]
            for name in sorted(first.keys() | second.keys())
            if first.get(name) != second.get(name)
        }
        if report["differences"]:
            status, code = "failed", 1
    except Unavailable as error:
        status, code, report["error"] = "unavailable", 2, str(error)
    except subprocess.CalledProcessError as error:
        status, code = "failed", 1
        report["error"] = f"command failed with status {error.returncode}, see logs in {OUT}"

    report["status"] = status
    path = OUT / "build-report.json"
    path.write_text(json.dumps(report, indent=2) + "\n")

    print(f"reproducible build: {status}")
    if "error" in report:
        print(f"  {report['error']}")
    for name in report.get("differences", {}):
        print(f"  differs between builds: {name}")
    for name, digest in report.get("outputs", {}).items():
        if name.endswith("rom.bin"):
            print(f"  {name}: {(OUT / 'build1' / name).stat().st_size} bytes, {digest[:16]}")
    print(f"  report: {path}")
    return code


if __name__ == "__main__":
    sys.exit(main())

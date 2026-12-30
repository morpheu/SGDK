"""Stage source trees and build them in the pinned toolchain image."""
from __future__ import annotations

import fnmatch
import hashlib
import io
import shutil
import subprocess
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "tests" / "out"
# Deliberately different paths, so that output depending on them is detected.
WORK_DIRS = ["/work/a", "/tmp/second-build-with-a-longer-path"]
# Everything the build reads. Changing this list changes the recorded inputs.
SDK_INPUTS = [
    "bin/*.jar", "common.mk", "makefile.gen", "makelib.gen", "md.ld",
    "inc", "src", "res", "lib/libgcc.a", "tools/sjasm", "tools/bintos", "tools/xgmtool",
]
TEST_INPUTS = ["tests/docker", "tests/fixtures"]


class Unavailable(Exception):
    """Required infrastructure is missing."""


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


def hash_tree(directory: Path) -> dict[str, str]:
    return {path.relative_to(directory).as_posix(): sha256(path)
            for path in sorted(directory.rglob("*")) if path.is_file()}


def working_files(paths: list[str]) -> list[str]:
    """Tracked and non-ignored files of the working tree."""
    names = run("git", "ls-files", "-z", "--cached", "--others", "--exclude-standard",
                "--", *paths).split("\0")
    return sorted(name for name in names if name and (ROOT / name).is_file())


def stage(destination: Path, revision: str | None = None) -> dict[str, str]:
    """Copy the build inputs to a fresh directory and return their hashes.

    With a revision, the SDK comes from that commit. The toolchain definition and
    the fixtures always come from the working tree, so both sides of a comparison
    are built the same way.
    """
    shutil.rmtree(destination, ignore_errors=True)
    destination.mkdir(parents=True)
    current = TEST_INPUTS if revision else SDK_INPUTS + TEST_INPUTS
    for name in working_files(current):
        target = destination / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / name, target)
    if revision:
        tracked = run("git", "ls-tree", "-r", "-z", "--name-only", revision).split("\0")
        names = [name for name in tracked if name and any(
            fnmatch.fnmatchcase(name, path) or name.startswith(path + "/")
            for path in SDK_INPUTS)]
        archive = subprocess.run(["git", "archive", "--format=tar", revision, "--", *names],
                                 cwd=ROOT, check=True, capture_output=True).stdout
        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
            tar.extractall(destination)
    return hash_tree(destination)


class Toolchain:
    def __init__(self, staged: Path, platform: str | None) -> None:
        self.options = ["--platform", platform] if platform else []
        self.tag = "sgdk-fork-toolchain" + (f":{platform.split('/')[-1]}" if platform else "")
        OUT.mkdir(parents=True, exist_ok=True)
        try:
            run("docker", "info")
            run("docker", "build", *self.options, "--target", "toolchain", "-t", self.tag,
                "-f", str(staged / "tests/docker/Dockerfile"), str(staged),
                log=OUT / "image.log")
        except subprocess.CalledProcessError as error:
            raise Unavailable("Docker or the toolchain image is unavailable, "
                              f"see {OUT / 'image.log'}") from error

    def describe(self) -> dict:
        versions = run("docker", "run", "--rm", *self.options, self.tag, "sh", "-c",
                       "uname -m; m68k-linux-gnu-gcc -dumpfullversion; "
                       "m68k-linux-gnu-ld -v; make -v | head -1; java -version 2>&1 | head -1")
        return {
            "image": run("docker", "image", "inspect", "-f", "{{.Id}}", self.tag).strip(),
            "tools": dict(zip(("arch", "gcc", "binutils", "make", "java"),
                              versions.splitlines())),
        }

    def build(self, staged: Path, output: Path, fixtures: dict[str, str],
              work: str = WORK_DIRS[0]) -> None:
        """Run build-fixtures.sh in a container and copy its output to output.

        Files go in and out with docker cp. Bind mounts of directories that were
        just recreated can show stale contents with Docker on macOS.
        """
        shutil.rmtree(output, ignore_errors=True)
        output.mkdir(parents=True)
        container = run(
            "docker", "create", *self.options, "--network", "none", self.tag,
            "/input/tests/docker/build-fixtures.sh", "/input", work, "/output",
            *(f"{name}={define}" for name, define in fixtures.items())).strip()
        try:
            run("docker", "cp", f"{staged}/.", f"{container}:/input")
            run("docker", "start", "--attach", container,
                log=output.parent / f"{output.name}.log")
            run("docker", "cp", f"{container}:/output/.", str(output))
        finally:
            run("docker", "rm", "--force", container)

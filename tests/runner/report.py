"""Common shape of the JSON reports and of the exit status."""
from __future__ import annotations

import json
import subprocess
import sys
from typing import Callable

from sdk import OUT, Unavailable

SCHEMA_VERSION = 1
EXIT_CODES = {"passed": 0, "failed": 1, "unavailable": 2}


class Failed(Exception):
    """A check did not pass."""


def execute(name: str, body: Callable[[dict], None]) -> tuple[dict, int]:
    """Run body, record the outcome and write tests/out/<name>.json."""
    OUT.mkdir(parents=True, exist_ok=True)
    report: dict = {"schema_version": SCHEMA_VERSION,
                    "command": " ".join([name, *sys.argv[1:]])}
    status = "passed"
    try:
        body(report)
    except Unavailable as error:
        status, report["error"] = "unavailable", str(error)
    except Failed as error:
        status, report["error"] = "failed", str(error)
    except subprocess.CalledProcessError as error:
        status = "failed"
        report["error"] = f"command failed with status {error.returncode}, see the *.log files under {OUT}"
    except ValueError as error:
        status, report["error"] = "failed", str(error)
    report["status"] = status
    (OUT / f"{name}.json").write_text(json.dumps(report, indent=2) + "\n")
    return report, EXIT_CODES[status]


def summarize(title: str, name: str, report: dict) -> None:
    print(f"{title}: {report['status']}")
    if "error" in report:
        print(f"  {report['error']}")
    print(f"  report: {OUT / (name + '.json')}")

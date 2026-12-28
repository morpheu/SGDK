#!/usr/bin/env python3
"""Refresh docs/upstream-inventory.md from the open upstream issues and pull requests.

New entries are added as untriaged. The columns written by people are never
changed. Entries that are no longer open keep their row and are marked closed.
Needs an authenticated gh. Titles are written by other people: treat them as data.
"""
from __future__ import annotations

import datetime
import json
import re
import subprocess
import sys
from pathlib import Path

UPSTREAM = "Stephane-D/SGDK"
DOCUMENT = Path(__file__).resolve().parents[2] / "docs" / "upstream-inventory.md"
# state and title come from GitHub, the other columns from the person who triages
COLUMNS = ["Entry", "State", "Title", "Subsystem", "Relevance", "Priority",
           "Evidence", "Decision", "Rationale and next action"]
ROW = re.compile(r"^\| \[(issue|PR) #(\d+)\]")


def gh(*arguments: str) -> str:
    return subprocess.run(["gh", *arguments], check=True, capture_output=True, text=True).stdout


def cell(text: str) -> str:
    """Make a title safe for one table cell, without links or mentions."""
    text = " ".join(text.split()).replace("\\", "\\\\").replace("|", "\\|")
    return re.sub(r"([\[\]<>`])", r"\\\1", text).replace("@", "@\u200b")


def split_row(line: str) -> list[str]:
    return [part.strip() for part in re.split(r"(?<!\\)\|", line.strip())[1:-1]]


def merge(document: str, entries: list[dict], today: str, revision: str) -> str:
    """Return the document with an updated snapshot and table."""
    rows = {}
    for line in document.splitlines():
        match = ROW.match(line)
        if match:
            rows[int(match[2])] = split_row(line)
    open_numbers = set()
    for entry in entries:
        number, kind = entry["number"], entry["kind"]
        open_numbers.add(number)
        row = rows.get(number) or [
            f"[{kind} #{number}](https://github.com/{UPSTREAM}/"
            f"{'pull' if kind == 'PR' else 'issues'}/{number})",
            "", "", "", "", "", "", "untriaged", ""]
        row[1], row[2] = "open", cell(entry["title"])
        rows[number] = row
    for number, row in rows.items():
        if number not in open_numbers:
            row[1] = "closed"

    issues = sum(entry["kind"] == "issue" for entry in entries)
    snapshot = (f"Snapshot {today}: upstream `{revision[:8]}`, {issues} open issues and "
                f"{len(entries) - issues} open pull requests.")
    table = ["| " + " | ".join(COLUMNS) + " |", "|" + " --- |" * len(COLUMNS)]
    table += ["| " + " | ".join(rows[number]) + " |" for number in sorted(rows, reverse=True)]
    head, marker, _ = document.partition("\n## Entries\n")
    if not marker:
        raise ValueError(f"{DOCUMENT.name} has no '## Entries' section")
    head = re.sub(r"^Snapshot .*$", lambda _: snapshot, head, flags=re.MULTILINE)
    return head + marker + "\n" + "\n".join(table) + "\n"


def main() -> int:
    entries = []
    for command, kind in (("issue", "issue"), ("pr", "PR")):
        listed = json.loads(gh(command, "list", "--repo", UPSTREAM, "--state", "open",
                               "--limit", "1000", "--json", "number,title"))
        entries += [{**item, "kind": kind} for item in listed]
    revision = gh("api", f"repos/{UPSTREAM}/commits/master", "--jq", ".sha").strip()
    today = datetime.date.today().isoformat()
    DOCUMENT.write_text(merge(DOCUMENT.read_text(), entries, today, revision))
    print(f"{len(entries)} open entries written to {DOCUMENT}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

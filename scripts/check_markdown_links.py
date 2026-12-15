#!/usr/bin/env python3
# Copyright 2026 Mocktail Project Authors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0

"""Report local Markdown links that point at missing files.

External links and same-page anchors are not fetched. Links are resolved
relative to the document that contains them, as GitHub does.
"""

from __future__ import annotations

import argparse
from pathlib import Path
import re
import sys
import urllib.parse

LINK = re.compile(r"\[[^\]]*\]\(([^)]+)\)")
SKIP_DIRECTORIES = {
    ".git",
    ".flatpak-builder",
    "_deps",
    "build",
    "build-test",
    "dist",
    "out",
    "third_party",
}


def _skipped(path: Path) -> bool:
    return any(part in SKIP_DIRECTORIES or part.startswith("build-")
               for part in path.parts)


def markdown_files(root: Path) -> list[Path]:
    return sorted(path for path in root.rglob("*.md")
                  if not _skipped(path.relative_to(root)))


def broken_links(root: Path) -> list[str]:
    problems: list[str] = []
    for document in markdown_files(root):
        text = document.read_text(encoding="utf-8", errors="replace")
        for match in LINK.finditer(text):
            target = match.group(1).strip()
            if not target or target.startswith(("http://", "https://",
                                                "mailto:", "#")):
                continue
            target = target.split("#", 1)[0].strip("<>")
            if not target:
                continue
            resolved = (document.parent / urllib.parse.unquote(target)).resolve()
            if not resolved.exists():
                problems.append(
                    f"{document.relative_to(root)}: missing link target "
                    f"{target!r}")
    return problems


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path,
                        default=Path(__file__).resolve().parents[1])
    arguments = parser.parse_args(argv)
    problems = broken_links(arguments.root.resolve())
    for problem in problems:
        print(problem, file=sys.stderr)
    if problems:
        print(f"{len(problems)} broken Markdown link(s)", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

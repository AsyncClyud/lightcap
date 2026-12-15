#!/usr/bin/env python3
# Copyright 2026 Mocktail Project Authors
# Licensed under the Apache License, Version 2.0.

from __future__ import annotations

import importlib.util
from pathlib import Path
import tempfile
import unittest


SCRIPT = Path(__file__).parents[1] / "scripts/check_markdown_links.py"
SPEC = importlib.util.spec_from_file_location("check_markdown_links", SCRIPT)
assert SPEC is not None and SPEC.loader is not None
links = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(links)


class MarkdownLinksTest(unittest.TestCase):
    def test_accepts_existing_local_and_external_links(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "docs").mkdir()
            (root / "docs" / "guide.md").write_text("# Guide\n")
            (root / "README.md").write_text(
                "[guide](docs/guide.md#section)\n"
                "[site](https://example.com/missing)\n"
                "[anchor](#local)\n"
            )
            self.assertEqual(links.broken_links(root), [])

    def test_reports_missing_local_target(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "README.md").write_text("[gone](docs/gone.md)\n")
            problems = links.broken_links(root)
            self.assertEqual(len(problems), 1)
            self.assertIn("docs/gone.md", problems[0])

    def test_ignores_vendored_directories(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "third_party").mkdir()
            (root / "third_party" / "NOTES.md").write_text(
                "[gone](missing.md)\n"
            )
            self.assertEqual(links.broken_links(root), [])


if __name__ == "__main__":
    unittest.main()

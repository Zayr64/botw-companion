#!/usr/bin/env python3
"""Compile a private, already translated Korok guide into a local include."""

import argparse
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("translations", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    hints = json.loads(args.translations.read_text(encoding="utf-8"))
    if not isinstance(hints, dict) or set(hints) != {str(index) for index in range(1, 901)}:
        parser.error("provide a JSON object with exactly the keys 1 through 900")
    rows = []
    for index in range(1, 901):
        hint = hints[str(index)]
        if not isinstance(hint, str) or not hint.strip() or any(ch in hint for ch in "\0\r\n"):
            parser.error(f"invalid hint {index}")
        rows.append(f"    {json.dumps(hint, ensure_ascii=False)}, // {index}\n")
    args.output.write_text("".join(rows), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Compile a user-supplied bilingual tower and fountain guide."""

import argparse
import json
from pathlib import Path
from zlib import crc32


def quote(text):
    if not isinstance(text, str) or not text.strip() or any(ch in text for ch in "\0\r\n"):
        raise ValueError("guide fields must be nonempty single-line text")
    return json.dumps(text, ensure_ascii=False)


def table(rows, count, record, name, fields):
    if not isinstance(rows, list) or len(rows) != count:
        raise ValueError(f"{name} requires {count} guide entries")
    flags = set()
    lines = [f"constexpr {record} {name}[] = {{"]
    for row in rows:
        if set(row) != {"flag", *fields}:
            raise ValueError(f"invalid columns for {name}")
        flag = row["flag"]
        if isinstance(flag, str) and flag.isascii() and flag:
            flag = crc32(flag.encode("ascii"))
        if type(flag) is not int or not 0 < flag <= 0xFFFFFFFF or flag in flags:
            raise ValueError(f"invalid or repeated flag in {name}")
        flags.add(flag)
        texts = ", ".join(quote(row[key]) for key in fields)
        lines.append(f"    {{0x{flag:08x}, {texts}}},")
    return "\n".join([*lines, "};", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = json.loads(args.input.read_text(encoding="utf-8"))
    tower = table(data["towers"], 15, "TowerGuide", "TowerGuides",
                  ("placeEn", "placeRu", "ascentEn", "ascentRu"))
    fountain = table(data["fountains"], 5, "FountainGuide", "FountainGuides",
                      ("residentEn", "residentRu", "placeEn", "placeRu"))
    fees = data["offering"]
    if not isinstance(fees, list) or len(fees) != 4 or any(type(fee) is not int or fee <= 0 for fee in fees):
        parser.error("offering must contain four positive fountain prices")
    fee = data["horseGodOffering"]
    if type(fee) is not int or fee <= 0:
        parser.error("horseGodOffering must be a positive price")
    fountain += f"constexpr int FairyOffering[] = {{{', '.join(map(str, fees))}}};\n"
    fountain += "constexpr int GreatFairyCount = sizeof(FairyOffering) / sizeof(*FairyOffering);\n"
    fountain += f"constexpr int MalanyaOffering = {fee};\n"
    for name, text in (("TowerGuides", tower), ("FountainGuides", fountain)):
        (args.output / f"{name}.inc").write_text(text, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

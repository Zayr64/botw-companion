#!/usr/bin/env python3
"""Resolve the tower and fountain markers using local map objects."""

import argparse
import math
import re
from pathlib import Path
from zlib import crc32

from gen_quests import map_units


ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("dlc", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    baseline = (ROOT / "source/Data.cpp").read_text(encoding="utf-8")
    rows = {int(flag): name for flag, name in re.findall(
        r'Data::Location\((\d+), "([^"]+Tower|Great Fairy Fountain|Malanya Spring)"', baseline)}
    if len(rows) != 20:
        raise ValueError(f"expected 20 tracked landmarks, found {len(rows)}")
    positions = {}
    fairy_actors = []
    for objects in map_units(args.romfs, args.dlc).values():
        for obj in objects:
            flag = obj.get("!Parameters", {}).get("SaveFlag", "")
            if obj.get("UnitConfigName") == "GreatFairyBeforeRevival":
                fairy_actors.append(tuple(map(float, obj["Translate"])))
            if obj.get("UnitConfigName") == "LinkTagAnd" and isinstance(flag, str):
                key = crc32(flag.encode("utf-8"))
                if key in rows:
                    if key in positions:
                        raise ValueError(f"duplicate landmark save flag: {flag}")
                    positions[key] = tuple(map(float, obj["Translate"]))
    if set(positions) != set(rows) or len(fairy_actors) != 5:
        raise ValueError("the local map lacks the expected tower or fountain actors")
    for key, name in rows.items():
        if not name.endswith("Tower"):
            x, _, z = positions[key]
            positions[key] = min(fairy_actors, key=lambda point: math.hypot(point[0] - x, point[2] - z))
    result = "".join(f"    {{0x{key:08x}, {x:.2f}f, {z:.2f}f}},\n" for key, (x, _, z) in sorted(positions.items()))
    args.output.write_text(result, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Prepare catalog icons from the user's local item and Compendium images."""

import argparse
import re
import sys
from pathlib import Path

import oead
from PIL import Image, ImageOps

from gen_ru_map_names import ROOT

sys.path.insert(0, str(ROOT / "compendium/tools"))
from gen_icons import ITEM_SIZE, bntx


def actors(cards, file):
    source = (cards / file).read_text(encoding="utf-8")
    return re.findall(r"^\s*\{\d+, \"(\w+)\",.*// \1$", source, re.M)


def icon_paths(cards):
    return {f"items/{key}.png" for key in actors(cards, "WeaponCardsData.inc")} | {
        f"wildlife/{key}.jpg" for key in actors(cards, "WildlifeCardsData.inc")
    } | {f"ui/tab-{name}.png" for name in ("weapons", "wildlife", "treasure")}


def generate(romfs, output, cards):
    for folder in ("items", "wildlife", "ui"):
        (output / folder).mkdir(parents=True, exist_ok=True)
    weapons = actors(cards, "WeaponCardsData.inc")
    creatures = actors(cards, "WildlifeCardsData.inc")
    assert len(set(weapons)) == len(weapons) == 187
    assert len(set(creatures)) == len(creatures) == 83
    for key in weapons:
        target = output / "items" / f"{key}.png"
        if target.is_file():
            continue
        path = romfs / "UI/StockItem" / f"{key}.sbitemico"
        _, width, height, rgba = bntx.textures(bytes(oead.yaz0.decompress(path.read_bytes())))[0]
        image = Image.frombytes("RGBA", (width, height), rgba)
        image.thumbnail((ITEM_SIZE, ITEM_SIZE), Image.Resampling.LANCZOS)
        image.save(target, optimize=True)
    for key in creatures:
        path = romfs / "UI/PictureBook" / f"{key}.jpg"
        with Image.open(path) as image:
            ImageOps.fit(image.convert("RGB"), (80, 80)).save(output / "wildlife" / f"{key}.jpg", quality=88)
    tabs = {
        "weapons": output / "items/Weapon_Sword_070.png",
        "wildlife": output / "wildlife/Animal_Deer_A.jpg",
        "treasure": romfs / "UI/PictureBook/TBox_Field_Iron.jpg",
    }
    for name, path in tabs.items():
        with Image.open(path) as image:
            icon = image.convert("RGBA")
            icon.thumbnail((64, 64), Image.Resampling.LANCZOS)
            icon.save(output / "ui" / f"tab-{name}.png", optimize=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cards", required=True, type=Path)
    args = parser.parse_args()
    generate(args.romfs, args.output, args.cards)
    print(f"Verified files for {len(icon_paths(args.cards))} catalog icons.")

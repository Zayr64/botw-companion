#!/usr/bin/env python3
"""Generate Companion data locally from already extracted game files."""

import argparse
import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
LOCAL_DATA = ROOT / "local-data"


def run(script, *args, stdout=None):
    command = [sys.executable, "-B", str(ROOT / script), *map(str, args)]
    if stdout is None:
        subprocess.run(command, cwd=ROOT, check=True)
    else:
        with stdout.open("wb") as stream:
            subprocess.run(command, cwd=ROOT, stdout=stream, check=True)


def optional(option, path):
    return [option, path] if path else []


def build(args, staging):
    tables = staging / "include"
    tables.mkdir()
    switch = staging / "switch"
    game = switch / "botw-companion"
    compendium = switch / "botw-compendium"
    map_data = switch / "botw-unexplored"
    for folder in (game, compendium, map_data):
        folder.mkdir(parents=True)

    for suffix, pack in (("en", "USen"), ("ru", "EUru")):
        run("tools/gen_quests.py", args.romfs, args.dlc, "--game-language", pack,
            *optional("--rewards", getattr(args, "rewards_" + suffix)), stdout=map_data / f"quests.{suffix}.txt")
        run("tools/gen_shrine_texts.py", args.romfs, "--game-language", pack,
            stdout=game / f"shrines.{suffix}.txt")
        run("compendium/tools/gen_cook_data.py", args.romfs, compendium / f"cook-data.{suffix}.txt", args.dlc,
            "--game-language", pack, *optional("--quests-consume", getattr(args, "consume_" + suffix)))

    if args.only_sd:
        return
    for generator, name in (("gen_ru_map_names", "RussianMapNames"),
                            ("gen_memory_cards", "MemoryCardsData"),
                            ("gen_weapon_cards", "WeaponCardsData"),
                            ("gen_wildlife_cards", "WildlifeCardsData")):
        run(f"tools/{generator}.py", args.romfs, tables / f"{name}.inc")
    for generator, name in (("gen_camp_cards", "CampCardsData"),
                            ("gen_npc_cards", "NpcCardsData"),
                            ("gen_wall_cards", "WallCardsData")):
        run(f"tools/{generator}.py", args.romfs, args.dlc, tables / f"{name}.inc")
    run("tools/gen_treasure_cards.py", args.romfs, args.dlc,
        tables / "TreasureCardsData.inc", tables / "TreasureMapSources.inc")
    run("tools/gen_landmark_positions.py", args.romfs, args.dlc, tables / "LandmarkPositions.inc")
    run("tools/extend_material_places.py", args.romfs, compendium / "cook-data.en.txt",
        ROOT / "source/MaterialPlacesData.cpp", tables / "MaterialPlacesOverride.inc")

    if args.guide:
        run("tools/gen_local_guides.py", args.guide, tables)
    if args.korok:
        run("tools/gen_local_korok_hints.py", args.korok, tables / "RussianKorokHints.inc")
    if args.catalog_icons:
        run("tools/gen_catalog_icons.py", args.romfs, compendium / "icons", "--cards", tables)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--romfs", required=True, type=Path, help="already extracted base/update ROMFS")
    parser.add_argument("--dlc", required=True, type=Path, help="already extracted DLC ROMFS")
    parser.add_argument("--out", default=LOCAL_DATA, type=Path)
    parser.add_argument("--only-sd", action="store_true", help="generate quests, shrines and cooking tables")
    parser.add_argument("--catalog-icons", action="store_true", help="extract local weapon and creature icons")
    parser.add_argument("--guide", type=Path, help="optional private JSON with reviewed tower and fountain guide text")
    parser.add_argument("--korok", type=Path, help="optional private JSON with reviewed Russian Korok hints")
    for suffix in ("en", "ru"):
        parser.add_argument(f"--rewards-{suffix}", type=Path)
        parser.add_argument(f"--consume-{suffix}", type=Path)
    args = parser.parse_args()
    for name, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, name, value.resolve())
    if ROOT in args.out.parents and args.out != LOCAL_DATA and LOCAL_DATA not in args.out.parents:
        parser.error("output within the checkout must be under the ignored local-data/ directory")
    if args.out == ROOT or args.out.exists():
        parser.error("use a new output directory")
    if not args.romfs.is_dir() or not args.dlc.is_dir():
        parser.error("ROMFS and DLC must be local directories")
    for game_language in ("USen", "EUru"):
        if not (args.romfs / "Pack" / f"Bootup_{game_language}.pack").is_file():
            parser.error(f"ROMFS is missing the {game_language} message pack")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".companion-data-", dir=args.out.parent) as temp:
        staging = Path(temp) / "data"
        staging.mkdir()
        build(args, staging)
        manifest = {file.relative_to(staging).as_posix(): hashlib.sha256(file.read_bytes()).hexdigest()
                    for file in sorted(staging.rglob("*")) if file.is_file()}
        (staging / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        if args.out.exists():
            raise FileExistsError(args.out)
        staging.rename(args.out)
    print(f"Generated {len(manifest)} local files in {args.out}")


if __name__ == "__main__":
    main()

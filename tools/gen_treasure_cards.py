#!/usr/bin/env python3
"""Generate the Treasure Compendium cards from local game placements and drop tables."""

import argparse
import re
from pathlib import Path
from zlib import crc32

import oead

from extend_material_places import read_places
from gen_quests import map_units
from gen_ru_map_names import clean, messages, quoted
from gen_wildlife_cards import COASTS, area_at
from nxfmt import byml, msbt_texts, sarc


ROOT = Path(__file__).resolve().parents[1]
CHEST = "TBox_Field_Iron"
DEPOSITS = (
    ("Obj_Mineral_A_01", ("Obj_Mineral_A_01", "Obj_MineralBury_A_01"), "Ore deposits"),
    ("Obj_Mineral_B_01", ("Obj_Mineral_B_01",), "Rare ore deposits"),
    ("Obj_Mineral_C_01", ("Obj_Mineral_C_01",), "Luminous Stone deposits"),
)
CHEST_CATEGORIES = 6


def catalog(romfs, dlc, source=ROOT):
    boot = sarc((romfs / "Pack/Bootup.pack").read_bytes())
    actors = {row["name"]: row for row in byml((romfs / "Actor/ActorInfo.product.sbyml").read_bytes())["Actors"]}
    names, locations, book = [], [], []
    for locale in ("USen", "EUru"):
        files = messages(romfs, locale)
        names.append({key[:-5]: clean(value) for path, block in files.items() if path.startswith("ActorType/")
                      for key, value in msbt_texts(block).items() if key.endswith("_Name") and clean(value)})
        locations.append({key: clean(value) for key, value in
                          msbt_texts(files["StaticMsg/LocationMarker.msbt"]).items()})
        book.append(msbt_texts(files["LayoutMsg/AppPictureBook_00.msbt"]))

    roster = [CHEST, *(name for name, _, _ in DEPOSITS)]
    flag = "IsRegisteredPictureBook_"
    expected_hashes = {crc32((flag + actor).encode()) for actor in roster}
    progress = (source / "source/ProgressData.cpp").read_text(encoding="utf-8")
    assert expected_hashes == {int(value) for value in re.findall(
        r"\{(\d+)u, static_cast<uint8_t>\(CompendiumCategory::Treasure\)", progress)}
    gamedata = sarc(boot["GameData/gamedata.ssarc"])
    flags = {row["DataName"] for name, block in gamedata.items() if "/bool_data" in name
             for entries in byml(block).values() for row in entries if row["DataName"].startswith(flag)}
    assert {flag + actor for actor in roster} <= flags

    overworld = [obj for objects in map_units(romfs, None).values() for obj in objects]
    regions = {area["AreaNumber"]: "MapArea_" + area["Area"] for area in byml(boot["Ecosystem/AreaData.sbyml"])}
    areas = area_at(boot["Ecosystem/FieldMapArea.sbeco"])
    groups, _, _ = read_places(source / "source/MaterialPlacesData.cpp")
    cards = [(0, names[0][CHEST], names[1][CHEST], book[0]["0020"], book[1]["0020"], 0)]
    sources = []
    rewards = set()

    for kind, (actor, variants, label) in enumerate(DEPOSITS, CHEST_CATEGORIES):
        fixed = [tuple(obj["Translate"]) for obj in overworld if obj.get("UnitConfigName") in variants
                 and not (obj.get("!Parameters") or {}).get("IsHardModeActor")]
        points = {(round(x), round(z)) for x, _, z in fixed}
        group = [index for index, (text, mode, positions) in enumerate(groups)
                 if text == label and mode == "Points" and set(positions) == points]
        assert len(group) == 1, (actor, len(points))
        code = crc32(actor.encode())
        sources.append((code, group[0]))
        area_keys = {regions[area] for x, _, z in fixed if (area := areas(x, z)) in regions}
        assert area_keys
        living = [", ".join(sorted(COASTS[key][lang] if key in COASTS else local[key] for key in area_keys))
                  for lang, local in enumerate(locations)]
        cards.append((code, names[0][actor], names[1][actor], *living, len(points)))

        def drops(name):
            pack = sarc((romfs / f"Actor/Pack/{name}.sbactorpack").read_bytes())
            params = oead.aamp.ParameterIO.from_binary(next(block for key, block in pack.items() if key.endswith(".bdrop")))
            result = {}
            for table in ("Normal", "Happy"):
                if table not in params.objects:
                    continue
                entry = params.objects[table].params
                result[table] = {str(entry[f"ItemName{i:02d}"].v) for i in range(1, entry["ColumnNum"].v + 1)
                                 if entry[f"ItemProbability{i:02d}"].v > 0}
            return result

        table = drops(actor)
        assert table["Normal"] == set(actors[actor]["drops"]["Normal"])
        assert all(drops(variant) == table for variant in variants if variant != actor)
        for item in set.union(*table.values()):
            rewards.add((kind, names[0][item], names[1][item]))

    def chest_loot(objects):
        for obj in objects:
            if not obj.get("UnitConfigName", "").startswith("TBox_"):
                continue
            item = (obj.get("!Parameters") or {}).get("DropActor")
            if item and item not in ("None", "Dummy"):
                yield item

    items = set(chest_loot(overworld))
    if dlc:
        for objects in map_units(romfs, dlc).values():
            items.update(chest_loot(objects))
    for root in [romfs, *([dlc] if dlc else [])]:
        for pack in (root / "Pack").glob("*.pack"):
            if not pack.stem.startswith(("Dungeon", "Remains")):
                continue
            for name, block in sarc(pack.read_bytes()).items():
                if name.endswith(("_Static.smubin", "_Dynamic.smubin")):
                    items.update(chest_loot(byml(block).get("Objs", [])))

    # Gamble chests populate their outcomes from the actor's drop table.
    pack = sarc((romfs / "Actor/Pack/TBox_Field_Gamble.sbactorpack").read_bytes())
    for entry, payload in pack.items():
        if not entry.endswith(".bdrop"):
            continue
        tables = oead.aamp.ParameterIO.from_binary(payload).objects
        for table in tables.values():
            columns = table.params.get("ColumnNum")
            if columns is not None:
                items.update(str(table.params[f"ItemName{i:02d}"].v) for i in range(1, columns.v + 1)
                             if table.params[f"ItemProbability{i:02d}"].v > 0)
    for item in sorted(items):
        if item.startswith(("Weapon_", "Armor_")):
            kind = 0
        elif "Arrow" in item:
            kind = 1
        elif item.startswith("Item_Ore_"):
            kind = 2
        elif item.startswith(("Obj_Rupee_", "PutRupee")):
            kind = 3
        elif item.startswith("GameRomHorse"):
            kind = 4
        else:
            kind = 5
        label = item if item in names[0] and item in names[1] else actors.get(item, {}).get("systemSameGroupActorName", item)
        assert label in names[0] and label in names[1], item
        rewards.add((kind, names[0][label], names[1][label]))
    return cards, sorted(rewards), sorted(sources)


def render(cards, rewards, sources):
    head = "// Generated by tools/gen_treasure_cards.py from local game resources.\n"
    table = [head, "constexpr TreasureCard TreasureCards[] = {\n"]
    for code, english, russian, areas_en, areas_ru, count in cards:
        labels = ", ".join(quoted(value) for value in (english, russian, areas_en, areas_ru))
        table.append(f"    {{0x{code:08x}, {labels}, {count}}},\n")
    table.extend(["};\n\n", "constexpr TreasureReward TreasureRewards[] = {\n"])
    for kind, english, russian in rewards:
        table.append(f"    {{{kind}, {quoted(english)}, {quoted(russian)}}},\n")
    table.append("};\n")
    map_data = head + "".join(f"    {{0x{code:08x}, {group}}},\n" for code, group in sources)
    return "".join(table), map_data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("romfs", "dlc", "cards", "map_sources"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    cards, rewards, sources = catalog(args.romfs, args.dlc)
    table, map_data = render(cards, rewards, sources)
    args.cards.write_text(table, encoding="utf-8", newline="\n")
    args.map_sources.write_text(map_data, encoding="utf-8", newline="\n")
    print(f"{len(cards)} cards and {len(rewards)} localized reward lines.")

#!/usr/bin/env python3
"""Build wildlife cards from local Compendium flags, names, ecology, placements and drops."""

import argparse
import re
import struct
from bisect import bisect_right
from collections import defaultdict
from functools import lru_cache
from pathlib import Path
from zlib import crc32

import oead

from gen_quests import map_units
from gen_ru_map_names import clean, messages, quoted
from nxfmt import byml, msbt_texts, sarc, yaz0


ROOT = Path(__file__).resolve().parents[1]
FLAG = "IsRegisteredPictureBook_"
BIRDS = ("Animal_Cassowary_", "Animal_Crow_", "Animal_Gull_", "Animal_Hawk_", "Animal_Heron_", "Animal_Kokko_",
         "Animal_LittleBird_", "Animal_Pigeon_", "Animal_Ptarmigan_", "Animal_WildDuck_")
HABITAT_KEYS = ("Animal", "Bird", "Fish", "Insect", "GrassCut", "RainBonusMaterial")
EXACT_PLACES = {
    "GameRomHorse00L": "MerkayaLowTrees",
    "GameRomHorseNushi": "PoponMt",
    "GameRomHorseZelda": "SojijiPark",
    "Animal_SunazarashiSP_C": "Gerudo",
    "Item_FishGet_Z": "Kakariko",
}
COASTS = {
    "MapArea_TamulSea": ("Akkala coast", "Побережье Аккальского моря"),
    "MapArea_FironeSea": ("Faron coast", "Побережье Фаронского моря"),
    "MapArea_LanayruSea": ("Lanayru coast", "Побережье моря Ланейру"),
    "MapArea_HateruSea": ("Necluda coast", "Побережье Неклюдского моря"),
}


def register(boot, source):
    profile = (source / "source/ProgressData.cpp").read_text(encoding="utf-8")
    keys = {int(value) for value in re.findall(
        r"\{(\d+)u, static_cast<uint8_t>\(CompendiumCategory::Creatures\)", profile)}
    data = sarc(boot["GameData/gamedata.ssarc"])
    flags = {row["DataName"] for name, payload in data.items() if "/bool_data" in name
             for entries in byml(payload).values() for row in entries if row["DataName"].startswith(FLAG)}
    matched = {flag for flag in flags if crc32(flag.encode()) in keys}
    assert len(matched) == len(keys) == 83
    return sorted(flag.removeprefix(FLAG) for flag in matched)


def area_at(raw):
    """Return the game's ecosystem area index at a world position."""
    data = yaz0(raw)
    magic, rows, divisor, _ = struct.unpack_from("<4I", data)
    assert magic == 0x00112233 and divisor > 0
    start = 16 + 4 * rows
    offsets = [start + offset * 2 for offset in struct.unpack_from(f"<{rows}I", data, 16)] + [len(data)]

    @lru_cache(maxsize=None)
    def row_runs(z):
        x = -5000
        limits, values = [], []
        for value, length in struct.iter_unpack("<HH", data[offsets[z]:offsets[z+1]]):
            x += length * (10 if divisor == 10 else 1)
            limits.append(x)
            values.append(value)
        return limits, values

    def find(x, z):
        index = int((z + 4000) // divisor)
        if not (0 <= index < rows and -5000 <= x < 5000):
            return None
        limits, values = row_runs(index)
        at = bisect_right(limits, x)
        return values[at] if at < len(values) else None

    return find


def classify(name):
    if name.startswith(BIRDS):
        return 1
    if name.startswith(("Item_FishGet_", "Item_InsectGet_")):
        return 2
    if name.startswith("Animal_Insect_"):
        return 3
    return 0


def loot_from_pack(romfs, actor, table=None):
    path = romfs / "Actor/Pack" / (actor + ".sbactorpack")
    if not path.exists():
        return set()
    result = set()
    for file, payload in sarc(path.read_bytes()).items():
        if not file.endswith(".bdrop"):
            continue
        tables = oead.aamp.ParameterIO.from_binary(payload).objects
        selected = tables.values() if table is None else [tables[table]] if table in tables else []
        for entry in selected:
            if "ColumnNum" not in entry.params:
                continue
            for index in range(1, entry.params["ColumnNum"].v + 1):
                if entry.params[f"ItemProbability{index:02d}"].v > 0:
                    result.add(str(entry.params[f"ItemName{index:02d}"].v))
    return result


def catalog(romfs, source=ROOT):
    boot = sarc((romfs / "Pack/Bootup.pack").read_bytes())
    species = register(boot, source)
    info = {actor["name"]: actor for actor in byml((romfs / "Actor/ActorInfo.product.sbyml").read_bytes())["Actors"]}
    names, places, book, originals, stalhorse_log = [], [], [], [], []
    for language in ("USen", "EUru"):
        files = messages(romfs, language)
        labels = {key: clean(value) for file, payload in files.items() if file.startswith("ActorType/")
                  for key, value in msbt_texts(payload).items() if clean(value)}
        names.append({key[:-5]: value for key, value in labels.items() if key.endswith("_Name")})
        originals.append({key[:-12] for key in labels if key.endswith("_PictureBook")})
        places.append({key: clean(value) for key, value in msbt_texts(files["StaticMsg/LocationMarker.msbt"]).items()})
        book.append(msbt_texts(files["LayoutMsg/AppPictureBook_00.msbt"]))
        stalhorse_log.append(msbt_texts(files["QuestMsg/QL_SetugenUmayadoMini_Umahonephoto.msbt"]))
    assert set(species) <= originals[0] & originals[1]

    aliases = {}
    for name, record in info.items():
        if name in species:
            aliases[name] = name
        else:
            for field in ("itemUseIconActorName", "systemSameGroupActorName"):
                shared = record.get(field)
                if name.startswith(("Animal_", "GameRomHorse")) and shared in species:
                    aliases[name] = shared
                    break

    habitat = defaultdict(set)
    ecology = byml(boot["Ecosystem/AreaData.sbyml"])
    area_names = {a["AreaNumber"]: "MapArea_" + a["Area"] for a in ecology}
    for area in ecology:
        for key in HABITAT_KEYS:
            for entry in area.get(key, ()):
                kind = aliases.get(entry["name"])
                if kind and entry["num"] > 0:
                    habitat[kind].add(area_names[area["AreaNumber"]])

    # Map placements are supplemental evidence. Omit shops and non-standard map modes.
    get_area = area_at(boot["Ecosystem/FieldMapArea.sbeco"])
    points = defaultdict(list)
    for units in map_units(romfs, None).values():
        for unit in units:
            kind = aliases.get(unit.get("UnitConfigName"))
            position, params = unit.get("Translate"), unit.get("!Parameters") or {}
            if not kind or not position or position[1] < -250 or params.get("IsHardModeActor"):
                continue
            if any(link.get("DefinitionName") == "ForSale" for link in unit.get("LinksToObj") or ()):
                continue
            points[kind].append((position[0], position[2]))
            area = get_area(position[0], position[2])
            if area in area_names:
                habitat[kind].add(area_names[area])

    markers = byml(boot["Map/MainField/Static.smubin"])
    locations = byml(boot["Map/MainField/Location.smubin"])
    positions = {m["MessageID"]: (m["Translate"]["X"], m["Translate"]["Z"])
                 for m in locations + markers["LocationMarker"] + markers["LocationPointer"] if m.get("MessageID")}
    for actor, location in EXACT_PLACES.items():
        x, z = positions[location]
        assert any((px - x)**2 + (pz - z)**2 < 700**2 for px, pz in points[actor]), (actor, location)

    result = []
    for name in species:
        actor = info[name]
        category = classify(name)
        drop = actor.get("drops", {}).get("Normal", [])
        if drop:
            assert set(drop) == loot_from_pack(romfs, name, "Normal"), (name, drop)
        if category in (2, 3):
            if category == 2:
                aquatic = [alias for alias, target in aliases.items() if target == name and alias != name]
                assert any(name in loot_from_pack(romfs, alias, "Normal") for alias in aquatic), (name, aquatic)
            drop = [name]
        elif name == "Animal_RupeeRabbit_A":
            assert any("Rupee" in entry for entry in loot_from_pack(romfs, name))
        if name in EXACT_PLACES:
            keys = [EXACT_PLACES[name]]
        elif actor.get("pictureBookLiveSpot1") == 20:
            keys = []
        else:
            keys = sorted(habitat[name], key=places[0].__getitem__)
        localized = []
        for lang in range(2):
            living = ", ".join(COASTS[key][lang] if category != 2 and key in COASTS else places[lang][key]
                               for key in keys)
            if not living and actor.get("pictureBookLiveSpot1") == 20:
                living = book[lang]["0020"]
            if name == "GameRomHorse00S":
                living = ("Raised in the countryside and travels with merchants.",
                          "Сельские поселения и маршруты странствующих торговцев.")[lang]
            if name == "Animal_Cow_A":
                x, z = positions["Hateno"]
                assert any((px - x)**2 + (pz - z)**2 < 500**2 for px, pz in points[name])
                living = places[lang]["Hateno"] + ", " + living
            if name == "GameRomHorseBone":
                quest = stalhorse_log[lang]["QL_SetugenUmayadoMini_Umahonephoto_Desc"]
                assert ("Tabantha Snowfield" if lang == 0 else "тундр") in quest
                tundra = places[lang]["TabantaSnow_North" if lang == 0 else "TabantaSnow"]
                living = (f"At night near ruins in the eastern part of {tundra}. Also: {living}.",
                          f"Ночью у руин на востоке Табантской тундры. Также: {living}.")[lang]
            assert living, name
            drops = ", ".join(names[lang][aliases.get(item, item)] for item in drop)
            if name == "Animal_RupeeRabbit_A":
                drops = ("Rupees when hit.", "При попадании рассыпает рупии.")[lang]
            if not drops:
                drops = book[lang]["0010"]
            localized.extend((names[lang][name], living, drops))
        en, ru = localized[:3], localized[3:]
        result.append((category, name, *en, *ru))
    return sorted(result)


def generate(romfs):
    lines = ["// Generated by tools/gen_wildlife_cards.py from local game resources.\n"]
    for category, actor, *fields in catalog(romfs):
        english, russian = (", ".join(quoted(value) for value in fields[start:start + 3]) for start in (0, 3))
        lines.append(f"    {{{category}, {quoted(actor)}, {{{english}}}, {{{russian}}}}}, // {actor}\n")
    return "".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(args.romfs), encoding="utf-8", newline="\n")

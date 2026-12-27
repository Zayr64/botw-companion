#!/usr/bin/env python3
"""Verify camp chests and make bilingual cards from the actual chest-unlock groups."""

import argparse
import json
import re
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
from zlib import crc32

import oead

from gen_chests import contents_of
from gen_enemy_places import NOT_SCALED_AREA, RANK_UP
from gen_npc_cards import names_of
from gen_quests import map_units
from gen_ru_map_names import ROOT, clean, messages, quoted, rupee_value
from gen_wall_cards import map_locator
from gen_wildlife_cards import area_at
from nxfmt import byml, msbt_texts, sarc


START_QUEST = "HatenoMini_GoatThief"
OPEN = ("Defeat every enemy listed to unlock the chest.",
        "Победите всех перечисленных врагов, чтобы открыть сундук.")


def camp_records(romfs, dlc):
    objects = {int(obj["HashId"]): obj for rows in map_units(romfs, dlc).values() for obj in rows}
    incoming = defaultdict(set)
    for key, obj in objects.items():
        for link in obj.get("LinksToObj", ()):
            incoming[int(link["DestUnitHashId"])].add((key, link["DefinitionName"]))

    def relay(target, signal, actor):
        source, = [key for key, link in incoming[target] if link == signal]
        assert objects[source]["UnitConfigName"] == actor, (target, source)
        return source

    def conditions(target, signal):
        return {objects[key].get("!Parameters", {}).get("SaveFlag") for key, link in incoming[target] if link == signal}

    result = {}
    for key, chest in objects.items():
        if chest["UnitConfigName"] != "TBox_Field_Enemy":
            continue
        lock = relay(key, "ForbidAttention", "LinkTagNOr")
        latch = relay(lock, "BasicSig", "LinkTagAnd")
        group = relay(latch, "BasicSig", "LinkTagAnd")
        create = conditions(key, "Create")
        assert create in (set(), {f"{START_QUEST}_Activated"}), (key, create)
        guards = []
        for enemy, signal in sorted(incoming[group]):
            obj = objects[enemy]
            actor = obj["UnitConfigName"]
            params = obj.get("!Parameters", {})
            assert signal == "LifeZero" and actor.startswith("Enemy_"), (key, signal, actor)
            assert not params.get("IsHardModeActor"), (key, actor)
            assert conditions(enemy, "Create") == create
            assert conditions(enemy, "Delete") == ({f"{START_QUEST}_Extermination"} if create else set())
            rank_up = actor in RANK_UP and not (params.get("DisableRankUpForHardMode") or obj.get("UniqueName"))
            guards.append((enemy, actor, tuple(obj["Translate"]), params.get("LevelSensorMode", 0), rank_up))
        assert guards and not chest["!Parameters"].get("IsHardModeActor")
        h = crc32(f"MainField_TBox_Field_Enemy_{key}".encode())
        result[h] = (tuple(chest["Translate"]), chest["!Parameters"]["DropActor"], bool(create), guards)
    return result


def verify_chests(camps, romfs, names):
    def string_array(file, array):
        data = (ROOT / "source" / file).read_text(encoding="utf-8").split(f"{array}[] = {{", 1)[1].split("};", 1)[0]
        return [json.loads(value) for value in re.findall(r'("(?:[^"\\]|\\.)*")', data)]

    actor_ids = string_array("ChestActorData.cpp", "ChestItemActors")
    rows = (ROOT / "source/ChestData.cpp").read_text(encoding="utf-8")
    real = re.findall(r"\{(\d+)u, (-?[\d.]+)f, (-?[\d.]+)f, ChestEnemyCamp, "
                      r"static_cast<uint8_t>\(ChestContents::(\w+)\), (\d+)\}", rows)
    assert {int(row[0]) for row in real} == camps.keys()
    title = sarc((romfs / "Pack/TitleBG.pack").read_bytes())

    @lru_cache(maxsize=None)
    def loot_names(actor, kind):
        display = tuple(table[actor].replace("’", "'") for table in names)
        if kind == "Rupees":
            amount = rupee_value(romfs, title, actor)
            return f"{display[0]} ({amount} rupees)", f"{display[1]} ({amount} рупий)"
        if kind == "Arrows":
            path = f"Actor/Pack/{actor}.sbactorpack"
            files = sarc((romfs / path).read_bytes() if (romfs / path).is_file() else title[path])
            blob = next(value for key, value in files.items() if key.endswith(".bgparamlist"))
            parameters = oead.aamp.ParameterIO.from_binary(blob)
            quantity = int(parameters.objects["Arrow"].params["ArrowNum"].v)
            en, ru = (re.sub(r" x\d+$", "", label) for label in display)
            return (f"{en} x{quantity}", f"{ru} ×{quantity}") if quantity > 1 else (en, ru)
        return display

    for h, x, z, kind, i in real:
        (px, _, pz), actor, _, _ = camps[int(h)]
        i = int(i)
        assert (float(x), float(z)) == (round(px, 2), round(pz, 2)), h
        assert actor == actor_ids[i] and kind == contents_of(actor), h
    return {int(h): loot_names(actor_ids[int(i)], kind) for h, _, _, kind, i in real}


def catalog(romfs, dlc):
    camps = camp_records(romfs, dlc)
    assert len(camps) == 54 and camps == camp_records(romfs, None)
    locales = [messages(romfs, lang) for lang in ("USen", "EUru")]
    names = [names_of(files) for files in locales]
    loot = verify_chests(camps, romfs, names)
    grouped = {obj["name"]: obj.get("systemSameGroupActorName", "") for obj in
               byml((romfs / "Actor/ActorInfo.product.sbyml").read_bytes())["Actors"]}
    labels = [{key: clean(value) for key, value in msbt_texts(files["StaticMsg/LocationMarker.msbt"]).items()}
              for files in locales]
    boot = sarc((romfs / "Pack/Bootup.pack").read_bytes())
    place_of = map_locator(boot, labels)
    area_of = area_at(boot["Ecosystem/FieldMapArea.sbeco"])
    quest_names = [clean(msbt_texts(files[f"QuestMsg/QL_{START_QUEST}.msbt"])[f"QL_{START_QUEST}_Name"])
                   for files in locales]
    kinds = (ROOT / "source/EnemyPlacesData.cpp").read_text(encoding="utf-8").split("const EnemyKind EnemyKinds[] = {")[1].split("};")[0]
    rules = [(actor, int(nxt), float(until), int(above)) for actor, nxt, until, above in
             re.findall(r'\{"([^"]+)", (-?\d+), ([\d.]+)f, (-?\d+)\}', kinds)]
    kind_index = {actor: i for i, (actor, *_) in enumerate(rules)}
    original = byml(boot["Ecosystem/LevelSensor.sbyml"])
    levels = {unit["name"]: float(unit["value"]) for group in original["enemy"] for unit in group["actors"]}
    rank_ids = set()

    def resolve(actor):
        seen = set()
        while not all(actor in table for table in names):
            assert actor in grouped and actor not in seen, actor
            seen.add(actor)
            actor = grouped[actor]
        return tuple(table[actor] for table in names)

    def kind_of(actor, pos, mode, ranks_up):
        scales = mode >= 1 and actor in levels and area_of(pos[0], pos[2]) != NOT_SCALED_AREA
        if not (scales or ranks_up):
            return -1, False, False
        idx = kind_index[actor]
        candidates = [idx]
        for i in candidates:
            rank_ids.add(i)
            kind, nxt, until, above = rules[i]
            if scales and nxt >= 0:
                assert until == levels[kind]
                candidates.append(nxt)
            if ranks_up:
                target = RANK_UP.get(kind, "")
                assert (above < 0 and not target) or rules[above][0] == target
                if above >= 0:
                    rank_ids.add(above)
        return idx, scales, ranks_up

    entries = []
    for h, ((x, _, z), _, requires_quest, enemies) in sorted(camps.items()):
        members = Counter()
        for _, actor, pos, mode, promotion in enemies:
            members[(*resolve(actor), *kind_of(actor, pos, mode, promotion))] += 1
        condition = OPEN if not requires_quest else (
            f"The chest appears after starting {quest_names[0]}. Defeat the enemies listed to unlock it.",
            f"Сундук появится после начала задания {quest_names[1]}. Победите перечисленных врагов.",
        )
        location = tuple(lang["HatenoBeach"] for lang in labels) if requires_quest else place_of(x, z)
        entries.append((h, round(x, 2), round(z, 2), *location, *condition, loot[h], tuple(members.items())))
    rank_names = [(i, *resolve(rules[i][0])) for i in sorted(rank_ids)]
    assert sum(sum(n for _, n in row[-1]) for row in entries) == 300
    return entries, rank_names


def render(rows, ranks):
    entries, members = [], []
    for h, _, _, place_en, place_ru, open_en, open_ru, _, roster in rows:
        en, ru, cond_en, cond_ru = (quoted(value) for value in (place_en, place_ru, open_en, open_ru))
        entries.append(f"    {{{h}u, {en}, {ru}, {cond_en}, {cond_ru}, {len(members)}, {len(roster)}}},")
        for (en, ru, kind, scales, ranks_up), count in roster:
            members.append(f"    {{{quoted(en)}, {quoted(ru)}, {kind}, {str(scales).lower()}, "
                           f"{str(ranks_up).lower()}, {count}}},")
    rank_labels = [f"    {{{i}, {quoted(en)}, {quoted(ru)}}}," for i, en, ru in ranks]
    result = ["// Generated by tools/gen_camp_cards.py from local game resources."]
    for name, records in (("CampRankLabel CampRankLabels", rank_labels), ("CampMember CampMembers", members),
                          ("CampCard CampCards", entries)):
        result += [f"constexpr {name}[] = {{", *records, "};", ""]
    return "\n".join(result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("romfs", "dlc", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    rows, ranks = catalog(args.romfs, args.dlc)
    args.output.write_text(render(rows, ranks), encoding="utf-8", newline="\n")
    print(f"Verified {len(rows)} camp positions, chest contents and 300 enemies required by the locks.")

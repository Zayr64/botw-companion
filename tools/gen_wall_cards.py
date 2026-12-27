#!/usr/bin/env python3
"""Build wall cards from local map placements, destruction links and bilingual labels."""

import argparse
import math
import re
from collections import Counter
from functools import lru_cache
from pathlib import Path
from zlib import crc32

import oead

from gen_npc_cards import names_of
from gen_quests import map_units
from gen_ru_map_names import ROOT, clean, messages, quoted
from gen_wildlife_cards import area_at
from nxfmt import byml, msbt_texts, sarc


BOMB = ("Set a Remote Bomb against the cracked rock and detonate it from a safe distance.",
        "Положите телебомбу у трещин и взорвите её, отойдя от стены.")
SHRINE_APPROACHES = (
    ("Dungeon092", (2130441648,),
     "Drop a Remote Bomb from the ledge above the blocked opening, or shoot a Bomb Arrow from across the cliff.",
     "Сбросьте телебомбу с уступа над входом или выпустите бомбовую стрелу с противоположной стороны."),
    ("Dungeon074", (2848948055,),
     "Burn the thorns in front of the cave, then blow up the rocks with a Remote Bomb.",
     "Сожгите колючки перед пещерой, затем взорвите завал телебомбой."),
    ("Dungeon015", (3011326361,),
     "Drop a Remote Bomb upstream. Let the current carry it to the rocks before detonating it.",
     "Бросьте телебомбу выше по течению. Подорвите её, когда вода поднесёт её к завалу."),
    ("Dungeon050", (4201338911,), *BOMB),
    ("Dungeon077", (580313836, 731489329, 1369978044, 2661154289, 3015215605, 3075740545, 3662974344),
     "Shoot a Bomb Arrow from the south bank or glide to the ledge and use a Remote Bomb.",
     "Выстрелите бомбовой стрелой с южного берега или спланируйте на уступ и подорвите завал телебомбой."),
    ("Dungeon119", (2750186397,), *BOMB),
)
SHRINES = {wall: (shrine, en, ru) for shrine, walls, en, ru in SHRINE_APPROACHES for wall in walls}
RELAY = ("LinkTag", "SwitchTimeLag")
SIGNALS = {"DeadUp", "BasicSig", "Create"}
NEARBY_TYPES = ("TBox_Field_", "Obj_Mineral", "Weapon_")
DIRECTIONS = (("north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"),
              ("северу", "северо-востоку", "востоку", "юго-востоку", "югу", "юго-западу", "западу", "северо-западу"))


def links(obj, kinds):
    return (int(link["DestUnitHashId"]) for link in obj.get("LinksToObj", ()) if link["DefinitionName"] in kinds)


def spawned(wall, objects):
    seen = {int(wall["HashId"])}
    queue = list(links(wall, {"DeadUp"}))
    result = []
    while queue:
        key = queue.pop(0)
        if key in seen:
            continue
        seen.add(key)
        obj = objects[key]
        if obj["UnitConfigName"].startswith(RELAY):
            queue.extend(links(obj, SIGNALS))
        else:
            result.append(obj)
    return result


def distance(left, right):
    return math.dist(left["Translate"], right["Translate"])


def map_locator(boot, labels):
    static = byml(boot["Map/MainField/Static.smubin"])
    markers = [(r["MessageID"], r["Translate"]["X"], r["Translate"]["Z"])
               for r in byml(boot["Map/MainField/Location.smubin"]) + static["LocationPointer"] + static["LocationMarker"]
               if not r.get("MessageID", "").startswith(("MapArea_", "MapRegion_"))
               and all(lang.get(r.get("MessageID")) for lang in labels)]
    area_names = {a["AreaNumber"]: "MapArea_" + a["Area"] for a in byml(boot["Ecosystem/AreaData.sbyml"])}
    ecosystem = area_at(boot["Ecosystem/FieldMapArea.sbeco"])
    def place(x, z):
        key, px, pz = min(markers, key=lambda mark: math.hypot(x - mark[1], z - mark[2]))
        distance = math.hypot(x - px, z - pz)
        en, ru = (lang[key] for lang in labels)
        if distance < 35:
            return f"Near {en}", f"Рядом — {ru}"
        if distance <= 850:
            m = round(distance / 10) * 10
            sector = int((math.degrees(math.atan2(x - px, pz - z)) + 22.5) % 360) // 45
            return f"About {m} m {DIRECTIONS[0][sector]} of {en}", f"Ориентир — {ru} · около {m} м к {DIRECTIONS[1][sector]}"
        return tuple(lang[area_names[ecosystem(x, z)]] for lang in labels)

    return place


def wall_catalog(romfs, dlc):
    data = map_units(romfs, dlc)
    objects = {int(obj["HashId"]): obj for rows in data.values() for obj in rows}
    walls = {key: obj for key, obj in objects.items() if obj["UnitConfigName"] == "WallCrack"}
    locales = [messages(romfs, lang) for lang in ("USen", "EUru")]
    names = [names_of(files) for files in locales]
    labels = [{key: clean(value) for key, value in msbt_texts(files["StaticMsg/LocationMarker.msbt"]).items()}
              for files in locales]
    for lang, name in enumerate(("Remote Bomb", "Телебомба")):
        assert names[lang]["Obj_RemoteBombCube"] == name

    boot = sarc((romfs / "Pack/Bootup.pack").read_bytes())
    place = map_locator(boot, labels)
    nearby = [obj for obj in objects.values() if obj["UnitConfigName"].startswith(NEARBY_TYPES)
              and (obj["UnitConfigName"].startswith("TBox_Field_")
                   or obj["UnitConfigName"] == "Obj_MineralBury_A_01"
                   or all(obj["UnitConfigName"] in table for table in names))]
    korok_gates = {
        target for obj in objects.values() if obj["UnitConfigName"] == "LinkTagAnd"
        and any(objects[key]["UnitConfigName"] == "Npc_HiddenKorokGround"
                for key in links(obj, {"CopyWaitRevival"}) if key in objects)
        for target in links(obj, {"Delete"}) if target in walls
    }

    @lru_cache(maxsize=None)
    def rupee_value(actor):
        files = sarc((romfs / "Actor/Pack" / f"{actor}.sbactorpack").read_bytes())
        params = next(blob for path, blob in files.items() if path.endswith(".bgparamlist"))
        return int(oead.aamp.ParameterIO.from_binary(params).objects["Rupee"].params["RupeeValue"].v)

    def object_label(actor, lang):
        if actor.startswith("PutRupee_"):
            n = rupee_value(actor)
            return f"{n} rupees" if lang == 0 else f"{n} рупий"
        return names[lang][actor].replace(" x", " ×")

    def contents(items, lang, is_korok):
        parts = []
        chest_labels = "Chest with " if lang == 0 else "Сундук — "
        for obj in items:
            actor = obj["UnitConfigName"]
            if actor.startswith("TBox_Field_"):
                parts.append(chest_labels + object_label(obj["!Parameters"]["DropActor"], lang))
            elif actor.startswith(("Obj_Mineral", "Weapon_", "Enemy_")):
                # This buried rock uses the regular ore-deposit label and model family.
                named = "Obj_Mineral_A_01" if actor == "Obj_MineralBury_A_01" else actor
                parts.append(object_label(named, lang))
        tokens = [f"{label} ×{count}" if count > 1 else label for label, count in Counter(parts).items()]
        if is_korok:
            tokens.append(("Lift the small rock to find a Korok", "Поднимите камешек, чтобы найти корока")[lang])
        return " · ".join(tokens)

    result = []
    for key, wall in walls.items():
        hash_id = crc32(f"MainField_WallCrack_{key}".encode())
        x, _, z = wall["Translate"]
        place_en, place_ru = place(x, z)
        method = BOMB
        concealed = spawned(wall, objects)
        if key in SHRINES:
            shrine, *method = SHRINES[key]
            assert all(lang[shrine] for lang in labels)
            reward = tuple(lang[shrine] for lang in labels)
            evidence = "shrine"
        elif any(obj["UnitConfigName"] == "AscendingCurrent_Side" for obj in concealed):
            assert any(o.get("!Parameters", {}).get("EventFlowName") == "Relief_Landing" for o in concealed)
            reward = ("A wind current for Master of the Wind. Clear the other blockages and glide onto the pedestal "
                      f"to reveal {labels[0]['Dungeon114']}.",
                      "Поток воздуха для задания «Укротитель ветра». Уберите остальные завалы и сядьте на планере "
                      f"на пьедестал, чтобы открыть {labels[1]['Dungeon114'].replace('Святилище', 'святилище', 1)}.")
            evidence = "wind"
        elif concealed:
            reward = tuple(contents(concealed, lang, key in korok_gates) for lang in range(2))
            assert all(reward), (key, concealed)
            evidence = "linked"
        else:
            close = sorted((obj for obj in nearby if distance(obj, wall) <= 12
                            and abs(obj["Translate"][1] - wall["Translate"][1]) <= 6),
                           key=lambda obj: distance(obj, wall))[:3]
            if close:
                reward = tuple(prefix + contents(close, lang, False) for lang, prefix in
                               enumerate(("Nearby (exact access unverified) — ", "Поблизости (проход не подтверждён) — ")))
                evidence = "nearby"
            else:
                reward = ("Contents beyond the wall are unconfirmed.", "Содержимое за стеной не подтверждено.")
                evidence = "unknown"
        result.append((hash_id, round(x, 2), round(z, 2), place_en, place_ru, *method, *reward, evidence))
    return sorted(result)


def render(rows):
    lines = ["// Generated by tools/gen_wall_cards.py from local game resources.",
             "constexpr WallCard WallCards[] = {"]
    for hash_id, _, _, *fields, _ in rows:
        lines.append(f"    {{{hash_id}u, " + ", ".join(quoted(value) for value in fields) + "},")
    return "\n".join([*lines, "};", ""])


def verify_positions(rows):
    source = (ROOT / "source/WallData.cpp").read_text(encoding="utf-8")
    original = {int(h): (float(x), float(z)) for h, x, z in
                re.findall(r"\{(\d+)u, (-?[\d.]+)f, (-?[\d.]+)f\}", source)}
    assert original.keys() == {row[0] for row in rows}
    return {h: (x, z) for h, x, z, *_ in rows if original[h] != (x, z)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("romfs", "dlc", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    rows = wall_catalog(args.romfs, args.dlc)
    print(f"{len(rows)} wall cards, {dict(Counter(row[-1] for row in rows))}")
    print("Position corrections:", verify_positions(rows))
    args.output.write_text(render(rows), encoding="utf-8", newline="\n")

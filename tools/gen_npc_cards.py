#!/usr/bin/env python3
"""Generate the character directory from local NPC names, placements, routes and quest records."""

import argparse
import math
import re
from collections import defaultdict
from pathlib import Path

from gen_quests import KINDS, map_layers
from gen_ru_map_names import clean, messages, quoted
from gen_wildlife_cards import area_at
from npc_identity import DK_TREE, DLC_MONUMENTS, NpcIdentity, UNNAMED
from nxfmt import byml, msbt_texts, sarc


FALLBACKS = {
    "Npc_DungeonPriest001": ("Shrines", "Святилища"),
    "Dm_Npc_Hyrule_KingSoul": ("Temple of Time, during the Great Plateau story",
                             "Храм Времени по сюжету Великого плато"),
    "UnKnownNPC_2": ("Story scenes at Hyrule Castle", "Сюжетные сцены в замке Хайрул"),
    "Dm_Npc_Rito_Hero": ("Story scenes connected to Vah Medoh", "Сюжетные сцены о Чудище Ва-Медо"),
    "Dm_Npc_Goron_Hero": ("Story scenes connected to Vah Rudania", "Сюжетные сцены о Чудище Ва-Рудании"),
    "Dm_Npc_Zora_Hero": ("Story scenes connected to Vah Ruta", "Сюжетные сцены о Чудище Ва-Руте"),
    "Dm_Npc_Gerdo_Hero": ("Story scenes connected to Vah Naboris", "Сюжетные сцены о Чудище Ва-Наборис"),
    "Npc_Assassin_001": ("Yiga encounters on the roads", "Встречи с переодетыми путниками из клана Ига"),
}
STORY_LINKS = {
    "Npc_Musician_001": ("BalladOfHeroes", *sorted(DLC_MONUMENTS)),
    "Dm_Npc_Rito_Hero": ("Wind_Relic", "BalladOfHeroRito"),
    "Dm_Npc_Goron_Hero": ("Fire_Relic", "BalladOfHeroGoron"),
    "Dm_Npc_Zora_Hero": ("Water_Relic", "BalladOfHeroZora"),
    "Dm_Npc_Gerdo_Hero": ("Electric_Relic", "BalladOfHeroGerudo"),
    "UnKnownNPC_2": ("PictureMemory", "GanonQuest"),
}
TRAVELERS = {"Npc_Musician_001", "NPC_artist_000", "Npc_King_Vagrant001"}
PLACED_FOR = {"TwnObj_DemonStatue_A_01": "NPC_SystemTextDemonStatue"}
SETTLEMENT_ICONS = {"Village", "Hatago", "Labo", "CheckPoint"}
EXCLUDED = UNNAMED | {"Dm_DLC_GerudoBigPointLight_A_01", "Dm_DLC_GerudoBigPointLight_B_01",
                      "Dm_Enemy_Assassin_Junior"}
ASSASSIN = re.compile(r"Npc_Assassin_00[1-9]|Npc_Assassin_010")
ROUTE_FIELD = re.compile(r"travelerRoutePoint(\d+)Name")


def names_of(files):
    return {key[:-5]: clean(value) for path, block in files.items() if path.startswith("ActorType/")
            for key, value in msbt_texts(block).items() if key.endswith("_Name") and clean(value)}


def catalog(romfs, dlc):
    actors = {row["name"]: row for row in byml((romfs / "Actor/ActorInfo.product.sbyml").read_bytes())["Actors"]}
    resources = [messages(romfs, locale) for locale in ("USen", "EUru")]
    official = [names_of(files) for files in resources]
    named = {actor for actor in official[0].keys() & official[1].keys()
             if actors.get(actor, {}).get("profile") == "NPC" and actor not in EXCLUDED}
    named.update((DK_TREE, "Npc_DungeonPriest001"))
    assert all(actor in official[0] and actor in official[1] for actor in named)
    identities = NpcIdentity({actor: official[0][actor] for actor in named}, actors)

    def person(actor):
        if ASSASSIN.fullmatch(actor):
            return "Npc_Assassin_001"
        return identities.resolve(actor)

    named = {person(actor) for actor in named}
    positions = defaultdict(set)
    rails = {}
    moving = set(TRAVELERS)
    for layer in map_layers(romfs, dlc):
        for payload in layer.values():
            field = byml(payload)
            for obj in field.get("Objs", ()):
                unit = obj.get("UnitConfigName")
                if not unit:
                    continue
                actor = person(PLACED_FOR.get(unit, unit))
                pos = obj.get("Translate")
                if not actor or not pos or pos[1] < -200 or not (-5000 <= pos[0] <= 5000 and -4000 <= pos[2] <= 4000):
                    continue
                positions[actor].add((round(pos[0], 2), round(pos[2], 2)))
            for rail in field.get("Rails", ()):
                for node in rail.get("RailPoints", ()):
                    key = node.get("CheckPointName")
                    if key and node.get("Translate"):
                        x, _, z = node["Translate"]
                        point = round(x, 2), round(z, 2)
                        assert key not in rails or rails[key] == point, key
                        rails[key] = point
    for actor, meta in actors.items():
        target = person(actor)
        if not target:
            continue
        route = [rails[point] for key, point in meta.items() if ROUTE_FIELD.fullmatch(key) and point in rails]
        if route:
            moving.add(target)
            positions[target].update(route)

    files = sarc((romfs / "Pack/TitleBG.pack").read_bytes())
    quests = byml(files["Quest/QuestProduct.sbquestpack"])
    labels = [{key: clean(value) for key, value in
               msbt_texts(res["StaticMsg/LocationMarker.msbt"]).items() if clean(value)} for res in resources]
    links = defaultdict(dict)
    quest_titles = {}
    marked = defaultdict(set)
    for quest in quests:
        key = quest["Name"]
        path = f"QuestMsg/QL_{key}.msbt"
        if quest.get("Type") not in KINDS or any(path not in resource for resource in resources):
            continue
        title = [clean(msbt_texts(resource[path]).get(f"QL_{key}_Name", "")) for resource in resources]
        if not all(title):
            continue
        quest_titles[key] = title
        giver = person(quest.get("Orderer") or "")
        if giver:
            links[giver][key] = True
        for step in quest.get("Steps", ()):
            for entry in step.get("IndicatorActors", ()):
                actor = person(entry["Name"])
                if not actor:
                    continue
                links[actor].setdefault(key, False)
                if loc := entry.get("Location"):
                    marked[actor].add((round(loc["X"], 2), round(loc["Z"], 2)))
    for actor, keys in STORY_LINKS.items():
        for key in keys:
            assert key in quest_titles, key
            links[actor].setdefault(key, False)

    boot = sarc((romfs / "Pack/Bootup.pack").read_bytes())
    static = byml(boot["Map/MainField/Static.smubin"])
    locs = byml(boot["Map/MainField/Location.smubin"]) + static["LocationPointer"] + static["LocationMarker"]
    markers = {row["MessageID"]: (row["Translate"]["X"], row["Translate"]["Z"], row.get("Icon"))
               for row in locs if row.get("MessageID") in labels[0] and row.get("MessageID") in labels[1]
               and not row["MessageID"].startswith(("MapArea_", "MapRegion_", "Dungeon", "Tower"))}
    settlements = {key: pos for key, pos in markers.items() if pos[2] in SETTLEMENT_ICONS}
    area_names = {a["AreaNumber"]: "MapArea_" + a["Area"] for a in byml(boot["Ecosystem/AreaData.sbyml"])}
    ecosystem = area_at(boot["Ecosystem/FieldMapArea.sbeco"])

    def place_name(x, z):
        def distance(marker):
            px, pz, _ = markers[marker]
            return math.hypot(x - px, z - pz)

        village = min(settlements, key=distance)
        if distance(village) <= 275:
            return village
        near = min(markers, key=distance)
        if distance(near) <= 675:
            return near
        return area_names.get(ecosystem(x, z), near)

    result = []
    for actor in sorted(named):
        spots = sorted(positions[actor] or (marked[actor] if actor not in FALLBACKS else ()))
        # One precise starting point for each named place. Repeated actors in a village share a label.
        by_place = {}
        for x, z in spots:
            key = place_name(x, z)
            assert all(key in names for names in labels), key
            if key not in by_place:
                by_place[key] = (labels[0][key], labels[1][key], x, z)
        associated = [(giver, *quest_titles[key]) for key, giver in links[actor].items()]
        associated.sort(key=lambda q: (not q[0], q[1]))
        fallback = FALLBACKS.get(actor, ("No confirmed map point", "Точка на карте не подтверждена"))
        result.append((actor, official[0][actor], official[1][actor], actor in moving,
                       tuple(by_place.values()), associated, fallback))
    return result


def render(rows):
    locations, quests, cards = [], [], []
    for actor, en, ru, traveler, spots, links, fallback in rows:
        names = ", ".join(quoted(value) for value in (en, ru, *fallback))
        route = "true" if traveler else "false"
        cards.append(f"    {{{names}, {len(locations)}, {len(spots)}, {len(quests)}, {len(links)}, {route}}}, // {actor}")
        locations.extend(f"    {{{quoted(en)}, {quoted(ru)}, {x:.2f}f, {z:.2f}f}}," for en, ru, x, z in spots)
        quests.extend(f"    {{{quoted(en)}, {quoted(ru)}, {'true' if giver else 'false'}}}," for giver, en, ru in links)
    lines = ["// Generated by tools/gen_npc_cards.py from local game resources."]
    for title, entries in (("NpcPlace NpcPlaces", locations), ("NpcQuest NpcQuests", quests), ("NpcCard NpcCards", cards)):
        lines += [f"constexpr {title}[] = {{", *entries, "};", ""]
    return "\n".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("romfs", "dlc", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    rows = catalog(args.romfs, args.dlc)
    args.output.write_text(render(rows), encoding="utf-8", newline="\n")
    print(f"{len(rows)} NPCs, {sum(bool(row[4]) for row in rows)} with mapped places, "
          f"{sum(row[3] for row in rows)} with routes or recurring stops, {sum(len(row[5]) for row in rows)} quest links.")
    print("No confirmed point:", ", ".join(f"{row[0]} ({row[1]})" for row in rows if not row[4] and row[0] not in FALLBACKS))

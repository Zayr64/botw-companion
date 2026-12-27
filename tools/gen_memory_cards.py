#!/usr/bin/env python3
"""Generate the bilingual memory cards and check photo spots against the local game."""

import argparse
from pathlib import Path
from zlib import crc32

import evfl

from gen_quests import map_units
from gen_ru_map_names import clean, messages, quoted
from nxfmt import byml, msbt_texts, sarc


# Scene, Adventure Log title key, map label, and directions from the spot and nearby landmarks.
PHOTOS = (
    (126, 43, "CelebrationPark", "Look on the circular ceremonial platform south of Hyrule Castle.",
     "Ищите точку на круглой площадке Священного Сада к югу от замка Хайрул."),
    (127, 44, "GatakaraPond", "Go to the west shore of Lake Kolomo, north of Gatepost Town Ruins.",
     "Ищите на западном берегу озера Коломо, к северу от Привратных дворов."),
    (128, 45, "StonePillers", "Search among the columns beside Tena Ko'sah Shrine.",
     "Ищите среди колонн рядом со святилищем Тена-Коса."),
    (129, 47, "Oasis", "Look on the east side of the oasis at Kara Kara Bazaar.",
     "Ищите с восточной стороны оазиса на рынке «Кара-Кара»."),
    (130, 48, "MapArea_EldinCanyon", "Look for the spot on the slope west of Lake Goronbi.",
     "Ищите на склоне к западу от озера Горонби."),
    (131, 49, "KakaomePlain", "Search southwest of the Irch Plain map label, on the hill overlooking the castle.",
     "Ищите к юго-западу от отметки Ирчева поля, на возвышенности с видом на замок."),
    (132, 51, "SojijiPark", "Go to the horse statue in the middle of Sanidin Park Ruins.",
     "Подойдите к статуе коня в центре Санидинского парка."),
    (133, 52, "MapArea_WestHateru", "Look on the rise between Scout's Hill and Deya Village Ruins, west of the village.",
     "Ищите на возвышенности между Разведным холмом и руинами деревни Дейя, западнее деревни."),
    (134, 53, "HyruleCastle", "Use the open walkway high in the castle between Zelda's room and her study.",
     "Поднимитесь на открытый переход между комнатой Зельды и её кабинетом в замке."),
    (135, 54, "PowerFountain", "Go down to the pool at the Spring of Power. The spot is near the Goddess Statue.",
     "Спуститесь к воде у Источника Силы. Точка находится рядом со статуей Богини."),
    (136, 55, "LanayruEastEntrance", "Follow Lanayru Road from the west. The spot is just before the East Gate.",
     "Идите по дороге Ланейру с запада. Точка находится перед Восточными вратами."),
    (137, 56, "MapArea_CentralHyrule", "Search the grove northeast of Bottomless Swamp, west of the Hylia River.",
     "Ищите в роще к северо-востоку от Бездонного болота, западнее реки Хайлия."),
    (138, 57, "KokuwaLake",
     "After finding the first twelve spots, return to Impa and look at the picture in her house. The final spot is at the south edge of Ash Swamp between Dueling Peaks Stable and Fort Hateno.",
     "После первых двенадцати снимков вернитесь к Импе и посмотрите картину в её доме. Последняя точка находится на южном краю Ясеневого болота между конюшней «Близнецы» и Хатенской заставой."),
)

STORY = (
    (41, "Rito", "Speak to Saki while looking for Teba during Divine Beast Vah Medoh.",
     "Поговорите с Саки во время поисков Тебы по заданию о Чудище Ва-Медо."),
    (42, "Goron", "Rescue Yunobo from the Abandoned North Mine, then return to Bludo in Goron City.",
     "Спасите Юнобо из Заброшенного северного рудника, затем вернитесь к Брудо в Горонград."),
    (46, "Gerudo", "Recover the Thunder Helm from the Yiga hideout and bring it back to Riju.",
     "Заберите Шлем Грома в убежище клана Ига и верните его Риджу."),
    (50, "WhiteZora", "After meeting King Dorephan, speak to Muzu and Sidon by Mipha's statue. Wear the Zora Armor to advance the quest.",
     "После разговора с королём Дорефаном поговорите с Музу и Сидоном у статуи Мифы. Для продолжения задания наденьте доспехи зора."),
    (58, "Cokiri", "Pull the Master Sword from its pedestal in front of the Great Deku Tree.",
     "Достаньте Высший Меч из постамента перед Великим Древом Деку."),
)

DLC = (
    (59, "RemainsWind", "Rito", "Windblight Ganon", "лже-Ганона Ветра"),
    (60, "RemainsFire", "Goron", "Fireblight Ganon", "лже-Ганона Огня"),
    (61, "RemainsWater", "Zora", "Waterblight Ganon", "лже-Ганона Воды"),
    (62, "RemainsElectric", "Gerudo", "Thunderblight Ganon", "лже-Ганона Молний"),
)


def catalog(romfs):
    maps = []
    titles = []
    albums = []
    localizations = []
    for locale in ("USen", "EUru"):
        files = messages(romfs, locale)
        localizations.append(files)
        maps.append({key: clean(value) for key, value in msbt_texts(files["StaticMsg/LocationMarker.msbt"]).items()})
        titles.append({int(key): clean(value) for key, value in msbt_texts(files["LayoutMsg/PauseMenu_00.msbt"]).items()
                       if key.isdecimal() and 41 <= int(key) <= 63})
        albums.append(msbt_texts(files["LayoutMsg/AppAlbum_00.msbt"]))
    assert titles[0].keys() == titles[1].keys() == set(range(41, 64))

    objects = map_units(romfs, None)
    units = {unit["HashId"]: unit for area in objects.values() for unit in area if "HashId" in unit}
    tags = {unit["UniqueName"]: unit for unit in units.values() if unit.get("UnitConfigName") == "RememberTag"}
    assert set(tags) == {f"Demo{scene}_0" for scene, *_ in PHOTOS}
    flow = sarc((romfs / "Event/RememberTag.sbeventpack").read_bytes())["EventFlow/RememberTag.bfevfl"]
    event = evfl.EventFlow()
    event.read(flow)
    assert {entry.name for entry in event.flowchart.entry_points} == {"Talk_" + scene for scene in tags}

    boot = sarc((romfs / "Pack/Bootup.pack").read_bytes())
    static = byml(boot["Map/MainField/Static.smubin"])
    markers = {row["MessageID"]: (row["Translate"]["X"], row["Translate"]["Z"])
               for row in byml(boot["Map/MainField/Location.smubin"]) + static["LocationMarker"] + static["LocationPointer"]
               if row.get("MessageID")}
    gamedata = sarc(boot["GameData/gamedata.ssarc"])
    flags = {row["DataName"] for name, payload in gamedata.items() if "/bool_data" in name
             for entries in byml(payload).values() for row in entries if row["DataName"].startswith("IsPlayed_Demo")}
    rows = []
    for photo, (scene, title, marker, hint_en, hint_ru) in enumerate(PHOTOS, 1):
        key = f"Demo{scene}_0"
        unit = tags[key]
        x, _, z = unit["Translate"]
        # The album sometimes names a whole region. Cross-check those spots against a nearby landmark.
        landmark = {133: "AdeyaVillage", 137: "PukuntoMt"}.get(scene, marker)
        mx, mz = markers[landmark]
        assert (x - mx)**2 + (z - mz)**2 < 700**2, (scene, marker)
        assert all(units[link["DestUnitHashId"]].get("UniqueName") == key for link in unit["LinksToObj"])
        flag = "IsPlayed_" + key
        assert flag in flags and flag.encode() in flow
        if photo <= 12:
            album_key = f"{photo - 1:04d}"
            # The Russian album captions are in English. Use the paired Russian map label.
            assert albums[0][album_key] == albums[1][album_key] == maps[0][marker]
        rows.append((0, photo, title, crc32(flag.encode()), x, z, titles[0][title], titles[1][title],
                     maps[0][marker], maps[1][marker], hint_en, hint_ru))
    for title, marker, hint_en, hint_ru in STORY:
        rows.append((1, 0, title, 0, 0, 0, titles[0][title], titles[1][title],
                     maps[0][marker], maps[1][marker], hint_en, hint_ru))
    for title, marker, quest, enemy_en, enemy_ru in DLC:
        quest_path = f"QuestMsg/QL_BalladOfHero{quest}.msbt"
        translations = [msbt_texts(files[quest_path]) for files in localizations]
        quest_title = [clean(translation[f"QL_BalladOfHero{quest}_Name"]) for translation in translations]
        assert enemy_en in clean(translations[0][f"QL_BalladOfHero{quest}_Finish"]), quest
        hint_en = f"Complete the three trials in {quest_title[0]} and defeat the phantasm of {enemy_en}."
        hint_ru = f"Пройдите три испытания в задании {quest_title[1]} и победите призрака {enemy_ru}."
        rows.append((2, 0, title, 0, 0, 0, titles[0][title], titles[1][title],
                     maps[0][marker], maps[1][marker], hint_en, hint_ru))
    rows.append((2, 0, 63, 0, 0, 0, titles[0][63], titles[1][63], maps[0]["StartPoint"], maps[1]["StartPoint"],
                 "Finish the final trial beneath the Shrine of Resurrection. Meet Kass outside and listen to his completed ballad.",
                 "Пройдите последнее испытание под Святилищем Жизни. После выхода поговорите с Кассом и послушайте его балладу."))
    assert {row[2] for row in rows} == set(range(41, 64)) and len(rows) == 23
    return rows


def generate(romfs):
    lines = ["// Generated by tools/gen_memory_cards.py from local game resources.\n"]
    for category, photo, title, flag, x, z, *fields in catalog(romfs):
        text = ", ".join(quoted(value) for value in fields)
        lines.append(f"    {{{category}, {photo}, 0x{flag:08x}, {x:.2f}f, {z:.2f}f, {text}}}, // {title:04d}\n")
    return "".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(args.romfs), encoding="utf-8", newline="\n")

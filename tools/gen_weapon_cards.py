#!/usr/bin/env python3
"""Generate Companion weapon cards from the local game text and actor parameters."""

import argparse
from pathlib import Path

import oead

from gen_ru_map_names import clean, messages, quoted
from nxfmt import byml, msbt_texts, sarc


PROFILES = ("WeaponSmallSword", "WeaponLargeSword", "WeaponSpear", "WeaponBow", "WeaponShield")

# These localized item titles belong to presentation actors for the Trial of the Sword.
# Their actor links use the Dummy parameters. The playable sword is Weapon_Sword_070.
PRESENTATION_ACTORS = {"Weapon_Sword_080", "Weapon_Sword_081"}

FIRE = ("While the weapon glows, hits deal fire damage.", "Пока оружие светится, удары обжигают цель.")
ICE = ("While the weapon glows, hits freeze enemies.", "Пока оружие светится, удары замораживают врагов.")
SHOCK = ("While the weapon glows, hits deal electric damage.", "Пока оружие светится, удары поражают током.")
BOOMERANG = ("Returns when thrown.", "Возвращается после броска.")
EFFECTS = {
    **{f"Weapon_{family}_{suffix}": effect for family in ("Sword", "Lsword", "Spear")
       for suffix, effect in (("033", FIRE), ("034", ICE), ("035", SHOCK))},
    **{actor: BOOMERANG for actor in ("Weapon_Sword_007", "Weapon_Sword_008", "Weapon_Sword_009",
                                     "Weapon_Sword_051", "Weapon_Sword_059", "Weapon_Lsword_051")},
    "Weapon_Sword_043": ("Stays lit until put away.", "Горит, пока его не уберут."),
    "Weapon_Sword_048": ("Casts three fireballs at once.", "Выпускает сразу три огненных шара."),
    "Weapon_Sword_049": ("Casts a wide burst of freezing air.", "Выпускает широкий поток ледяного воздуха."),
    "Weapon_Sword_050": ("Casts three balls of lightning at once.", "Выпускает сразу три электрических шара."),
    "Weapon_Sword_060": ("Casts fireballs.", "Выпускает огненные шары."),
    "Weapon_Sword_061": ("Casts waves of freezing air.", "Выпускает волны ледяного воздуха."),
    "Weapon_Sword_062": ("Casts balls of lightning.", "Выпускает электрические шары."),
    "Weapon_Sword_502": (
        "Defeats enemies in one hit while charged. Link also falls in one hit. Recharges after two uses.",
        "Пока оружие заряжено, оно побеждает врагов одним ударом. Линк тоже погибает от одного удара. После двух ударов оружие восстанавливает заряд.",
    ),
    "Weapon_Lsword_031": ("Useful for mining ore.", "Подходит для добычи руды."),
    "Weapon_Lsword_032": ("Useful for chopping trees.", "Подходит для рубки деревьев."),
    "Weapon_Lsword_056": ("Swings create gusts of wind.", "Взмах создаёт порыв ветра."),
    "Weapon_Lsword_074": ("Swings send out blades of wind.", "Взмах посылает воздушное лезвие."),
    "Weapon_Bow_023": ("Arrows fly on a flat trajectory.", "Стрелы летят по настильной траектории."),
    "Weapon_Bow_071": ("Fires light arrows during the battle with Dark Beast Ganon.",
                       "Стреляет световыми стрелами в битве с Чудовищем Ганоном."),
    "Weapon_Bow_072": ("Fires light arrows that travel in a straight line.",
                       "Стреляет световыми стрелами по прямой."),
}


def catalog(romfs):
    titles = []
    for locale in ("USen", "EUru"):
        titles.append({key[:-5]: clean(text)
                       for file, payload in messages(romfs, locale).items()
                       if file.startswith("ActorType/Weapon")
                       for key, text in msbt_texts(payload).items() if key.endswith("_Name") and clean(text)})
    info = byml((romfs / "Actor/ActorInfo.product.sbyml").read_bytes())["Actors"]
    entries = []
    for actor in info:
        name, profile = actor["name"], actor.get("profile")
        if profile not in PROFILES or name not in titles[0] or name in PRESENTATION_ACTORS:
            continue
        pack = sarc((romfs / f"Actor/Pack/{name}.sbactorpack").read_bytes())
        params = oead.aamp.ParameterIO.from_binary(
            next(payload for path, payload in pack.items() if path.endswith(".bgparamlist"))).objects
        attack = actor["attackPower"]
        life = actor["generalLife"]
        guard = actor["weaponCommonGuardPower"]
        assert attack == params["Attack"].params["Power"].v, name
        assert life == params["General"].params["Life"].v, name
        assert guard == params["WeaponCommon"].params["GuardPower"].v, name
        arrows = 1
        effects = [EFFECTS[name]] if name in EFFECTS else []
        targets = str(params["Attack"].params["SpHitActor"].v)
        ratio = params["Attack"].params["SpHitRatio"].v
        if targets.startswith("Enemy_Golem_WeakPoint"):
            effects.append((f"Deals {ratio:g}× damage to Talus weak points.",
                            f"Наносит в {ratio:g} раза больше урона по слабым местам глыбников."))
        elif targets.startswith("Enemy_Ganon,"):
            percent = round((ratio - 1) * 100)
            effects.append((f"+{percent}% damage against Guardians, the Blights and Calamity Ganon.",
                            f"+{percent}% урона по стражам, порождениям Ганона в Чудищах и Ганону-Бедствию."))
        if profile == "WeaponBow":
            bow = params["Bow"].params
            for flag, count in (("IsLeadShot", "LeadShotNum"), ("IsRapidFire", "RapidFireNum")):
                assert bow[flag].v == actor[f"bow{flag}"] and bow[count].v == actor[f"bow{count}"], name
                if bow[flag].v:
                    arrows *= bow[count].v
            if bow["IsLongRange"].v:
                effects.append(("Long-range aiming.", "Приближение при прицеливании."))
            if bow["IsGuardPierce"].v:
                effects.append(("Arrows can pierce guards.", "Стрелы пробивают защиту."))
            if bow["ArrowChargeRate"].v > 1:
                effects.append(("Quick draw.", "Ускоренное натяжение тетивы."))
        elif profile == "WeaponShield":
            shield = params["Shield"].params
            if shield["MirrorLevel"].v == 1:
                effects.append(("Reflects Guardian Scout beams.", "Отражает лучи малых стражей."))
            elif shield["MirrorLevel"].v == 2:
                effects.append(("Reflects Guardian beams.", "Отражает лучи стражей."))
            if attack > 0:
                effects.append(("A shield bash during a parry damages enemies.", "Удар щитом при парировании наносит урон."))
            if shield["RideBreakRatio"].v < 1:
                effects.append(("Wears down more slowly when shield surfing.", "Медленнее изнашивается при щитбординге."))
            elif shield["RideBreakRatio"].v > 1:
                effects.append(("Wears down more quickly when shield surfing.", "Быстрее изнашивается при щитбординге."))
            if shield["SurfingFriction"].v < 1:
                effects.append(("Glides more easily when shield surfing.", "Лучше скользит при щитбординге."))
        if name == "Weapon_Sword_070":
            sword = params["MasterSword"].params
            awakened = sword["TrueFormAttackPower"].v
            assert awakened == actor["masterSwordTrueFormAttackPower"] and params["WeaponCommon"].params["ShootBeam"].v
            assert sword["TrueFormBreakRatio"].v < 1
            effects.append((f"When awakened, attack rises to {awakened} and the sword wears down more slowly. Can fire a beam and recovers when depleted.",
                            f"Пробуждённый меч изнашивается медленнее, а его атака повышается до {awakened}. Меч выпускает луч и восстанавливает заряд."))
        if actor.get("Chemical", {}).get("Burnable"):
            effects.append(("Can catch fire.", "Может загореться."))
        russian = titles[1][name]
        if name == "Weapon_Bow_029":
            russian = russian.replace("cредоточия", "средоточия")
        assert russian and attack >= 0 and guard >= 0 and life > 0 and arrows >= 1, name
        rendered_effects = [" ".join(effect[lang] for effect in effects) for lang in range(2)]
        entries.append((PROFILES.index(profile), name, titles[0][name], russian, attack, guard, life, arrows, *rendered_effects))
    return sorted(entries)


def generate(romfs):
    header = "// Generated by tools/gen_weapon_cards.py from local game resources.\n"
    lines = []
    for category, actor, *fields in catalog(romfs):
        values = ", ".join(quoted(value) if isinstance(value, str) else str(value) for value in fields)
        lines.append(f"    {{{category}, {quoted(actor)}, {values}}}, // {actor}\n")
    return header + "".join(lines)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(args.romfs), encoding="utf-8", newline="\n")

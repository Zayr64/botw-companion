<p align="center">
  <img src="docs/images/banner.png" alt="BotW Companion: what is still missing in your Breath of the Wild save, on your Switch">
</p>

<p align="center">
  <a href="../../actions/workflows/build.yml"><img src="https://img.shields.io/github/actions/workflow/status/Zayr64/botw-companion/build.yml?branch=master&label=build&style=flat-square&labelColor=141b21" alt="Build status"></a>
  <img src="https://img.shields.io/badge/version-0.2.21-d6b35f?style=flat-square&labelColor=141b21" alt="Version 0.2.21">
  <img src="https://img.shields.io/badge/Nintendo%20Switch-Atmosph%C3%A8re-d6b35f?style=flat-square&labelColor=141b21" alt="Nintendo Switch with Atmosphère">
  <img src="https://img.shields.io/badge/language-English%20%7C%20Russian-d6b35f?style=flat-square&labelColor=141b21" alt="English and Russian">
</p>

<p align="center">
  <a href="#features">Features</a> ·
  <a href="#install">Install</a> ·
  <a href="#controls">Controls</a> ·
  <a href="#build">Build</a> ·
  <a href="#credits">Credits</a> ·
  <a href="docs/details.md">Details</a>
</p>

A Nintendo Switch homebrew app for *The Legend of Zelda: Breath of the Wild*. It reads your progress and shows, on the console itself, what is still missing on the map and what to do with what you carry.

It only reads: neither the save nor the running game is ever changed.

<p align="center">
  <img src="docs/images/map.jpg" alt="The map with what is missing and the path Link walked">
</p>

## Features

<table>
  <tr>
    <td width="50%"><img src="docs/images/legend.jpg" alt="The legend over the map"></td>
    <td width="50%"><img src="docs/images/korok.jpg" alt="The card of a Korok seed"></td>
  </tr>
  <tr>
    <td valign="top"><b>Map</b><br>Only what your save has not done yet, counted by type. Each of the 14 types can be hidden.</td>
    <td valign="top"><b>Cards</b><br>What each icon is. Korok seeds have a photo and a hint; quests, who gives them and the reward.</td>
  </tr>
  <tr>
    <td><img src="docs/images/dishes.jpg" alt="The Dishes tab"></td>
    <td><img src="docs/images/armor.jpg" alt="The Armor tab"></td>
  </tr>
  <tr>
    <td valign="top"><b>Dishes</b><br>The best dish for each effect with what is in your pouch, and the cheapest one of the same strength.</td>
    <td valign="top"><b>Armor</b><br>Every piece: what can be upgraded now, what is short, and where to get the ones you do not have.</td>
  </tr>
  <tr>
    <td><img src="docs/images/reserve.jpg" alt="The Reserve tab"></td>
    <td><img src="docs/images/on-the-map.jpg" alt="The places of a material on the map"></td>
  </tr>
  <tr>
    <td valign="top"><b>Reserve</b><br>How much of each material to keep for armor upgrades, and what each one is for.</td>
    <td valign="top"><b>Show on map</b><br>Armor, Reserve and EXP open the map at the nearest place that has what you need.</td>
  </tr>
  <tr>
    <td><img src="docs/images/sell.jpg" alt="The Sell tab"></td>
    <td><img src="docs/images/exp.jpg" alt="The EXP tab"></td>
  </tr>
  <tr>
    <td valign="top"><b>Sell</b><br>What to cook and what to sell as it is, for the most rupees.</td>
    <td valign="top"><b>EXP</b><br>The hidden points that make enemies stronger, and which enemies still give them.</td>
  </tr>
</table>

Normal Mode and Master Mode are both supported.

### Where the progress comes from

- **Game running** (app opened from the Album): straight from the game's memory, through Atmosphère's cheat service. This works with BotW **1.6.0** and **1.9.0** (1.9.0 by sklart, not yet checked on a console with this version). With any other, the app uses the copy it made of your save.
- **Game closed**: from the save, which is also copied to the SD card for the times the game is open.

Open the app once with the game closed so that this copy exists.

## Install

You need a Switch with [Atmosphère](https://github.com/Atmosphere-NX/Atmosphere) and the Homebrew Menu. There is no release yet: build the app (below), or sign in to GitHub and download `botw-companion-nro` from the latest [build](../../actions/workflows/build.yml).

1. Copy `botw-companion.nro` to `sdmc:/switch/botw-companion/`.
2. Open it from the Homebrew Menu and pick your profile.

### Files made from your own copy of the game

Some of what the app shows is the game's own data, which is not distributed here. The scripts in this repository make these files on a PC from a dump of your game:

| File | Goes to | Without it |
| --- | --- | --- |
| `cook-data.txt` | `sdmc:/switch/botw-compendium/` | Dishes, Armor, Reserve, Sell and EXP do not work |
| `quests.txt` | `sdmc:/switch/botw-unexplored/` | no quests on the map |
| `shrines.txt` | `sdmc:/switch/botw-companion/` | shrine cards without name and trial |
| `icons/` | `sdmc:/switch/botw-compendium/` | no pictures of items, dishes and enemies |

[docs/details.md](docs/details.md) has the commands, and the optional high-resolution map and game fonts.

### Language

The app follows the console's language: Russian on a console in Russian, English on any other ([docs/localization.md](docs/localization.md)). Russian translation by [sklart](https://github.com/sklart).

To use another language than the console's, on the map hold `ZL`, then `ZR`, and press `Y`. The choice applies the next time the app opens; "System" goes back to the console's.

## Controls

The bar at the bottom of the screen always shows what each button does. The main ones on the map:

| Control | Action |
| --- | --- |
| Left stick or touch | Move |
| Right stick | Zoom |
| `A` | Open what is under the aim, or go to the nearest missing object |
| `ZL` / `ZR` | With a card open: the previous or next object |
| `Y` | Center on Link |
| `ZR` | Show or hide the path Link walked |
| `X` | Legend: choose what the map shows |
| `-` | Read the running game again |
| `L` / `R` | Change tab |
| `+` | Exit |

## Build

Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with devkitA64, then:

```bash
pacman -S switch-mesa switch-glad switch-glm switch-freetype
make -C companion
```

The result is `companion/botw-companion.nro`. The two apps that became the Companion can still be built: `make` for the map alone and `make -C compendium` for the other tabs.

The tests run on a PC, with `g++` and `libglm-dev`:

```bash
bash tests/run_host_tests.sh
```

GitHub Actions runs them and builds the three apps on every push. `tools/hostview/` runs the interface on Linux and saves screenshots; see [its README](tools/hostview/README.md).

<details>
<summary>Folders of the repository</summary>

| Folder | Contents |
| --- | --- |
| `source/` | the map |
| `compendium/` | the other tabs |
| `companion/` | the build of the single app |
| `romfs/` | what ships inside the app |
| `tools/`, `compendium/tools/` | generators of the data tables, the icons and the files above |
| `tests/`, `compendium/tests/` | the tests that run on a PC |

</details>

## See also

[TotK Companion](https://github.com/Zayr64/totk-companion): the same for *Tears of the Kingdom*.

## Credits

- [lud99](https://github.com/lud99/botw-unexplored) wrote BotW Unexplored, the original app; [sklart](https://github.com/sklart/botw-unexplored) maintained the fork this one started from, and wrote the Russian translation and the live reading of BotW 1.9.0.
- [Zelda Dungeon](https://www.zeldadungeon.net/): the Korok photos and hints.
- [marcrobledo/savegame-editors](https://github.com/marcrobledo/savegame-editors), [MrCheeze/botw-waypoint-map](https://github.com/MrCheeze/botw-waypoint-map) and [d4mation/botw-unexplored-viewer](https://github.com/d4mation/botw-unexplored-viewer): save format and positions.
- [zeldaret/botw](https://github.com/zeldaret/botw): how the game cooks and how enemies get stronger.
- [leoetlino/botw](https://github.com/leoetlino/botw) and the [ZeldaMods object map](https://objmap.zeldamods.org/): the game's data in readable form.
- [savage13/cooking](https://github.com/savage13/cooking): the dishes the cooking simulator is tested against.

The rest is in [docs/details.md](docs/details.md#credits).

## License

The original project has no license file, so this fork cannot grant one either: the rights to each part stay with its author. The map picture, the Korok photos and the screenshots show the game and belong to Nintendo.

This is an unofficial project, not affiliated with Nintendo.

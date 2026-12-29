# BotW Companion

A Nintendo Switch homebrew app for *The Legend of Zelda: Breath of the Wild*. It reads your progress and shows, on the console itself, what is still missing on the map and what to do with what you carry.

It only reads: neither the save nor the running game is ever changed.

Current version: **0.2.21**. This is a fork of [lud99/botw-unexplored](https://github.com/lud99/botw-unexplored), by way of [sklart/botw-unexplored](https://github.com/sklart/botw-unexplored).

## What it does

Six tabs, switched with `L` and `R`:

| Tab | Shows |
| --- | --- |
| **Map** | What your save has not done yet: Korok seeds (with a photo and a hint), shrines, towers, Great Fairies, locations, quests, mini-bosses, Lynels, enemy camps, rare chests and breakable walls. Each category can be hidden. Also where Link is and the path he walked. |
| **Dishes** | The best dish for each effect with what is in your pouch, and the cheapest one of the same strength. |
| **Armor** | Every piece, what is missing and where to get it. |
| **Reserve** | How much of each material to keep for armor upgrades, and where to find what is short. |
| **Sell** | What to cook and what to sell as it is, for the most rupees. |
| **EXP** | The hidden points that make enemies stronger, and which enemies still give them. |

Armor, Reserve and EXP can open the map at the place they talk about. Normal Mode and Master Mode are both supported.

## Where the progress comes from

- **Game running** (app opened from the Album): straight from the game's memory, through Atmosphère's cheat service. This works with BotW **1.6.0** only. With another version, the app uses the copy it made of your save.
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

## Repository

| Folder | Contents |
| --- | --- |
| `source/` | the map |
| `compendium/` | the other tabs |
| `companion/` | the build of the single app |
| `romfs/` | what ships inside the app |
| `tools/`, `compendium/tools/` | generators of the data tables, the icons and the files above |
| `tests/`, `compendium/tests/` | the tests that run on a PC |

## Credits

- [lud99](https://github.com/lud99/botw-unexplored) wrote BotW Unexplored, the original app; [sklart](https://github.com/sklart/botw-unexplored) maintained the fork this one started from.
- [Zelda Dungeon](https://www.zeldadungeon.net/): the Korok photos and hints.
- [marcrobledo/savegame-editors](https://github.com/marcrobledo/savegame-editors), [MrCheeze/botw-waypoint-map](https://github.com/MrCheeze/botw-waypoint-map) and [d4mation/botw-unexplored-viewer](https://github.com/d4mation/botw-unexplored-viewer): save format and positions.
- [zeldaret/botw](https://github.com/zeldaret/botw): how the game cooks and how enemies get stronger.
- [leoetlino/botw](https://github.com/leoetlino/botw) and the [ZeldaMods object map](https://objmap.zeldamods.org/): the game's data in readable form.
- [savage13/cooking](https://github.com/savage13/cooking): the dishes the cooking simulator is tested against.

The rest is in [docs/details.md](docs/details.md#credits).

## License

The original project has no license file, so this fork cannot grant one either: the rights to each part stay with its author. The map picture and the Korok photos show the game and belong to Nintendo.

This is an unofficial project, not affiliated with Nintendo.

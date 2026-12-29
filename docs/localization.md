# Interface localization

The app follows the console's language: Russian on a console in Russian, English on any other. A
hidden menu on the map (hold `ZL`, then `ZR`, and press `Y`) keeps another choice in
`sdmc:/switch/botw-companion/language.txt`: `system`, or a language's tag. The translation, the catalog and the menu are by
[sklart](https://github.com/sklart).

The texts are in `locales/en.json` and `locales/ru.json`, looked up by key. `map.*`, `compendium.*` (the tabs) and
`diagnostic.*` (why the game could not be read) are contexts of their own; `shared.*` is for a text with the same
meaning in both the map and the tabs, and `glossary.*` for labels that come with the data. The English texts are the
reference: every other catalog has the same keys and parameters.

## Changing a text

1. Edit it in `locales/`, in every language. A new key also goes in `source/MapMessageKeys.inc` or
   `compendium/app/CompendiumMessageKeys.inc`.
2. Run `python3 tools/gen_language_catalog.py` and commit `source/LanguageCatalogData.inc` with it.
3. `bash tests/run_host_tests.sh` checks the catalogs: missing keys, different parameters, missing plural forms, or a
   compiled catalog out of date.

A text with a value in it is one message with a named parameter (`{count} at a time`), so that a language can put it
anywhere. One that depends on a count has the plural forms of the language (`one-other` or `slavic`).

## Adding a language

Copy `locales/en.json` to `<tag>.json`, with the BCP 47 tag of the console's language (`fr.json`, `pt-BR.json`), and
fill in `language`: the tag, the name, `gameSuffix` (the suffix of its files of names, below), the plural rule and the
number separators. A language with another plural rule needs it in `source/LanguageCatalog.cpp`.

## The names of the game

The names of dishes, armor, quests and shrines come from the files made from a dump of the game
([details.md](details.md)), so they can be in the game's own Russian: make the files with `--game-language EUru` and
copy them beside the English ones, as `cook-data.ru.txt`, `quests.ru.txt` and `shrines.ru.txt`. A file that is missing
or cut is replaced by the English one. The names of places and chest items and the Korok hints come with the app, in
English only.

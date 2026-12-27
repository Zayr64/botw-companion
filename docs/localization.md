# Interface localization

The map and Compendium render the same screens for every language. They look up stable message keys in the catalog under `locales/`. The `map.*`, `compendium.*` and `diagnostic.*` prefixes distinguish contexts. The `shared.*` prefix is for text with the same meaning and translation in both interfaces. Keep two context keys when the same English words express different actions or labels.

## Adding a language

1. Copy `locales/en.json` to a file named with the new language's BCP 47 tag, such as `fr.json` or `pt-BR.json`.
2. Set `language.tag` to that tag and `language.name` to the language's name as users read it. Set `gameSuffix` to the suffix of that language's locally generated game tables. The decimal and grouping separators are Unicode characters. An empty grouping separator disables digit grouping.
3. Choose `one-other` or `slavic` when it matches the language's rules. Supply each required plural form. A language with a different rule needs a new rule and focused tests.
4. Translate every message while retaining its key and named parameters. For example, a message with `{amount}` can move that parameter anywhere in the sentence. Write doubled braces for literal braces in a format string. Game names, descriptions and recipes are separate from the interface messages. Generate them locally as described in [Generating optional Companion data](local-game-data.md).
5. Run `python3 tools/gen_language_catalog.py` and commit the edited catalog and resulting `source/LanguageCatalogData.inc`. The latter contains only compiled interface translations. Run `python3 tools/gen_language_catalog.py --check` and `bash tests/run_host_tests.sh`.

The language menu enumerates the catalog metadata. The preference is stored in `switch/botw-companion/language.txt` as a language tag or `system`. Existing `en`, `ru` and `system` settings still work. Selection applies after restart. A regional system tag can fall back to its language, and an unavailable system language uses English.

## Editing a message

Use complete messages with named parameters for new dynamic text. Use a plural object for count-dependent phrases. The English catalog defines the message inventory and parameter signatures. Validation fails on missing keys, changed parameters, missing plural forms, duplicate JSON members, invalid UTF-8 or stale compiled messages.

The `locales/styles.json` file defines simple presentation variants. A variant applies capitalization and surrounding ASCII spaces to a plain message. It stores a reference to the original key, so edits to the words are made in one place. Use a separate context key if the translation itself differs.

Keep the map's numeric message aliases and the Compendium's key bindings in their source key lists. The map uses some contiguous entries to index game-state categories. Keep those entries in order when adding or moving a lookup key.

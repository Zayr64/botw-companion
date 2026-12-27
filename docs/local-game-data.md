# Generating optional Companion data

The interface translations under `locales/` are maintained as source. The game tables, guide data and icon overrides are generated on the user's computer. Place built files under the ignored `local-data/` directory or another private directory outside the clone.

Use Python 3.10 or later. Install `oead` and `evfl` in a Python environment that supports their wheels. The optional icon step also uses Pillow and the repository's existing texture parser. Provide already extracted local ROMFS directories with the base/update content and the DLC content. The scripts use the US English and EU Russian message packs from the update.

```sh
python3 tools/generate_local_companion_data.py \
  --romfs /path/to/updated-romfs \
  --dlc /path/to/dlc-romfs \
  --out /path/to/new-private-output
```

The output contains an `include/` directory of generated C++ data, a `switch/` directory for the SD card and a manifest of SHA-256 digests for comparing local runs. The command publishes the output directory only after generation succeeds. For SD text tables alone, use `--only-sd`.

To compile the expanded catalogs into your own NRO, build with the `include/` directory at `local-data/include/` inside the checkout. The default `--out` already uses that location. Run `make -C companion` and copy your NRO and the generated `switch/` files to your SD card. In a clean build the application shows a short explanation when opening a catalog that needs generated data.

The six SD tables have matching `.en.txt` and `.ru.txt` names. Existing English installations also recognize the legacy unsuffixed files. Add `--catalog-icons` to prepare local weapon and wildlife icon overrides. Any supplied reward or ingredient-consumption TSV stays local.

- Use `--rewards-en` and `--rewards-ru` to supply optional reviewed quest rewards. These TSV files use quest identifier and reward text.
- Use `--consume-en` and `--consume-ru` to supply optional Reserve requirements. These TSV files use finish flag, quest title, item actor and count.
- Use `--korok` to supply a private JSON object with all 900 numbered Russian hints.
- Use `--guide` to supply a private JSON object with reviewed map guides. Its `towers` array has 15 entries with `flag`, `placeEn`, `placeRu`, `ascentEn` and `ascentRu`. Its `fountains` array has five entries with `flag`, `residentEn`, `residentRu`, `placeEn` and `placeRu`. A `flag` is a save flag name or its unsigned 32-bit hash. Place Malanya last. Supply the four fountain prices as `offering` and Malanya's price as `horseGodOffering`.

Commit generator changes, authored interface translations and synthetic tests. Keep game dumps, generated game data, screenshots containing game resources, saves and built archives out of the pull request.

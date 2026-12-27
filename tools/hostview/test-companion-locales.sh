#!/usr/bin/env bash
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
build=${1:?pass the HostView build name}
out=${2:?pass a writable output directory}
sd=${3:?pass the generated switch directory}
: "${HOSTVIEW_SAVE_DIR:?use a local save fixture}"
: "${HOSTVIEW_SYSTEM_FONT:?use a local test font}"
mkdir -p "$out"
out=$(cd "$out" && pwd)
sd=$(cd "$sd" && pwd)
HOSTVIEW_SAVE_DIR=$(cd "$HOSTVIEW_SAVE_DIR" && pwd)
HOSTVIEW_SYSTEM_FONT=$(cd "$(dirname "$HOSTVIEW_SYSTEM_FONT")" && pwd)/$(basename "$HOSTVIEW_SYSTEM_FONT")
export HOSTVIEW_SAVE_DIR HOSTVIEW_SYSTEM_FONT
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

export HOSTVIEW_COMPANION=1
export HOSTVIEW_SD_DIR="$sd/botw-unexplored"
export HOSTVIEW_COMPENDIUM_DIR="$sd/botw-compendium"
export HOSTVIEW_COMPANION_DIR="$sd/botw-companion"

cat > "$work/tour" <<'TOUR'
wait 60
shot 01-map
press R
wait 70
shot 02-dishes
press LS
wait 25
shot 03-reserve
press LS
wait 25
shot 04-sell
press R
wait 25
shot 05-armor
press LS
wait 25
shot 06-weapons
press R
wait 25
shot 07-wildlife
press LS
wait 25
shot 08-treasure
press LS
wait 25
shot 09-characters
press R
wait 25
shot 10-exp
press LS
wait 25
shot 11-memories
press R
wait 25
press R
wait 25
shot 12-sell-retained
TOUR

for locale in ru en; do
    HOSTVIEW_LANGUAGE_FILE="$locale" bash "$here/run.sh" "$build" "$work/tour" "$out/$locale" closed
    log="$out/$locale/stdout-closed.txt"
    grep -Fxq "Language: $locale" "$log"
    grep -Fq '150 quests, END checked' "$log"
    grep -Fq '136 shrines, END checked' "$log"
    grep -Fq 'cook-data.txt: END checked' "$log"
    grep -Fq 'Computed dishes, combinations:' "$log"
    test "$(find "$out/$locale" -name '*.png' | wc -l)" -eq 12
    if [[ "$locale" == ru ]]; then
        grep -Fq 'LS=Вкладка' "$log"
        grep -Fq 'LS=Сброс масштаба' "$log"
        direction=UP
        target=en
    else
        grep -Fq 'LS=Tab' "$log"
        grep -Fq 'LS=Reset zoom' "$log"
        direction=DOWN
        target=ru
    fi
    printf 'wait 60\npress ZL ZR Y\nwait 10\nshot menu\npress %s\nwait 10\npress A\nwait 20\nshot saved\n' "$direction" > "$work/menu"
    HOSTVIEW_LANGUAGE_FILE="$locale" bash "$here/run.sh" "$build" "$work/menu" "$out/menu-$locale" closed
    grep -Fxq "$target" "$out/menu-$locale/language.txt"
    mkdir "$work/preference-$locale"
    cp "$out/menu-$locale/language.txt" "$work/preference-$locale/"
    printf 'wait 60\nshot restarted\n' > "$work/restart"
    HOSTVIEW_COMPANION_DIR="$work/preference-$locale" bash "$here/run.sh" "$build" "$work/restart" "$out/restart-$locale" closed
    grep -Fxq "Language: $target" "$out/restart-$locale/stdout-closed.txt"
done

printf 'NAVIGATION\t1\t1\nNAVIGATION\t1\t3\nNAVIGATION\t1\t4\nNAVIGATION\t2\t2\nNAVIGATION\t2\t6\nNAVIGATION\t3\t7\nNAVIGATION\t3\t8\nNAVIGATION\t3\t10\nNAVIGATION\t4\t5\nNAVIGATION\t4\t9\nNAVIGATION\t0\t0\nNAVIGATION\t1\t4\n' > "$work/expected"
for locale in ru en; do
    grep -E '^NAVIGATION[[:space:]]' "$out/$locale/stdout-closed.txt" > "$work/actual"
    diff -u "$work/expected" "$work/actual"
done

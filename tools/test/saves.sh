#!/bin/sh
# Save the first mission and load it in a new process using a fresh profile.
# Usage: tools/test/saves.sh BUILD/stl GAME
set -eu
stl=${1:?the stl program}
game=${2:?the game folder}
mkdir -p work
out=$(mktemp -d work/save-test.XXXXXX)
echo "Run logs and screenshots in $out"

run_game() {
    stage=$1
    shift
    code=0
    STL_USER="$out/user" HLE_FILETRACE=1 "$stl" --game "$game" --run --headless --mute \
        --resolution 1024x768 --language fr --watchdog 52 \
        --shot "$PWD/$out/$stage.bmp" --shot-after 19 --shot-every 3 \
        --key 32@3 --key 32@5 --key 32@7 --key 32@9 --key 32@11 --key 32@13 \
        --key 32@15 --key 32@17 --click 512,358@20 "$@" >"$out/$stage.log" 2>&1 || code=$?
    if [ "$code" != 4 ] || grep -aEq '=== fault|FATAL' "$out/$stage.log" ||
       ! grep -aq 'STL12S.dsl loaded' "$out/$stage.log"; then
        echo "Failed to run the first mission, see $out/$stage.log" >&2
        exit 1
    fi
}

run_game save --click 512,393@23 --key 32@33 --click 240,698@38 --click 512,332@42
set -- "$out/user/My Documents/STLSave"/IG_*.sav
if [ "$#" != 1 ] || [ ! -s "$1" ]; then
    echo "Expected a new in-mission save under $out/user" >&2
    exit 1
fi
before=$(cksum < "$1")
run_game load --click 512,495@24 --move 242,155@26 --click 242,155@30 --move 930,540@32
[ "$before" = "$(cksum < "$1")" ] || { echo "Loading changed the save" >&2; exit 1; }
# The menu reads headers when listing saves. Require another open after
# selection, before the mission script starts in the second process.
awk -v name="$(basename "$1")" '
    /\[input\] 30\.0s click/ { selected = 1 }
    selected && /CreateFileA/ && index($0, name) && / ok$/ { opened = 1 }
    opened && /STL12S.dsl loaded/ { resumed = 1 }
    END { exit !resumed }
' "$out/load.log" || { echo "No mission load from $1" >&2; exit 1; }
echo "Saved and reloaded $1"

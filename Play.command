#!/bin/sh
# Local macOS build (README). Use the same game and User directories on each launch.
set -eu
cd "$(dirname "$0")"
home="$PWD/work/local"
if [ ! -x "$home/build/host/stl" ] || [ ! -f "$home/game/Legacy.exe" ]; then
    echo "Build the game first (README, Local build on Apple Silicon)." >&2
    exit 1
fi
exec "$home/build/host/stl" --game "$home/game" --run --windowed "$@"

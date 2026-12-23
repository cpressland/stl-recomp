#!/bin/sh
# Before a tag: this checkout, with the pcrecomp app/pcrecomp.lock names, built
# from the game and played, headless. Needs the game, so no CI can do it.
#
#   tools/test/release_check.sh INSTALLED          # a folder install.py or the app made
#   tools/test/release_check.sh --iso star_trek_legacy.iso --patch star_trek_legacy_1_2_patch.exe   # or --download
#
# INSTALLED is copied, never written (on a Mac the copy takes no space). It is
# needed the first time; after that, "again" does. Everything goes in
# work/release-check, with each step's log in logs/, and is kept, so the next
# check redoes only what changed. Exits 0 only if every step passed.
set -eu
case ${1:-} in ''|-h|--help) sed -n '2,/^set -eu/{/^set -eu/d;p;}' "$0"; exit 2;; esac
FROM=$PWD                               # the arguments' paths start here
cd "$(dirname "$0")/../.."
TOP=$PWD
OUT=work/release-check
. tools/test/lib.sh
echo "$(git log -1 --format="%h %s")$([ -z "$(git status --porcelain)" ] || echo " (and changes not committed)")"
locked_pcrecomp "$OUT/pcrecomp"
export PCRECOMP="$OUT/pcrecomp"

step "the tools' tests" "$PY" -I tools/test/test_tools.py || :
step "the host on no lifted code" tools/test/host_build.sh "$OUT/host-build" || :

DEST=$OUT/install
case $1 in
  again) set -- ;;
  -*) ;;
  *)
    case $1 in /*) ;; *) set -- "$FROM/$1" ;; esac
    [ -f "$1/install.json" ] && [ -d "$1/game" ] || { echo "$1 is not an installed game" >&2; exit 2; }
    rm -rf "$DEST" && mkdir -p "$DEST"
    [ "$(uname)" = Darwin ] && clone=-Rc || clone=-R
    cp "$clone" "$1/game" "$1/install.json" "$DEST/"
    set -- ;;
esac
install() (
  cd "$FROM" && "$PY" -I "$TOP/tools/install/install.py" "$@"
)
step 'analysis, lift and compile' install --dest "$DEST" --pcrecomp "$PCRECOMP" "$@" || finish
step 'the game, into its first mission' tools/test/smoke.sh "$DEST/build/host/stl" "$DEST/game" "$OUT/smoke" || :
if [ "$(uname)" = Darwin ]; then
  step 'shaders drawn on the GPU' sh -c 'tools/dxso/build.sh && work/dxso_test' || :
fi
finish

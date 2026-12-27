#!/bin/sh
# Exercise the intro, menu and first campaign mission in headless mode.
# Open Campaign, start the mission, skip the cutscene, visit Hints, then
# dismiss the tutorial prompts and apply throttle. A lit but paused frame must fail.
#
#   tools/test/smoke.sh BUILD/stl GAME [OUT]      # OUT: the shots and the log (default work/smoke)
#
# Exits 0 if every stage drew and nothing faulted. Takes about four minutes.
set -u
STL=${1:?the stl program}; GAME=${2:?the game folder}; OUT=${3:-work/smoke}
rm -rf "$OUT" && mkdir -p "$OUT/shots"
OUT=$(cd "$OUT" && pwd)                 # the game runs in its own folder: absolute paths
STL_USER="$OUT/user" STL_SHOT="$OUT/shots" STL_SHOT_EVERY=2000 "$STL" --game "$GAME" --run --headless --mute --resolution 1024x768 --watchdog 230 \
    --click 512,358@75 --click 512,358@80 --click 512,393@90 --key 32@125 --click 655,649@132 --click 780,698@135 \
    --click 512,332@138 --click 512,332@144 --click 512,332@150 --click 512,332@156 \
    --key 0xBB@160 --key 0xBB@161 --key 0xBB@162 --key 0xBB@163 > "$OUT/run.log" 2>&1
code=$?
python3 -I - "$OUT" "$code" <<'PY'
import os, struct, sys
out, code = sys.argv[1], int(sys.argv[2])
log = open(os.path.join(out, 'run.log'), errors='replace').read()
def bright(p):
    b = open(p, 'rb').read(); w, h = struct.unpack_from('<ii', b, 18); off = struct.unpack_from('<I', b, 10)[0]
    row = (w * 3 + 3) & ~3
    return sum(b[off + y * row + x] for y in range(0, h, 16) for x in range(0, w * 3, 48)) / ((h // 16) * (w // 16) * 1.0)
shots = sorted(f for f in os.listdir(os.path.join(out, 'shots')) if f.endswith('.bmp'))
lit = [f for f in shots if bright(os.path.join(out, 'shots', f)) > 8]
# The tutorial pauses again when the ship reaches the planet. Check the
# speed readout before and after accelerating, even if the last shot is paused.
# At 1024x768 this crop contains the white speed digits and the Mmps suffix.
def speed_mask(name):
    with open(os.path.join(out, 'shots', name), 'rb') as f:
        b = f.read()
    w, h = struct.unpack_from('<ii', b, 18)
    if (w, h) != (1024, 768):
        return set()
    off = struct.unpack_from('<I', b, 10)[0]
    mask = set()
    for y in range(47, 73):
        for x in range(196, 300):
            i = off + ((h-1-y)*w+x)*3
            if min(b[i:i+3]) > 125:
                mask.add((x, y))
    return mask

def accelerated():
    before, marker, after = log.partition('[input] 160.0s key 187')
    previous = [name for name in shots if name in before]
    if not marker or not previous:
        return False
    initial = speed_mask(previous[-1])
    if len(initial) < 100:
        return False
    for name in shots:
        if name in after:
            current = speed_mask(name)
            if len(current) > 100 and len(initial ^ current) > 80:
                return True
    return False

checks = [
    ('ran until the watchdog (exit 4)', code == 4),
    ('no fault', '=== fault' not in log and 'FATAL' not in log),
    ('every shader translated and compiled', 'not translated' not in log and 'does not compile' not in log),
    ('pipelines all made', '] pipeline:' not in log),
    ('the input reached the game', log.count('[input]') == 14),
    ('the campaign started (its first mission\'s script loaded)', 'STL12S.dsl loaded' in log),
    ('at least 8 screenshots with a picture', len(lit) >= 8),
    ('the HUD speed changed after throttle', accelerated()),
    ('the last screenshot has a picture (the mission)', bool(shots) and shots[-1] in lit),
]
bad = 0
for name, ok in checks:
    print(('ok    ' if ok else 'FAIL  ') + name); bad += not ok
print('%d shots, %d with a picture; log and shots in %s' % (len(shots), len(lit), out))
sys.exit(1 if bad else 0)
PY

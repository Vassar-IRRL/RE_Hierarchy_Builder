#!/usr/bin/env bash
#
# Verify the firmware and the web app without an Arduino IDE or a robot.
#
#   ./tools/check.sh
#
# What it catches that a syntax check does not: CogDisplay.cpp is compiled
# separately from the sketch, so a build switch defined in the wrong place
# produces a LINK error, not a compile error. That failure is invisible to
# `g++ -fsyntax-only` on individual files. This links a real two-translation-
# unit build at every display setting.
#
# The stub headers under tools/stubs/ stand in for the Arduino core, Servo and
# Arduino_GigaDisplay_GFX. They declare only what this firmware uses. If a
# check fails with "no member named X", the stub is behind the real API —
# add the signature, do not work around it in the firmware.
#
# Not a substitute for compiling on hardware: it cannot catch board-specific
# behaviour, timing, or anything about the servos. It catches the mistakes
# that are expensive to find on a bench.

set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STUBS="$ROOT/tools/stubs"
SKETCH="$ROOT/arduino/ethology_robot_firmware"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

fail=0
pass() { printf '  \033[32m✓\033[0m %s\n' "$1"; }
bad()  { printf '  \033[31m✗\033[0m %s\n' "$1"; fail=1; }

# ── 1. Firmware links at every display setting ───────────────────────────────
# CogBluetooth is excluded: it needs ArduinoBLE, which is not stubbed. The
# classes below are the ones the student download ships, plus CogDisplay.
echo "Firmware link check"

CLASSES=(EthologyRobot Robot CogServo CogAnaDigi CogProximity CogLight CogCollision CogDisplay)

cp "$STUBS"/*.h "$STUBS"/stubs.cpp "$STUBS"/harness.cpp "$WORK/"
cp "$SKETCH"/PAWConfig.h "$WORK/"
for c in "${CLASSES[@]}"; do
    cp "$SKETCH/$c.h" "$SKETCH/$c.cpp" "$WORK/" 2>/dev/null || {
        bad "missing source: $c"; continue; }
done

SRCS=(harness.cpp stubs.cpp)
for c in "${CLASSES[@]}"; do SRCS+=("$c.cpp"); done

for cfg in "0 0" "1 0" "1 1"; do
    set -- $cfg
    sed -e "s/^#define PAW_USE_DISPLAY .*/#define PAW_USE_DISPLAY $1/" \
        -e "s/^#define PAW_DISPLAY_DEV .*/#define PAW_DISPLAY_DEV $2/" \
        "$SKETCH/PAWConfig.h" > "$WORK/PAWConfig.h"

    if (cd "$WORK" && g++ -std=gnu++17 -Wall -I. "${SRCS[@]}" -o /dev/null 2>err.txt); then
        pass "USE_DISPLAY=$1 DISPLAY_DEV=$2"
    else
        bad "USE_DISPLAY=$1 DISPLAY_DEV=$2"
        grep -m5 -E 'undefined reference|error:' "$WORK/err.txt" | sed 's/^/      /'
    fi
done

# ── 2. The web app's script parses ───────────────────────────────────────────
echo "Web app"
if command -v node >/dev/null 2>&1; then
    if node -e '
        const fs = require("fs");
        const html = fs.readFileSync(process.argv[1], "utf8");
        const js = html.split("<script>")[1].split("</scr"+"ipt>")[0];
        new Function(js);
    ' "$ROOT/index.html" 2>"$WORK/js.txt"; then
        pass "index.html script parses"
    else
        bad "index.html script"
        sed 's/^/      /' "$WORK/js.txt" | head -5
    fi
else
    printf '  - node not installed; skipping the script parse check\n'
fi

# -- 3. Every download is self-contained -------------------------------------
# A sketch that includes a header the ZIP does not carry fails on the student's
# machine, not here. This happened once: the receiver sketch included
# CogDisplay.h while the bundler shipped it only when the display was on.
echo "Download bundles"
if python3 "$ROOT/tools/bundle-includes.py" "$ROOT"; then
    pass "every #include resolves inside the bundle"
else
    bad "a bundle has an unresolved include"
fi

# -- 4. Every stamped setting can actually be stamped -------------------------
# The web app fills PAWConfig.h in by replacing #define lines. If a copy lacks
# a define, the replace silently finds nothing and the download ships the
# default — no error anywhere. The list of settings is read from stampConfig()
# in index.html, so adding a setting there without adding it here fails.
echo "Config stamping"
cfg_ok=1
for f in firmware/display/PAWConfig.h firmware/ble/PAWConfig.h; do
    if ! cmp -s "$SKETCH/PAWConfig.h" "$ROOT/$f"; then
        bad "$f differs from the sketch's PAWConfig.h"; cfg_ok=0
    fi
done
STAMPED=$(sed -n '/^function stampConfig/,/^}/p' "$ROOT/index.html" \
          | grep -o '#define PAW_[A-Z_]*' | awk '{print $2}' | sort -u)
for d in $STAMPED; do
    if ! grep -q "^#define $d " "$SKETCH/PAWConfig.h"; then
        bad "PAWConfig.h has no '#define $d' for the app to stamp"; cfg_ok=0
    fi
done
[[ $cfg_ok -eq 1 ]] && pass "all $(echo "$STAMPED" | wc -w | tr -d ' ') stamped settings present in every PAWConfig.h"

# Both light-sensor directions must compile.
for v in 0 1; do
    sed "s/^#define PAW_LIGHT_HIGH_IS_BRIGHT .*/#define PAW_LIGHT_HIGH_IS_BRIGHT $v/" \
        "$SKETCH/PAWConfig.h" > "$WORK/PAWConfig.h"
    if (cd "$WORK" && g++ -std=gnu++17 -Wall -I. -c CogLight.cpp -o /dev/null 2>lerr.txt); then
        pass "CogLight compiles with PAW_LIGHT_HIGH_IS_BRIGHT=$v"
    else
        bad "CogLight with PAW_LIGHT_HIGH_IS_BRIGHT=$v"
        head -3 "$WORK/lerr.txt" | sed 's/^/      /'
    fi
done

# -- 5. The bundled copy matches the sketch ───────────────────────────────────
echo "Firmware sync"
if bash "$ROOT/sync-firmware.sh" "$ROOT/arduino" >"$WORK/sync.txt" 2>&1; then
    pass "firmware/ethology matches arduino/, manifest agrees"
else
    bad "sync-firmware.sh"
    sed 's/^/      /' "$WORK/sync.txt" | head -8
fi

echo
# -- 6. The generator and the template agree -----------------------------------
# The download is now one file: index.html splices rungs into
# arduino/ethology_template/ethology_template.ino. Every guard and action name in
# BEHAVIOR_CODE has to exist as a function in that template, and the template has
# to carry the two markers the splice targets. Rename a function in one place and
# the generated sketch stops compiling on the student's machine, not here.
echo "Flat template"
TPL="$ROOT/arduino/ethology_template/ethology_template.ino"
tpl_ok=1
if [[ ! -f "$TPL" ]]; then
    bad "no template at arduino/ethology_template/ethology_template.ino"; tpl_ok=0
else
    for m in "// ===== BEGIN HIERARCHY =====" "// ===== END HIERARCHY ====="; do
        grep -qF "$m" "$TPL" || { bad "template is missing: $m"; tpl_ok=0; }
    done
    # Names the app will emit, read straight out of BEHAVIOR_CODE.
    NAMES=$(sed -n '/^const BEHAVIOR_CODE/,/^};/p' "$ROOT/index.html" \
            | grep -oP '"\K[a-zA-Z]+(?=\(\)")' | sort -u)
    for n in $NAMES; do
        grep -qP "^(void|bool|int) $n\(" "$TPL" \
            || { bad "BEHAVIOR_CODE names $n(), which the template does not define"; tpl_ok=0; }
    done
    grep -qP '^\s*return map\(raw, 0, 1023, \d+, \d+\);$' "$TPL" \
        || { bad "template has no readLight() map line for the light setting to rewrite"; tpl_ok=0; }
    # index.html carries a copy of the template so the page works off the disk
    # with no web server. A stale copy is silent: students download old code
    # and nothing warns anyone. Re-run tools/embed-template.py to fix.
    python3 - "$ROOT" <<'EMB'
import io, os, sys
root = sys.argv[1]
tpl  = io.open(os.path.join(root,"arduino","ethology_template","ethology_template.ino"), encoding="utf-8").read()
html = io.open(os.path.join(root,"index.html"), encoding="utf-8").read()
OPEN = '<script type="text/plain" id="sketch-template">'
if OPEN not in html:
    sys.exit("index.html has no sketch-template block")
a = html.index(OPEN) + len(OPEN)
b = html.index("</script>", a)
sys.exit(0 if html[a:b].strip() == tpl.strip() else
         "embedded template differs from the .ino - run tools/embed-template.py")
EMB
    if [[ $? -ne 0 ]]; then
        bad "index.html's embedded copies are stale"; tpl_ok=0
    fi
    # The BLE receiver is spliced into the template at anchors that already
    # exist in it. A renamed or duplicated anchor splices into the wrong place.
    HAR="$ROOT/arduino/ethology_template/ble_harness.inc"
    [[ -f "$HAR" ]] || { bad "no ble_harness.inc"; tpl_ok=0; }
    while IFS= read -r anchor; do
        n=$(grep -cF "$anchor" "$TPL")
        [[ "$n" == "1" ]] || { bad "BLE anchor appears $n times in the template: $anchor"; tpl_ok=0; }
    done <<ANCHORS
#include <Servo.h>
void setup() {
    Serial.println("Ethology robot ready.");
ANCHORS
    # Everything the harness calls must exist in the template.
    for f in frontBumperHit backBumperHit objectNear lightOffToOneSide \
             escapeFrontCollision escapeBackCollision avoidObject approachObject \
             approachLight avoidLight cruiseStraight cruiseArc; do
        grep -qP "^(void|bool) $f\(" "$TPL" \
            || { bad "ble_harness.inc calls $f(), absent from the template"; tpl_ok=0; }
    done
    grep -qF 'const char* ROBOT_NAME = "RobotA";' "$HAR" \
        || { bad "harness has no ROBOT_NAME line for the picker to set"; tpl_ok=0; }
    [[ $tpl_ok -eq 1 ]] && pass "$(echo "$NAMES" | wc -w | tr -d ' ') generated names resolve, markers and light line present"
fi

if [[ $fail -eq 0 ]]; then
    echo "All checks passed."
else
    echo "FAILURES above."
fi
exit $fail

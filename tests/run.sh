#!/usr/bin/env bash
# Checks the whole library. Run it from anywhere; needs a C++17 compiler (set CXX to choose one).
#   tests/run.sh            versions, headers, programs, regression tests and vocal self-checks
#   tests/run.sh versions   the banner, the docs and the watermark state the same version, and the web verifier is up to date
#   tests/run.sh headers    every header compiles on its own
#   tests/run.sh programs   the README example, all examples and all tools compile
#   tests/run.sh tests      build and run the regression tests
#   tests/run.sh vocal      build and run the Yune v3 and v4 self-checks
set -euo pipefail
cd "$(dirname "$0")/.."

export CXX=${CXX:-c++}
export FLAGS="-std=c++17 -Wall -Wextra -I."
export OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
JOBS=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)

# Runs a command per input line in parallel; fails if any of them does.
each() { xargs -P "$JOBS" -I{} bash -c "$1"; }

versions() {
    echo "== versions"
    local v bad=0
    v=$(sed -nE 's/.*kDefaultEngineVersion = pack_engine_version\(([0-9]+)u, ([0-9]+)u, ([0-9]+)u\).*/\1.\2.\3/p' wauvio/core/watermark.hpp)
    # file | text around the version; every place that names the current version
    while IFS='|' read -r file text; do
        grep -qF -- "${text//@/$v}" "$file" || { echo "FAILED $file: expected \"${text//@/$v}\""; bad=1; }
    done <<'END'
wauvio.hpp|Music Synthesis Engine  v@
docs/nav.js|What’s new (v@)
docs/nav.js|View v@ changelog">v@</a>
docs/index.html|<title>Wauvio @ documentation
docs/index.html|documentation for Wauvio @:
docs/index.html|<span class="ver-pill">Wauvio v@</span>
docs/index.html|class="btn" href="changelog">What’s new in @</a>
docs/index.html|<li><a href="changelog">What’s new in @</a>
docs/index.html|compiled against <strong>Wauvio @</strong>
docs/getting-started.html|<strong>Wauvio @ note:</strong>
docs/verify.html|verifier.js?v=@"
docs/changelog.html|<title>What’s new (v@)
docs/changelog.html|<h1>What’s new in Wauvio @</h1>
END
    # the version in this link makes browsers fetch the new sidebar after a release
    for file in docs/*.html; do
        grep -qF "nav.js?v=$v\"" "$file" || { echo "FAILED $file: expected \"nav.js?v=$v\""; bad=1; }
    done
    grep -qF "Built from: $(tools/verifier/stamp.sh)" docs/assets/verifier/worker.js ||
        { echo "FAILED docs/assets/verifier/worker.js is out of date: run tools/verifier/build.sh"; bad=1; }
    return $bad
}

headers() {
    echo "== headers"
    if command -v python3 > /dev/null; then python3 wauvio/sfx/emoji/gen_emoji_pack.py --check; python3 wauvio/sfx/scenes/gen_scene_pack.py --check; python3 wauvio/ext/presets/gen_instrument_pack.py --check; fi
    find wauvio.hpp wauvio -name '*.hpp' | sort |
        each 'echo "#include \"{}\"" | $CXX $FLAGS -fsyntax-only -x c++ - || { echo "FAILED {}"; exit 1; }'
}

programs() {
    echo "== programs"
    awk '/^```cpp/ { on = 1; next } /^```/ { on = 0 } on' README.md > "$OUT/readme.cpp"
    { echo "$OUT/readme.cpp"; find docs/examples wauvio -name '*.cpp' | sort; } |
        each '$CXX $FLAGS -fsyntax-only {} || { echo "FAILED {}"; exit 1; }'
}

tests() {
    echo "== tests"
    ls tests/test_*.cpp |
        each 'n=$(basename {} .cpp); $CXX $FLAGS -O2 {} -o "$OUT/$n" -pthread && "$OUT/$n" > "$OUT/$n.log" 2>&1; r=$?; echo "$n: $(cat "$OUT/$n.log")"; exit $r'
}

vocal() {
    echo "== vocal"
    printf '%s\n' 3 4 |
        each '$CXX $FLAGS -O2 wauvio/vocal/yune-v{}/tools/selfcheck.cpp -o "$OUT/vocal{}" -pthread && "$OUT/vocal{}" > "$OUT/vocal{}.log" 2>&1; r=$?; echo "Yune v{}: $(tail -n 1 "$OUT/vocal{}.log")"; [ $r -eq 0 ] || cat "$OUT/vocal{}.log"; exit $r'
}

if [ $# -eq 0 ]; then set -- versions headers programs tests vocal; fi
for step in "$@"; do
    case $step in
        versions|headers|programs|tests|vocal) "$step" ;;
        *) echo "unknown step: $step" >&2; exit 2 ;;
    esac
done
echo "all good"

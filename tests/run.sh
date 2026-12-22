#!/usr/bin/env bash
# Checks the whole library. Run it from anywhere; needs a C++17 compiler (set CXX to choose one).
#   tests/run.sh            headers, programs, regression tests and vocal self-checks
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

headers() {
    echo "== headers"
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

if [ $# -eq 0 ]; then set -- headers programs tests vocal; fi
for step in "$@"; do
    case $step in
        headers|programs|tests|vocal) "$step" ;;
        *) echo "unknown step: $step" >&2; exit 2 ;;
    esac
done
echo "all good"

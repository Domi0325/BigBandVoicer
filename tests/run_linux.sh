#!/bin/bash
# Full test run. Usage: tests/run_linux.sh [JUCE 8.0.6 checkout]
# Without the argument only the JUCE-free tests run. The golden comparison needs
# the v0.3.4-baseline and release-v0.3.5a git tags of the local repository.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd); W=${BBV_WORK:-$(mktemp -d)}; mkdir -p "$W"; cd "$ROOT"
say(){ printf '\n== %s\n' "$*"; }
export PYTHONDONTWRITEBYTECODE=1
say "v0.3.4 attack tests (original file)"; g++ -std=c++17 -O2 tests/JazzAttackTests.cpp -o "$W/attack"; "$W/attack" | tee "$W/attack.txt"
diff <(tail -n +3 handoff/BASELINE_TEST_REPORT.txt) "$W/attack.txt" && echo "matches BASELINE_TEST_REPORT.txt"
say "routing contract"; python3 tests/check_contract.py
say "bridge v4 on mock FL Studio"; python3 -W ignore tests/test_bridge.py 2>&1 | tail -4
say "voice engine"; g++ -std=c++17 -O2 tests/VoiceEngineTests.cpp -o "$W/engine"; "$W/engine"
say "voice engine, address + undefined-behaviour sanitizers"; g++ -std=c++17 -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/VoiceEngineTests.cpp -o "$W/engine_san"; "$W/engine_san"
say "lead and chord detection (plain, then sanitizers)"; g++ -std=c++17 -O2 tests/LeadDetectTests.cpp -o "$W/lead"; "$W/lead"; g++ -std=c++17 -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/LeadDetectTests.cpp -o "$W/lead_san"; "$W/lead_san"
say "organic engine 2.0 (plain, then sanitizers)"; g++ -std=c++17 -O2 tests/OrganicMotorTests.cpp -o "$W/organic"; "$W/organic"; g++ -std=c++17 -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined tests/OrganicMotorTests.cpp -o "$W/organic_san"; "$W/organic_san" | tail -1
[ $# -ge 1 ] || { echo; echo "JUCE tests skipped (no path given)"; exit 0; }
say "whole plugin in real JUCE"
# Only headers that are missing on a bare machine are switched off.
export CXXFLAGS="${CXXFLAGS:-} -DJUCE_ALSA=0 -DJUCE_JACK=0 -DJUCE_USE_XRANDR=0 -DJUCE_USE_XINERAMA=0 -DJUCE_USE_XCURSOR=0 -DJUCE_USE_XRENDER=0 -DJUCE_USE_XSHM=0"; export CFLAGS="$CXXFLAGS"
mkdir -p "$W/pc" "$W/base" "$W/base35a"; printf 'Name: alsa\nDescription: placeholder\nVersion: 1.2\nLibs:\nCflags:\n' > "$W/pc/alsa.pc"; export PKG_CONFIG_PATH="$W/pc${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
git archive v0.3.4-baseline | tar -x -C "$W/base"; git archive release-v0.3.5a | tar -x -C "$W/base35a"
cmake -G Ninja -S . -B "$W/juce" -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_SOURCE_DIR_JUCE="$1" -DBBV_HOST_TESTS=ON -DBBV_BASELINE_DIR="$W/base" -DBBV_035A_DIR="$W/base35a" > "$W/cmake.log" 2>&1 || { tail -30 "$W/cmake.log"; exit 1; }
cmake --build "$W/juce" --target GoldenBaseline Golden035a GoldenNew PluginTests > "$W/build.log" 2>&1 || { grep -A5 error "$W/build.log"; exit 1; }
cd "$W"; juce/GoldenBaseline 1500 baseline.state > golden_old.txt; juce/GoldenNew 1500 > golden_new.txt
cmp golden_old.txt golden_new.txt; echo "Golden: $(wc -l < golden_old.txt) output lines byte-identical to v0.3.4 (1500 sessions)"
juce/Golden035a 1500 035a.state 035a > golden_old.txt; juce/GoldenNew 1500 - 035a > golden_new.txt
cmp golden_old.txt golden_new.txt; echo "Golden: $(wc -l < golden_old.txt) output lines byte-identical to v0.3.5a (1500 sessions)"
juce/PluginTests baseline.state 035a.state
say "ALL TESTS PASSED"

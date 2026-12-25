#!/bin/bash
# Genetic search of AI weights (item 129): rounds of computer-only games, the best candidates become the parents of the
# next round. Builds the release game first, then plays with tools/aitest/evolve.py (see its docstring and the README).
#
# usage (from WSL, in the repository):  tools/aitest/run_evolve.sh [SPEC] [GENERATIONS] [JOBS] [more evolve.py options]
#        (from Windows):                tools\aitest\run_evolve.bat [SPEC] [GENERATIONS] [JOBS]
#
# SPEC: a spec file (default tools/aitest/specs/evolve/default.json). GENERATIONS: the rounds (0 or empty: the spec's).
# JOBS: games at once (0 or empty: the number of cores less two). Further arguments go to evolve.py, e.g. --name NAME,
# --population 40, --games-per-candidate 16.
# The search is kept in tools/aitest/results/evolve/NAME/ (NAME: the spec's file name unless --name); started again with the
# same name, a stopped search (Ctrl+C, closed window, restart) goes on in the round where it stopped.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
SPEC=${1:-$HERE/specs/evolve/default.json}
GENERATIONS=${2:-0}
JOBS=${3:-0}
EXTRA=("${@:4}")

cd "$REPO"
# build the release game (and check the test folder), as run_plan.sh does for the round trips
AITEST_BUILD_ONLY=1 "$HERE/run_local.sh" "$SPEC"
if [ -z "${AITEST_RUN_ROOT:-}" ] && [[ "$REPO" == /mnt/* ]]; then
    source "$HERE/run_root.sh"
fi
export AITEST_RUN_ROOT=${AITEST_RUN_ROOT:-$REPO/localtest/run}

ARGS=(--binary "$REPO/build/linux-x64-release/max-port")
if [ "$GENERATIONS" != "0" ] && [ -n "$GENERATIONS" ]; then
    ARGS+=(--generations "$GENERATIONS")
fi
if [ "$JOBS" != "0" ] && [ -n "$JOBS" ]; then
    ARGS+=(--jobs "$JOBS")
fi
exec python3 "$HERE/evolve.py" "$SPEC" "${ARGS[@]}" "${EXTRA[@]}"

#!/bin/bash
# Stage C Macro-Commander training on top of the elim144_rich winner (g11_c11):
# 144x144 Rich-Resources Elimination, 250/300 turns, Too Much! (250) credits, Axis Inc. clan, Engineers Full loadout.
#
# Usage (from WSL, in the repository):
#   tools/aitest/run_commander_elim144.sh [GENERATIONS] [JOBS] [extra train_commander.py options]
#
# Defaults: GENERATIONS=20, JOBS=10. Fully resumable (Ctrl+C and re-run the same command to continue).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
GENERATIONS=${1:-20}
JOBS=${2:-10}
EXTRA=("${@:3}")

cd "$REPO"
exec python3 "$HERE/train_commander.py" \
  --mode elim144 \
  --name cmd_elim144_axis \
  --base-arm "$HERE/results/evolve/elim144_rich/best.json" \
  --generations "$GENERATIONS" \
  --pairs 8 \
  --worlds 4 \
  --jobs "$JOBS" \
  --binary "$REPO/build/linux-x64-release/max-port" \
  "${EXTRA[@]}"

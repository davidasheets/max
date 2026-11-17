#!/bin/bash
# Runs every spec of a test plan folder in name order, then writes each report.
#
# usage (from WSL, in the repository):  tools/aitest/run_plan.sh tools/aitest/specs/plan1 [JOBS] [FILTER]
#        (from Windows):                tools\aitest\run_plan.bat tools/aitest/specs/plan1 [JOBS] [FILTER]
#
# FILTER is a part of the spec names to run, e.g. "p1_a" for the noise games only (default: all). The run can be
# stopped (Ctrl+C) and started again: finished games are skipped. At the end every experiment of the folder has
# tools/aitest/results/<name>/report.md, and tools/aitest/results/<folder>-done.txt lists what finished.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PLAN=${1:?plan folder}
JOBS=$2
FILTER=${3:-}
DONE="$HERE/results/$(basename "$PLAN")-done.txt"
mkdir -p "$HERE/results"

for SPEC in $(ls "$PLAN"/*.json | sort); do
    NAME=$(basename "$SPEC" .json)
    if [ -n "$FILTER" ] && [[ "$NAME" != *"$FILTER"* ]]; then
        continue
    fi
    echo "=== $NAME ($(date '+%Y-%m-%d %H:%M')) ==="
    if "$HERE/aitest.sh" run "$SPEC" $JOBS; then
        echo "$NAME finished $(date '+%Y-%m-%d %H:%M')" >> "$DONE"
    else
        echo "$NAME stopped with an error $(date '+%Y-%m-%d %H:%M'), see results/$NAME/failures.jsonl" >> "$DONE"
    fi
done
echo "plan done: $DONE"

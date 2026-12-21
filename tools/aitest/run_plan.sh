#!/bin/bash
# Runs every spec of a test plan folder in name order, then writes each report.
#
# usage (from WSL, in the repository):  tools/aitest/run_plan.sh tools/aitest/specs/plan1 [JOBS] [FILTER] [TIMEOUT]
#        (from Windows):                tools\aitest\run_plan.bat tools/aitest/specs/plan1 [JOBS] [FILTER] [TIMEOUT]
#
# JOBS empty or 0: the number of cores less two. FILTER "all" (or empty): every spec. TIMEOUT: the seconds a game may take,
# for every game of the run, over what the specs say (e.g. 1600); empty or 0: as the specs say.
#
# FILTER is a part of the spec names to run, e.g. "p1_a" for the noise games only (default: all). The run can be
# stopped (Ctrl+C, closing the window, a restart of the PC) and started again with the same command: finished games
# are skipped, games that did not finish (stopped, timed out or crashed) are played again from their start. At the end every experiment of the folder has
# tools/aitest/results/<name>/report.md, tools/aitest/results/<folder>-done.txt lists what finished, and
# tools/aitest/results/<folder>-report.md sums up the plan (tools/aitest/plan_report.py, also by hand at any time).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
PLAN=${1:?plan folder}
JOBS=$2
if [ "$JOBS" = "0" ]; then
    JOBS=""
fi
FILTER=${3:-}
if [ "$FILTER" = "all" ]; then
    FILTER=""
fi
TIMEOUT=${4:-0}
DONE="$HERE/results/$(basename "$PLAN")-done.txt"
mkdir -p "$HERE/results"
RATE_FILE=$(mktemp "${TMPDIR:-/tmp}/max-aitest-rate.XXXXXX")
trap 'rm -f "$RATE_FILE"' EXIT

for SPEC in $(ls "$PLAN"/*.json | sort); do
    NAME=$(basename "$SPEC" .json)
    if [ -n "$FILTER" ] && [[ "$NAME" != *"$FILTER"* ]]; then
        continue
    fi
    echo "=== $NAME ($(date '+%Y-%m-%d %H:%M')) ==="
    STATUS=0
    if python3 -c 'import json,sys; sys.exit(0 if "roundtrip" in json.load(open(sys.argv[1])) else 1)' "$SPEC"; then
        # save and load round trips: build, then roundtrip_plan.py plays the pairs
        AITEST_BUILD_ONLY=1 "$HERE/run_local.sh" "$SPEC" || STATUS=$?
        if [ "$STATUS" -eq 0 ]; then
            python3 "$HERE/roundtrip_plan.py" "$SPEC" "$JOBS" || STATUS=$?
        fi
    else
        AFTER_TURNS=$(python3 "$HERE/plan_status.py" --after-turns "$PLAN" "$FILTER" "$NAME" 2>/dev/null || echo "")
        if [ -n "$AFTER_TURNS" ]; then
            export AITEST_AFTER_TURNS="$AFTER_TURNS"
            export AITEST_AFTER_LABEL="all runs"
        else
            unset AITEST_AFTER_TURNS AITEST_AFTER_LABEL
        fi
        export AITEST_RATE_FILE="$RATE_FILE"
        "$HERE/aitest.sh" run "$SPEC" "$JOBS" "$TIMEOUT" || STATUS=$?
    fi
    if [ "$STATUS" -eq 130 ]; then
        echo "stopped; run the same command again to go on where it stopped"
        echo "counting the results of the plan (a few seconds; Ctrl+C skips it)..."
        python3 "$HERE/plan_status.py" "$PLAN" "$FILTER" || true
        exit 130
    elif [ "$STATUS" -eq 2 ]; then
        echo "stopped: the test setup is not ready (see the message above); fix it and run the same command again"
        exit 2
    elif [ "$STATUS" -eq 0 ]; then
        echo "$NAME finished $(date '+%Y-%m-%d %H:%M')" >> "$DONE"
    else
        echo "$NAME finished with failed games $(date '+%Y-%m-%d %H:%M'), see results/$NAME/failures.jsonl; the next run plays them again" >> "$DONE"
    fi
done
echo "plan done: $DONE"
python3 "$HERE/plan_status.py" "$PLAN" "$FILTER" || true
python3 "$HERE/plan_report.py" "$PLAN" "$FILTER" || true

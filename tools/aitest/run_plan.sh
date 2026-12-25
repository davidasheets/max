#!/bin/bash
# Runs every spec of a test plan folder in name order, then writes each report. The games of all specs are one pool: the
# first games of the next spec start while the last ones of the spec before still run. Specs with "roundtrip" are played
# one by one after the pool.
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
REPO=$(cd "$HERE/../.." && pwd)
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

# after a run: 130 = stopped (Ctrl+C), 2 = the setup is not ready, 1 = some games failed
check_status() {
    if [ "$1" -eq 130 ]; then
        echo "stopped; run the same command again to go on where it stopped"
        echo "counting the results of the plan (a few seconds; Ctrl+C skips it)..."
        python3 "$HERE/plan_status.py" "$PLAN" "$FILTER" || true
        exit 130
    elif [ "$1" -eq 2 ]; then
        echo "stopped: the test setup is not ready (see the message above); fix it and run the same command again"
        exit 2
    fi
}

EXPERIMENTS=()
ROUNDTRIPS=()
for SPEC in $(ls "$PLAN"/*.json | sort); do
    NAME=$(basename "$SPEC" .json)
    if [ -n "$FILTER" ] && [[ "$NAME" != *"$FILTER"* ]]; then
        continue
    fi
    if python3 -c 'import json,sys; sys.exit(0 if "roundtrip" in json.load(open(sys.argv[1])) else 1)' "$SPEC"; then
        ROUNDTRIPS+=("$SPEC")
    else
        EXPERIMENT="$HERE/experiments/$NAME.json"
        python3 "$HERE/make_experiment.py" "$SPEC" --out "$EXPERIMENT"
        EXPERIMENTS+=("$EXPERIMENT")
    fi
done

if [ ${#EXPERIMENTS[@]} -gt 0 ]; then
    echo "=== $(basename "$PLAN"): ${#EXPERIMENTS[@]} experiments ($(date '+%Y-%m-%d %H:%M')) ==="
    EXTRA=("${EXPERIMENTS[@]:1}" --done-file "$DONE" --name "$(basename "$PLAN")")
    if [ -n "$TIMEOUT" ] && [ "$TIMEOUT" != "0" ]; then
        EXTRA+=(--timeout "$TIMEOUT")
    fi
    STATUS=0
    AITEST_RATE_FILE="$RATE_FILE" "$HERE/run_local.sh" "${EXPERIMENTS[0]}" "$JOBS" "${EXTRA[@]}" || STATUS=$?
    check_status "$STATUS"
    for EXPERIMENT in "${EXPERIMENTS[@]}"; do
        "$HERE/aitest.sh" report "$(basename "$EXPERIMENT" .json)" || true
    done
fi

for SPEC in "${ROUNDTRIPS[@]}"; do
    NAME=$(basename "$SPEC" .json)
    echo "=== $NAME ($(date '+%Y-%m-%d %H:%M')) ==="
    # save and load round trips: build, then roundtrip_plan.py plays the pairs
    STATUS=0
    AITEST_BUILD_ONLY=1 "$HERE/run_local.sh" "$SPEC" || STATUS=$?
    if [ "$STATUS" -eq 0 ]; then
        if [ -z "${AITEST_RUN_ROOT:-}" ] && [[ "$REPO" == /mnt/* ]]; then
            source "$HERE/run_root.sh"
        fi
        python3 "$HERE/roundtrip_plan.py" "$SPEC" "$JOBS" || STATUS=$?
    fi
    check_status "$STATUS"
    if [ "$STATUS" -eq 0 ]; then
        echo "$NAME finished $(date '+%Y-%m-%d %H:%M')" >> "$DONE"
    else
        echo "$NAME finished with failed games $(date '+%Y-%m-%d %H:%M'), see results/$NAME; the next run plays them again" >> "$DONE"
    fi
done
echo "plan done: $DONE"
python3 "$HERE/plan_status.py" "$PLAN" "$FILTER" || true
python3 "$HERE/plan_report.py" "$PLAN" "$FILTER" || true

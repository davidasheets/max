#!/bin/bash
# One command for the AI test games, see tools/aitest/README.md.
#
#   tools/aitest/aitest.sh run SPEC.json [JOBS] [TIMEOUT]
#                                                 make the experiment from the spec and play its games (TIMEOUT: seconds a
#                                                 game may take, for every game; default as the spec says)
#   tools/aitest/aitest.sh report NAME            summarise the results of an experiment (tools/aitest/results/NAME)
#   tools/aitest/aitest.sh make SPEC.json         only write the experiment file (tools/aitest/experiments/NAME.json)
#   tools/aitest/aitest.sh game SPEC.json GAME_ID play one game of the experiment again (also when it has finished) and
#                                                 show how long its turns took, e.g. to check that it no longer stalls
#
# JOBS: games at once, default the number of cores less two. A run that is interrupted can be started again; games that
# have their final record are skipped.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
COMMAND=${1:?"usage: aitest.sh run SPEC.json [JOBS] | report NAME | make SPEC.json | game SPEC.json GAME_ID"}
shift

spec_name() { python3 -c 'import json,os,sys; s=json.load(open(sys.argv[1])); print(s.get("name") or os.path.splitext(os.path.basename(sys.argv[1]))[0])' "$1"; }

case "$COMMAND" in
    make)
        python3 "$HERE/make_experiment.py" "${1:?spec file}"
        ;;
    run)
        SPEC=${1:?spec file}
        NAME=$(spec_name "$SPEC")
        python3 "$HERE/make_experiment.py" "$SPEC"
        STATUS=0
        EXTRA=()
        if [ -n "$3" ] && [ "$3" != "0" ]; then
            EXTRA=(--timeout "$3")
        fi
        "$HERE/run_local.sh" "$HERE/experiments/$NAME.json" "$2" "${EXTRA[@]}" || STATUS=$?
        # stopped (Ctrl+C): no report, the next run goes on; failed games: the report of the others, exit 1
        if [ "$STATUS" -eq 130 ] || [ "$STATUS" -eq 2 ]; then
            exit "$STATUS"
        fi
        "$0" report "$NAME" || true
        exit "$STATUS"
        ;;
    game)
        SPEC=${1:?spec file}
        GAME=${2:?game id, e.g. p1_a_noise_green_3_s108_r0}
        NAME=$(spec_name "$SPEC")
        python3 "$HERE/make_experiment.py" "$SPEC"
        STATUS=0
        "$HERE/run_local.sh" "$HERE/experiments/$NAME.json" 1 --only "$GAME" --force || STATUS=$?
        python3 - "$HERE/results/$NAME/$GAME.jsonl" "$HERE/results/$NAME/crashes/$GAME.partial.jsonl" <<'PY'
import json, os, sys
rows = []
# a game that did not finish leaves its partial metrics in crashes/, not as a result
path = sys.argv[1] if os.path.exists(sys.argv[1]) else sys.argv[2]
try:
    for line in open(path):
        try:
            rows.append(json.loads(line))
        except ValueError:
            pass
except OSError:
    sys.exit("no metrics written")
turns = [r for r in rows if r.get("team") == 0 and "turn_ms" in r]
final = any(r.get("final") for r in rows)
if turns:
    slow = sorted(turns, key=lambda r: -r["turn_ms"])[:5]
    print("%s (AI version %s): %s at turn %d after %.0f s; slowest turns: %s" % (
        path.rsplit("/", 1)[-1].split(".")[0], turns[-1].get("ai_version", "none"),
        "finished" if final else "NOT finished", turns[-1]["turn"],
        turns[-1].get("wall_ms", 0) / 1000.0,
        ", ".join("turn %d %.1f s" % (r["turn"], r["turn_ms"] / 1000.0) for r in slow)))
PY
        exit "$STATUS"
        ;;
    report)
        NAME=${1:?experiment name}
        DIR="$HERE/results/$NAME"
        python3 "$HERE/aggregate.py" "$DIR" --csv "$DIR/report.csv" --md "$DIR/report.md" --group label > /dev/null
        echo "report: $DIR/report.md (and report.csv)"
        ;;
    *)
        echo "unknown command $COMMAND" >&2
        exit 2
        ;;
esac

#!/bin/bash
# One command for the AI test games, see tools/aitest/README.md.
#
#   tools/aitest/aitest.sh run SPEC.json [JOBS]   make the experiment from the spec and play its games
#   tools/aitest/aitest.sh report NAME            summarise the results of an experiment (tools/aitest/results/NAME)
#   tools/aitest/aitest.sh make SPEC.json         only write the experiment file (tools/aitest/experiments/NAME.json)
#
# JOBS: games at once, default the number of cores less two. A run that is interrupted can be started again; games that
# have their final record are skipped.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
COMMAND=${1:?"usage: aitest.sh run SPEC.json [JOBS] | report NAME | make SPEC.json"}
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
        "$HERE/run_local.sh" "$HERE/experiments/$NAME.json" "$2" || STATUS=$?
        # stopped (Ctrl+C): no report, the next run goes on; failed games: the report of the others, exit 1
        if [ "$STATUS" -eq 130 ] || [ "$STATUS" -eq 2 ]; then
            exit "$STATUS"
        fi
        "$0" report "$NAME" || true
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

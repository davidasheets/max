#!/bin/bash
# A new run of the random AI search (plan 7) in its own results folder, so earlier runs are kept.
#
# usage (from WSL, in the repository):  tools/aitest/run_random_ai.sh [SHARE] [SEED] [JOBS] [GAMES]
#        (from Windows):                tools\aitest\run_random_ai.bat [SHARE] [SEED] [JOBS] [GAMES]
#
# SHARE: the chance, in percent, that a team changes each AI value from its default (default 30).
# SEED:  "new" or 0 (default) draws a new seed, so the run plays new random values and new maps; a number repeats or
#        continues that run (a stopped run goes on where it stopped when started again with the same SHARE and SEED).
# JOBS:  games at once (0 or empty: the number of cores less two).  GAMES: games in the run (default 1000).
#
# The run's spec is tools/aitest/specs/plan7/p7_a_random_ai.json with these settings, saved as
# tools/aitest/results/random_s<SHARE>_<SEED>.json; its results go to tools/aitest/results/random_s<SHARE>_<SEED>/ with
# its report random-ai-report.md (the share asked for, the share the teams really had, the candidates, every value).
# At the end tools/aitest/results/random-ai-all.md sums up every run together (random_ai.py --all writes it any time).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
SHARE=${1:-30}
SEED=${2:-new}
JOBS=${3:-0}
GAMES=${4:-1000}

if ! [[ "$SHARE" =~ ^[0-9]+$ ]] || [ "$SHARE" -lt 1 ] || [ "$SHARE" -gt 100 ]; then
    echo "SHARE is a percentage from 1 to 100, e.g. 30" >&2
    exit 2
fi
if [ "$SEED" = "new" ] || [ "$SEED" = "0" ]; then
    SEED=$(python3 -c 'import random; print(random.SystemRandom().randint(1, 999999))')
elif ! [[ "$SEED" =~ ^[0-9]+$ ]]; then
    echo "SEED is a number, or new" >&2
    exit 2
fi
[ "$JOBS" = "0" ] && JOBS=""

NAME="random_s${SHARE}_${SEED}"
SPEC="$HERE/results/$NAME.json"
mkdir -p "$HERE/results"
python3 - "$HERE/specs/plan7/p7_a_random_ai.json" "$SPEC" "$NAME" "$SHARE" "$SEED" "$GAMES" <<'PY'
import json, sys
base, out, name, share, seed, games = sys.argv[1:]
spec = json.load(open(base))
spec["name"] = name
spec["random_ai"].update(share=int(share) / 100.0, seed=int(seed), games=int(games))
json.dump(spec, open(out, "w"), indent=2)
PY
echo "random AI run $NAME: share $SHARE%, seed $SEED, $GAMES games (same SHARE and SEED again to continue it)"

cd "$REPO"
STATUS=0
"$HERE/aitest.sh" run "$SPEC" "$JOBS" || STATUS=$?
if [ "$STATUS" -eq 130 ] || [ "$STATUS" -eq 2 ]; then
    echo "stopped; run_random_ai.sh $SHARE $SEED goes on where it stopped"
    exit "$STATUS"
fi
python3 "$HERE/random_ai.py" "$HERE/results/$NAME"
python3 "$HERE/random_ai.py" --all
exit "$STATUS"

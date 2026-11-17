#!/bin/bash
# Runs an aitest experiment on David's PC (WSL), many games at once.
#
# usage (from WSL, in the repository):  tools/aitest/run_local.sh EXPERIMENT.json [JOBS]
#        (from Windows):                tools\aitest\run_local.bat EXPERIMENT.json [JOBS]
#
# The release build is made when it is missing (build/linux-x64-release; delete max-port there to rebuild). JOBS defaults to the number of cores less two. The games use
# localtest/run (original game files in data/, the assets in max-port/), or AITEST_RUN_ROOT if set. The results go to
# tools/aitest/results/<experiment name>/ as with run.py, where the coordinating session reads them.
set -e
REPO=$(cd "$(dirname "$0")/../.." && pwd)
EXPERIMENT=${1:?experiment file}
JOBS=${2:-$(( $(nproc) > 3 ? $(nproc) - 2 : 1 ))}
BUILD="$REPO/build/linux-x64-release"
export AITEST_RUN_ROOT=${AITEST_RUN_ROOT:-$REPO/localtest/run}

if [ ! -x "$BUILD/max-port" ]; then
    cd "$REPO"
    [ -d "$BUILD" ] || cmake --preset linux-x64-release
    cmake --build "$BUILD" --target max-port -j "$(nproc)"
fi

cd "$REPO"
echo "aitest: $EXPERIMENT with $JOBS games at once, run root $AITEST_RUN_ROOT"
# the timeout of a game is 3 x turns x AITEST_SEC_PER_TURN seconds (default 3: big and long games have slow turns)
python3 tools/aitest/run.py "$EXPERIMENT" --binary "$BUILD/max-port" --jobs "$JOBS" --sec-per-turn "${AITEST_SEC_PER_TURN:-3}"

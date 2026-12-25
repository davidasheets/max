#!/bin/bash
# Runs an aitest experiment on David's PC (WSL), many games at once.
#
# usage (from WSL, in the repository):  tools/aitest/run_local.sh EXPERIMENT.json [JOBS]
#        (from Windows):                tools\aitest\run_local.bat EXPERIMENT.json [JOBS]
#
# The release build (build/linux-x64-release, with link time optimisation) is configured when needed and built on EVERY
# run (a build with nothing to do takes a moment), so a new version is picked up without deleting anything. JOBS
# defaults to the number of cores less two. The games use localtest/run (original game files in data/, the assets in
# max-port/), or AITEST_RUN_ROOT if set. In a repository on a Windows drive they read a copy of localtest/run on the
# Linux disk (~/.cache/max-aitest-run, brought up to date by every run): a game starts in 1 s instead of 4 to 5 s. The results go to tools/aitest/results/<experiment name>/ as with run.py,
# where the coordinating session reads them; results of an older AI version are played again by themselves.
set -e
REPO=$(cd "$(dirname "$0")/../.." && pwd)
EXPERIMENT=${1:?experiment file}
JOBS=${2:-$(( $(nproc) > 3 ? $(nproc) - 2 : 1 ))}
# further arguments go to run.py (e.g. --only GAME_ID --force, or more experiments of the same plan)
EXTRA=("${@:3}")
BUILD="$REPO/build/linux-x64-release"
# what the games need is checked and kept up to date in SOURCE_ROOT
SOURCE_ROOT=${AITEST_RUN_ROOT:-$REPO/localtest/run}

cd "$REPO"
if ! bash tools/linux-build.sh release --target max-port; then
    echo "aitest: building the game failed (see the messages above)" >&2
    exit 2
fi

# the games read the assets of this version (language, help, PATCHES.RES) from the run root: keep them current. Since
# the klei1984/max merge (item 231) the build makes them from src/assets (game_data target); assets/ is the place of
# the older versions.
mkdir -p "$SOURCE_ROOT/max-port"
for FILE in language.json help.json maxint.json PATCHES.RES; do
    SOURCE=""
    if [ -f "$BUILD/$FILE" ]; then
        SOURCE="$BUILD/$FILE"
    elif [ -f "assets/$FILE" ]; then
        SOURCE="assets/$FILE"
    fi
    if [ -z "$SOURCE" ]; then
        echo "aitest: $FILE is neither in $BUILD nor in assets/" >&2
        exit 2
    fi
    if ! cmp -s "$SOURCE" "$SOURCE_ROOT/max-port/$FILE"; then
        cp "$SOURCE" "$SOURCE_ROOT/max-port/$FILE"
    fi
done

# the original game files the games need: MAX.RES, COLOR.PAL and the 24 planets (SNOW_1.WRL ... DESERT_6.WRL)
MISSING=""
for FILE in MAX.RES COLOR.PAL; do
    [ -f "$SOURCE_ROOT/data/$FILE" ] || MISSING="$MISSING $FILE"
done
for KIND in SNOW CRATER GREEN DESERT; do
    for N in 1 2 3 4 5 6; do
        [ -f "$SOURCE_ROOT/data/${KIND}_$N.WRL" ] || MISSING="$MISSING ${KIND}_$N.WRL"
    done
done
if [ -n "$MISSING" ]; then
    echo "aitest: missing in $SOURCE_ROOT/data:$MISSING" >&2
    echo "aitest: copy them from the original game folder (e.g. D:\\Games\\GoG\\MAX)" >&2
    exit 2
fi

if [ -z "${AITEST_RUN_ROOT:-}" ] && [[ "$REPO" == /mnt/* ]]; then
    source "$REPO/tools/aitest/run_root.sh"
fi
export AITEST_RUN_ROOT=${AITEST_RUN_ROOT:-$SOURCE_ROOT}

# AITEST_BUILD_ONLY=1: only build and check (roundtrip_plan.py plays the games itself)
if [ -n "${AITEST_BUILD_ONLY:-}" ]; then
    exit 0
fi

echo "aitest: $EXPERIMENT with $JOBS games at once, run root $AITEST_RUN_ROOT"
# the timeout of a game is 3 x turns x AITEST_SEC_PER_TURN x teams / 4 seconds (default 1: 450 s for 4 teams and 900 s
# for 8 teams of 150 turns)
python3 tools/aitest/run.py "$EXPERIMENT" --binary "$BUILD/max-port" --jobs "$JOBS" --sec-per-turn "${AITEST_SEC_PER_TURN:-1}" "${EXTRA[@]}"

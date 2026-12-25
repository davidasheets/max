# Sourced by run_local.sh and run_evolve.sh (REPO is set): copies localtest/run to the Linux disk and points
# AITEST_RUN_ROOT to the copy. Only files that changed are copied, and files that are gone from localtest/run go from the
# copy too. Without rsync, or when copying fails, the games read localtest/run itself.
LINUX_ROOT="$HOME/.cache/max-aitest-run"
mkdir -p "$LINUX_ROOT"
# --inplace is not used: a run that still reads an old file keeps it
if command -v rsync > /dev/null && rsync -a --delete "$REPO/localtest/run/" "$LINUX_ROOT/"; then
    export AITEST_RUN_ROOT="$LINUX_ROOT"
else
    echo "aitest: no copy of localtest/run on the Linux disk (rsync missing or failed), the games start more slowly" >&2
fi

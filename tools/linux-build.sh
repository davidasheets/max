#!/bin/bash
# Configures (when needed) and builds the game for Linux, in WSL with the build folder on the Linux disk.
#
# usage (from WSL, in the repository):  tools/linux-build.sh [debug|relwithdebinfo|release] [cmake --build arguments]
#
# In a repository on a Windows drive (/mnt/...) build/linux-x64-TYPE is a link to ~/build/max-TYPE, made here when it is
# missing. The build is configured with the real path of the folder, not with the link: reaching the files through a link
# on the Windows drive makes a full build take more than twice as long. "cmake --preset linux-x64-TYPE" by hand sets the
# path of the link again, the next run of this script puts that right.
set -e
REPO=$(cd "$(dirname "$0")/.." && pwd)
TYPE=${1:-debug}
shift || true
case "$TYPE" in
    debug | relwithdebinfo | release) ;;
    *)
        echo "usage: tools/linux-build.sh [debug|relwithdebinfo|release] [cmake --build arguments]" >&2
        exit 2
        ;;
esac
LINK="$REPO/build/linux-x64-$TYPE"

cd "$REPO"
if [[ "$REPO" == /mnt/* ]] && [ ! -e "$LINK" ]; then
    mkdir -p "$REPO/build" "$HOME/build/max-$TYPE"
    # a link whose folder was deleted works again with the folder made above
    [ -L "$LINK" ] || ln -s "$HOME/build/max-$TYPE" "$LINK"
fi
BUILD=$(readlink -m "$LINK")

OPTIONS=()
if [ "$TYPE" = "release" ]; then
    # the AI test games use this build
    OPTIONS=(-DMAX_ENABLE_LTO=ON)
fi

# configure when there are no build files yet (a failed download of the libraries leaves none), when the folder was
# configured with another path, or without link time optimisation
if [ ! -f "$BUILD/build.ninja" ] || ! grep -qxF "CMAKE_CACHEFILE_DIR:INTERNAL=$BUILD" "$BUILD/CMakeCache.txt" ||
    { [ "$TYPE" = "release" ] && ! grep -q "^MAX_ENABLE_LTO:BOOL=ON" "$BUILD/CMakeCache.txt"; }; then
    if ! cmake --preset "linux-x64-$TYPE" -B "$BUILD" "${OPTIONS[@]}"; then
        echo "linux-build: configuring $BUILD failed (see the messages above; a failed download from GitHub is the" >&2
        echo "linux-build: usual cause, run the same command again)" >&2
        exit 2
    fi
fi

cmake --build "$BUILD" -j "$(nproc)" "$@"

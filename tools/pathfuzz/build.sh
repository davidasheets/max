#!/bin/sh
# Builds the path searcher fuzz test: the searcher is copied next to the stub headers of this folder, so that its
# #include "accessmap.hpp" finds the stub and not the game's.
# usage: tools/pathfuzz/build.sh [output]   (default /tmp/pathfuzz), then run it with an optional seed
set -e
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../../src"
work=$(mktemp -d)
cp "$here/accessmap.hpp" "$here/fuzz.cpp" "$src/searcher.hpp" "$src/searcher.cpp" "$src/path.hpp" "$src/point.hpp" "$work/"
cp -r "$here/SDL3" "$work/"
g++ -std=c++20 -O2 -I"$work" "$work/fuzz.cpp" "$work/searcher.cpp" -o "${1:-/tmp/pathfuzz}"
rm -rf "$work"

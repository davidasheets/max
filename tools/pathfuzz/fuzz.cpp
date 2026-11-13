/* Fuzz test of the path searcher (src/searcher.cpp) on random cost maps, without the game: the stub accessmap.hpp
 * and SDL3/SDL.h in this folder take the place of the game's (SDL_Log counts the "loops, no path" messages).
 *
 * build: tools/pathfuzz/build.sh [output]
 * run:   /tmp/pathfuzz [seed]   -> "ok 200000 runs", or the first search whose path looped
 */
#include "searcher.hpp"
#include <random>
#include <atomic>
#include <cstdio>
std::atomic<int> g_loops{0};
int main(int argc, char** argv) {
    std::mt19937 rng(argc > 1 ? atoi(argv[1]) : 1);
    int runs = 0;
    for (int it = 0; it < 200000; ++it) {
        Point size(8 + rng() % 40, 8 + rng() % 40);
        AccessMap map(size);
        int kind = rng() % 4;
        for (int x = 0; x < size.x; ++x) for (int y = 0; y < size.y; ++y) {
            int r = rng() % 10;
            map(x, y) = kind == 0 ? (r < 2 ? 0 : 1 + rng() % 4) : kind == 1 ? (r < 4 ? 0 : 1 + rng()%31) : kind == 2 ? 1 + rng()%2 : (r<1?0:1+ (rng()%3)*3);
        }
        Point s(rng() % size.x, rng() % size.y), d(rng() % size.x, rng() % size.y);
        if (rng()%3==0) map(d.x,d.y)=0;
        if (rng()%5==0) map(s.x,s.y)=0;
        PathSearchContext ctx(map, s, d, rng()%4==0, (rng()%2) ? 1000 : 1 + rng()%60);
        auto r = ctx.RunSearch();
        ++runs;
        if (g_loops) { printf("LOOP at it %d size %d,%d s %d,%d d %d,%d kind %d\n", it, size.x,size.y,s.x,s.y,d.x,d.y,kind); return 1; }
    }
    printf("ok %d runs\n", runs);
}

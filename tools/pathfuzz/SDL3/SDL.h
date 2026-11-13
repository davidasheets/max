#include <cstdio>
#include <atomic>
extern std::atomic<int> g_loops;
#define SDL_Log(...) (g_loops++, printf(__VA_ARGS__), printf("\n"))

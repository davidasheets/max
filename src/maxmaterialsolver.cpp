/* Copyright (c) 2026 M.A.X. Port Team
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

#include "maxmaterial.hpp"

namespace {

/* what one mine mines a turn in all */
constexpr int32_t MaxMaterial_MineCapacity{16};

struct Edge {
    int32_t to;
    int32_t capacity;
    int64_t cost;
};

/* A small min cost flow by successive shortest paths (Bellman-Ford, the costs are negative). It stops as soon as no
 * path lowers the cost, so with costs fuel << material << gold < 0 the flow is the lexicographic optimum.
 */
class FlowNetwork {
    std::vector<Edge> edges;
    std::vector<std::vector<int32_t>> adjacency;

public:
    explicit FlowNetwork(int32_t node_count) : adjacency(node_count) {}

    int32_t AddEdge(int32_t from, int32_t to, int32_t capacity, int64_t cost) {
        adjacency[from].push_back(static_cast<int32_t>(edges.size()));
        edges.push_back({to, capacity, cost});
        adjacency[to].push_back(static_cast<int32_t>(edges.size()));
        edges.push_back({from, 0, -cost});

        return static_cast<int32_t>(edges.size()) - 2;
    }

    int32_t GetFlow(int32_t edge) const { return edges[edge ^ 1].capacity; }

    void Run(int32_t source, int32_t sink) {
        const int32_t node_count = static_cast<int32_t>(adjacency.size());
        constexpr int64_t infinity = std::numeric_limits<int64_t>::max() / 4;

        for (;;) {
            std::vector<int64_t> distance(node_count, infinity);
            std::vector<int32_t> via(node_count, -1);

            distance[source] = 0;

            for (int32_t pass = 0; pass < node_count; ++pass) {
                bool changed = false;

                for (int32_t node = 0; node < node_count; ++node) {
                    if (distance[node] == infinity) {
                        continue;
                    }

                    for (const int32_t edge : adjacency[node]) {
                        const Edge& e = edges[edge];

                        if (e.capacity > 0 && distance[node] + e.cost < distance[e.to]) {
                            distance[e.to] = distance[node] + e.cost;
                            via[e.to] = edge;
                            changed = true;
                        }
                    }
                }

                if (!changed) {
                    break;
                }
            }

            /* no path, or one that would make the allocation worse */
            if (distance[sink] >= 0) {
                break;
            }

            int32_t amount = std::numeric_limits<int32_t>::max();

            for (int32_t node = sink; node != source; node = edges[via[node] ^ 1].to) {
                amount = std::min(amount, edges[via[node]].capacity);
            }

            for (int32_t node = sink; node != source; node = edges[via[node] ^ 1].to) {
                edges[via[node]].capacity -= amount;
                edges[via[node] ^ 1].capacity += amount;
            }
        }
    }
};

}  // namespace

void MaxMaterial_Solve(std::vector<MaxMaterialMine>& mines, int32_t fuel_needed) {
    const int32_t mine_count = static_cast<int32_t>(mines.size());
    const int32_t source = 0;
    const int32_t fuel_node = 1;
    const int32_t raw_node = 2;
    const int32_t gold_node = 3;
    const int32_t first_mine = 4;
    const int32_t sink = first_mine + mine_count;

    /* A unit of the needed fuel is worth more than any amount of material, a unit of material more than any amount of
     * gold, a unit of gold more than any amount of fuel beyond the need, which fills what capacity is left.
     */
    const int64_t total = static_cast<int64_t>(mine_count) * MaxMaterial_MineCapacity + 1;
    const int64_t extra_fuel_value = 1;
    const int64_t gold_value = total * extra_fuel_value;
    const int64_t raw_value = total * gold_value;
    const int64_t fuel_value = total * raw_value;

    FlowNetwork network(sink + 1);
    std::vector<std::array<int32_t, 3>> mine_edges(mine_count);

    network.AddEdge(source, fuel_node, std::max(fuel_needed, 0), -fuel_value);
    network.AddEdge(source, fuel_node, mine_count * MaxMaterial_MineCapacity, -extra_fuel_value);
    network.AddEdge(source, raw_node, mine_count * MaxMaterial_MineCapacity, -raw_value);
    network.AddEdge(source, gold_node, mine_count * MaxMaterial_MineCapacity, -gold_value);

    for (int32_t i = 0; i < mine_count; ++i) {
        const MaxMaterialMine& mine = mines[i];

        mine_edges[i][0] = network.AddEdge(fuel_node, first_mine + i, std::max(mine.fuel_max, 0), 0);
        mine_edges[i][1] = network.AddEdge(raw_node, first_mine + i, std::max(mine.raw_max, 0), 0);
        mine_edges[i][2] = network.AddEdge(gold_node, first_mine + i, std::max(mine.gold_max, 0), 0);
        network.AddEdge(first_mine + i, sink, MaxMaterial_MineCapacity, 0);
    }

    network.Run(source, sink);

    for (int32_t i = 0; i < mine_count; ++i) {
        mines[i].fuel = network.GetFlow(mine_edges[i][0]);
        mines[i].raw = network.GetFlow(mine_edges[i][1]);
        mines[i].gold = network.GetFlow(mine_edges[i][2]);
    }
}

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

#ifndef TASKTOWERCHAIN_HPP
#define TASKTOWERCHAIN_HPP

#include <array>
#include <vector>

#include "taskmanagebuildings.hpp"
#include "towerchain.hpp"

/* The push of the Creeper (docs/plans/ai-range.md): a chain of tower blocks from the base toward the nearest enemy mine.
 * Each new missile turret stands just inside the cover of an older one, gets its radar next to it and is connected to
 * the base, so that it can be upgraded. No tower starts where the ground around it is out of view.
 *
 * What stands is worked out from the units every turn, only the orders of the running turns are kept, and those are
 * planned again after a game is loaded.
 */

enum TowerChainMode : int32_t {
    TOWERCHAIN_MODE_OFF,
    /* a missile turret and a radar per block */
    TOWERCHAIN_MODE_PAIR,
    /* also a gun turret, and an anti-air turret once enemy aircraft are known */
    TOWERCHAIN_MODE_BLOCK,
};

/* what kept the chain from its next step in a turn */
enum TowerChainStatus : int32_t {
    /* no turret to start from, no enemy known, or none that can be reached over land */
    TOWERCHAIN_STATUS_NO_TARGET,
    /* a missile turret is on its way */
    TOWERCHAIN_STATUS_BUILDING,
    /* the last missile turret is not connected yet */
    TOWERCHAIN_STATUS_LINKING,
    /* a block still gets its other towers */
    TOWERCHAIN_STATUS_FILLING,
    /* too little material for a step */
    TOWERCHAIN_STATUS_NO_MATERIAL,
    /* nowhere to go: known enemies cover the ground ahead, or it cannot be built on */
    TOWERCHAIN_STATUS_NO_SITE,
    TOWERCHAIN_STATUS_NO_VIEW,
    TOWERCHAIN_STATUS_NO_ROUTE,
    TOWERCHAIN_STATUS_STEP,
    TOWERCHAIN_STATUS_COUNT
};

struct TowerChainStats {
    /* the turns by status, a step counts in TOWERCHAIN_STATUS_STEP */
    std::array<int32_t, TOWERCHAIN_STATUS_COUNT> turns{};
    /* the missile turrets of the chain that stand, and those of them without a connection to a store */
    int32_t turrets{0};
    int32_t cut_off{0};
    /* the way over land in squares from the foremost turret of the chain to its target, -1 for none */
    int32_t distance{-1};
    int32_t towers_built{0};
    int32_t connectors_built{0};
    /* towers and connectors given up after their building began, with or without their builder */
    int32_t lost{0};
    /* orders taken back as their site stayed in danger or out of view, and engineers that had to wait at the site */
    int32_t taken_back{0};
    int32_t scouts_sent{0};
    /* towers whose surroundings were out of view when their building began, has to stay 0 */
    int32_t blind_starts{0};
    /* steps begun while a missile turret was cut off, only allowed when no line can reach that one */
    int32_t steps_cut_off{0};
    /* the steps whose missile turret was finished, and the turns they took from the order on */
    int32_t steps_done{0};
    int32_t step_turns{0};
    /* the blocks that were finished, and the turns from the start of their first tower to the end of the last one */
    int32_t blocks{0};
    int32_t block_turns{0};
    /* engineers destroyed on their way to a tower of the chain or at work on it */
    int32_t crew_lost{0};
};

class TaskTowerChain : public Task {
    struct Order {
        /* none once the task has ended */
        SmartPointer<TaskCreateBuilding> task;
        ResourceID unit_type;
        Point site;
        Point block;
        int32_t planned_turn;
        bool was_building;
        /* the turns in a row the site was in danger or out of view */
        int32_t unclear_turns;
    };

    /* a block on its way, for the counts: a start_turn of 0 for one no tower of which has begun */
    struct Block {
        Point site;
        int32_t planned_turn;
        int32_t start_turn;
        bool has_turret;
    };

    struct Avoided {
        Point site;
        int32_t until;
    };

    struct Part {
        ResourceID unit_type;
        Point site;
    };

    SmartPointer<TaskManageBuildings> manager;
    std::vector<Order> orders;
    std::vector<Block> blocks;
    std::vector<Avoided> avoided;
    SmartPointer<UnitInfo> scout;
    int32_t scout_turn;
    /* where the chain goes, none for x < 0, and the turns in a row without a site toward it */
    Point target;
    int32_t stopped_turns;
    /* the radius that had to be in view last turn, see GetRules() */
    int32_t last_sight_radius;
    /* targets the chain found no way to, left alone for some turns */
    std::vector<Avoided> avoided_targets;

    [[nodiscard]] TowerChainGrid CreateGrid();
    [[nodiscard]] TowerChainRules GetRules();
    [[nodiscard]] bool FindTarget(const TowerChainGrid& grid, const std::vector<TowerChainCover>& covers);
    void ReviewOrders(const TowerChainGrid& grid, const TowerChainRules& rules);
    [[nodiscard]] Point FindBlock(const TowerChainGrid& grid, Point turret, std::vector<Part>& missing);
    [[nodiscard]] bool HasTower(ResourceID unit_type, Point block) const;
    void ReviewBlocks();
    [[nodiscard]] int32_t GetOrderLimit() const;
    [[nodiscard]] int32_t GetFreeOrders() const;
    void AddNeighbor(const TowerChainGrid& grid, ResourceID unit_type, Point turret, Point block);
    void AddOrder(ResourceID unit_type, Point site, Point block);
    void AddConnectors(const std::vector<Point>& route, Point block);
    [[nodiscard]] bool HasOrder(ResourceID unit_type) const;
    void AddNeighbors(const TowerChainGrid& grid, Point turret, Point block);
    [[nodiscard]] int32_t GetStepPrice(int32_t connectors) const;
    void SendScout(Point site);
    void ReleaseScout();
    void Plan();

    static void MoveFinishedCallback(Task* task, UnitInfo* unit, char result);

public:
    explicit TaskTowerChain(TaskManageBuildings* manager);
    ~TaskTowerChain();

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    bool IsNeeded();
    void BeginTurn();
    void ChildComplete(Task* task);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

/* the towers of a block the team builds, TOWERCHAIN_MODE_OFF for every strategy but the Creeper */
[[nodiscard]] int32_t TaskTowerChain_GetMode(uint16_t team);

/* The engineers that build a block together, each with a tower of its own: 0 when every tower waits for the next free
 * engineer instead.
 */
[[nodiscard]] int32_t TaskTowerChain_GetCrewSize(uint16_t team);

/* the speed at which \p builder builds a tower of the chain, 0 for the usual rules (and for all other work) */
[[nodiscard]] int32_t TaskTowerChain_GetBuildRate(const UnitInfo& builder);

/* The material \p builder takes along: what a tower of the chain costs at the speed of the crew, and \p demand, the
 * price at x1, for all other work, when material is short or when the next store is a long way off.
 */
[[nodiscard]] int32_t TaskTowerChain_GetLoad(UnitInfo& builder, ResourceID unit_type, int32_t demand);

/* an engineer that is destroyed, for the counts */
void TaskTowerChain_CountBuilderLoss(const UnitInfo& builder);

/* The chain looks after this tower and its surroundings, not the defense of the base: one it ordered, or (these are not
 * known after a game was loaded) one far from every building.
 */
[[nodiscard]] bool TaskTowerChain_IsChainTower(const UnitInfo& unit);

/* The builder of a chain tower has arrived at \p site: the ground around it is in view and no known enemy reaches it. */
[[nodiscard]] bool TaskTowerChain_IsSiteClear(uint16_t team, Point site);

/* the material the next step needs, which extra factories leave alone; 0 when the chain has no use for it now */
[[nodiscard]] int32_t TaskTowerChain_GetReservedRaw(uint16_t team);

[[nodiscard]] const TowerChainStats& TaskTowerChain_GetStats(uint16_t team);

/* forgets what the teams saw and the counts, for a new or loaded game */
void TaskTowerChain_Clear();

#endif /* TASKTOWERCHAIN_HPP */

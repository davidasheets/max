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

#include "tasktowerchain.hpp"

#include <algorithm>
#include <map>

#include "access.hpp"
#include "ai.hpp"
#include "aicommander.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "aienemymodel.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "autoplay.hpp"
#include "builder.hpp"
#include "buildmenu.hpp"
#include "cargo.hpp"
#include "complex.hpp"
#include "game_manager.hpp"
#include "heatmap.hpp"
#include "pointsrace.hpp"
#include "resource_manager.hpp"
#include "task_manager.hpp"
#include "taskcreatebuilding.hpp"
#include "taskmove.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

/* ground counts as in view for this many turns */
static constexpr int32_t TaskTowerChain_SeenTurns{10};
/* stricter when the engineer begins to build, as the view must not run out right after */
static constexpr int32_t TaskTowerChain_SeenTurnsAtStart{8};
/* a tower farther than this from every building belongs to the chain */
static constexpr int32_t TaskTowerChain_BaseDistance{8};
/* connectors ordered at a time, so that a line does not take all engineers */
static constexpr int32_t TaskTowerChain_ConnectorOrders{3};
/* an order that has not begun after this many turns is given up, and its site left alone for as many */
static constexpr int32_t TaskTowerChain_OrderTurns{20};
/* material that stays for the base when a step begins */
static constexpr int32_t TaskTowerChain_Reserve{50};
/* a complex with this much room for material can supply upgrades (a mine and two stores) */
static constexpr int32_t TaskTowerChain_StoreSize{100};
/* the turns ahead whose spare mining pays a step, as for the factories of Builder (AiEconomy_GetSurplusTurns()) */
static constexpr int32_t TaskTowerChain_MaterialTurns{10};
static constexpr int32_t TaskTowerChain_ScoutTurns{8};
/* an order whose site is in danger or out of view this many turns in a row is taken back */
static constexpr int32_t TaskTowerChain_UnclearTurns{5};
/* the way round by a store, in squares, that an engineer of the crew takes for a load that lets it build faster */
static constexpr int32_t TaskTowerChain_Detour{20};
/* material that stays in the stores when an engineer loads more than the price at x1 */
static constexpr int32_t TaskTowerChain_LoadReserve{10};
/* the turns without a site after which the chain turns to another target */
static constexpr int32_t TaskTowerChain_StoppedTurns{10};
/* the engineers that build a block together and their fastest speed, see TaskTowerChain_GetCrewSize() */
static constexpr int32_t TaskTowerChain_CrewSize{4};
static constexpr int32_t TaskTowerChain_CrewSpeed{4};

namespace {

struct TeamState {
    int32_t width{0};
    /* the turn each square was last in view, 0 for never */
    std::vector<uint16_t> last_seen;
    int32_t reserved{0};
    /* the squares of the towers the chain ordered */
    std::vector<Point> sites;
    TowerChainStats stats;
    /* the shortest view radius an engineer began a tower with since the last turn */
    int32_t start_radius{INT32_MAX};
};

std::array<TeamState, PLAYER_TEAM_MAX> TaskTowerChain_Teams;

/* marks what the team sees now */
void TaskTowerChain_UpdateView(uint16_t team) {
    TeamState& state = TaskTowerChain_Teams[team];
    const int32_t width = ResourceManager_MapSize.x;
    const int32_t height = ResourceManager_MapSize.y;

    if (!UnitsManager_TeamInfo[team].heat_map) {
        return;
    }

    const HeatMap& heat_map = *UnitsManager_TeamInfo[team].heat_map;
    const uint16_t turn = static_cast<uint16_t>(std::clamp(static_cast<int32_t>(GameManager_TurnCounter), 1, 65535));

    if (state.width != width || state.last_seen.size() != static_cast<size_t>(width) * height) {
        state.width = width;
        state.last_seen.assign(static_cast<size_t>(width) * height, 0);
    }

    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            if (heat_map.GetComplete(x, y) > 0) {
                state.last_seen[static_cast<size_t>(y) * width + x] = turn;
            }
        }
    }
}

/* what the team knows without its buildings: the view and the reach of known enemies */
void TaskTowerChain_MarkKnowledge(uint16_t team, TowerChainGrid& grid, int32_t seen_turns) {
    const TeamState& state = TaskTowerChain_Teams[team];
    int16_t** const damage_map =
        AiPlayer_Teams[team].GetDamagePotentialMap(ENGINEER, CAUTION_LEVEL_AVOID_ALL_DAMAGE);

    for (int32_t y = 0; y < grid.height; ++y) {
        for (int32_t x = 0; x < grid.width; ++x) {
            const size_t index = grid.GetIndex(x, y);

            if (index < state.last_seen.size() && state.last_seen[index] > 0 &&
                GameManager_TurnCounter - state.last_seen[index] < seen_turns) {
                grid.cells[index] |= TOWERCHAIN_SEEN;
            }

            if (damage_map && damage_map[x][y] > 0) {
                grid.cells[index] |= TOWERCHAIN_DANGER;
            }
        }
    }
}

[[nodiscard]] TowerChainRules TaskTowerChain_GetRules(uint16_t team) {
    TowerChainRules rules{};

    rules.sight_radius =
        UnitsManager_TeamInfo[team].team_units->GetBaseUnitValues(ANTIMSSL)->GetAttribute(ATTRIB_RANGE);
    rules.sight_percent = 80;
    rules.least_gain = 3 * TOWERCHAIN_STEP;

    for (const AiKnownTurret& turret : AiPlayer_Teams[team].GetEnemyModel().GetKnownTurrets()) {
        if (turret.hits_ground) {
            rules.sight_radius = std::max<int32_t>(rules.sight_radius, turret.range);
        }
    }

    return rules;
}

[[nodiscard]] bool TaskTowerChain_IsNearBuilding(uint16_t team, Point site) {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team && ((*it).flags & BUILDING)) {
            const int32_t dx = std::max((*it).grid_x - site.x, site.x - ((*it).grid_x + 1));
            const int32_t dy = std::max((*it).grid_y - site.y, site.y - ((*it).grid_y + 1));

            if (std::max(dx, dy) <= TaskTowerChain_BaseDistance) {
                return true;
            }
        }
    }

    return false;
}

[[nodiscard]] UnitInfo* TaskTowerChain_GetTower(uint16_t team, ResourceID unit_type, int32_t x, int32_t y) {
    UnitInfo* const unit = Access_GetTeamBuilding(team, x, y);

    return unit && unit->GetUnitType() == unit_type ? unit : nullptr;
}

[[nodiscard]] int32_t TaskTowerChain_GetPrice(uint16_t team, ResourceID unit_type) {
    return BuildMenu_GetTurnsToBuild(unit_type, team) * Cargo_GetRawConsumptionRate(ENGINEER, 1);
}

/* the order for a tower of the chain that \p builder works on, nullptr for all other work */
[[nodiscard]] TaskCreateBuilding* TaskTowerChain_GetTowerOrder(const UnitInfo& builder) {
    Task* const task = builder.GetTask();

    if (!task || task->GetType() != TaskType_TaskCreateBuilding || !task->GetParent() ||
        task->GetParent()->GetType() != TaskType_TaskTowerChain) {
        return nullptr;
    }

    TaskCreateBuilding* const order = dynamic_cast<TaskCreateBuilding*>(task);

    return order && order->GetUnitType() != CNCT_4W ? order : nullptr;
}

/* The squares \p builder drives more when it goes to \p site by the nearest building with \p raw in its stores. Every
 * connected tower of the chain is one.
 */
[[nodiscard]] int32_t TaskTowerChain_GetDetour(UnitInfo& builder, Point site, int32_t raw) {
    std::map<Complex*, bool> has_raw;
    int32_t shortest{INT32_MAX};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        Complex* const complex = (*it).team == builder.team && (*it).hits > 0 ? (*it).GetComplex() : nullptr;

        if (!complex) {
            continue;
        }

        const auto [entry, is_new] = has_raw.try_emplace(complex, false);

        if (is_new) {
            Cargo materials;
            Cargo capacity;

            complex->GetCargoInfo(materials, capacity);
            entry->second = materials.raw >= raw;
        }

        if (entry->second) {
            shortest = std::min(
                shortest, Access_GetApproximateDistance(&*it, &builder) +
                              Access_GetApproximateDistance((*it).grid_x - site.x, (*it).grid_y - site.y));
        }
    }

    /* these distances count two for a square */
    return shortest == INT32_MAX
               ? shortest
               : (shortest - Access_GetApproximateDistance(builder.grid_x - site.x, builder.grid_y - site.y)) / 2;
}

}  // namespace

int32_t TaskTowerChain_GetMode(uint16_t team) {
    if (team >= PLAYER_TEAM_ALIEN || AiPlayer_Teams[team].GetStrategy() != AI_STRATEGY_CREEPER ||
        AiDifficulty_GetLevel(team) < OPPONENT_TYPE_AVERAGE) {
        return TOWERCHAIN_MODE_OFF;
    }

    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_TOWER_CHAIN, TOWERCHAIN_MODE_BLOCK);
}

int32_t TaskTowerChain_GetCrewSize(uint16_t team) {
    return TaskTowerChain_GetMode(team) != TOWERCHAIN_MODE_OFF
               ? Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_TOWER_CREW, TaskTowerChain_CrewSize)
               : 0;
}

int32_t TaskTowerChain_GetBuildRate(const UnitInfo& builder) {
    return TaskTowerChain_GetCrewSize(builder.team) > 0 && TaskTowerChain_GetTowerOrder(builder)
               ? Autoplay_GetSwitch(builder.team, AUTOPLAY_SWITCH_TOWER_SPEED, TaskTowerChain_CrewSpeed)
               : 0;
}

int32_t TaskTowerChain_GetLoad(UnitInfo& builder, ResourceID unit_type, int32_t demand) {
    const int32_t rate = TaskTowerChain_GetBuildRate(builder);

    if (rate <= 1 || TaskManager_NeedToReserveRawMaterials(builder.team)) {
        return demand;
    }

    const int32_t room = builder.GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
    const int32_t load = TowerChain_GetPrice(BuildMenu_GetTurnsToBuild(unit_type, builder.team), rate, room).raw;
    const int32_t missing = load - builder.storage;

    if (load <= demand || missing <= 0 ||
        AiEconomy_GetComingRaw(builder.team, 0) < missing + TaskTowerChain_LoadReserve) {
        return demand;
    }

    /* an engineer that could begin does not go back a long way for more */
    return builder.storage >= demand &&
                   TaskTowerChain_GetDetour(builder, TaskTowerChain_GetTowerOrder(builder)->DeterminePosition(),
                                            missing) > TaskTowerChain_Detour
               ? demand
               : load;
}

void TaskTowerChain_CountBuilderLoss(const UnitInfo& builder) {
    if (TaskTowerChain_GetMode(builder.team) != TOWERCHAIN_MODE_OFF && TaskTowerChain_GetTowerOrder(builder)) {
        ++TaskTowerChain_Teams[builder.team].stats.crew_lost;
    }
}

bool TaskTowerChain_IsChainTower(const UnitInfo& unit) {
    const Point site(unit.grid_x, unit.grid_y);
    const std::vector<Point>& sites = TaskTowerChain_Teams[unit.team].sites;

    return std::find(sites.begin(), sites.end(), site) != sites.end() || !TaskTowerChain_IsNearBuilding(unit.team, site);
}

bool TaskTowerChain_IsSiteClear(uint16_t team, Point site) {
    TowerChainGrid grid(ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    TaskTowerChain_UpdateView(team);
    TaskTowerChain_MarkKnowledge(team, grid, TaskTowerChain_SeenTurnsAtStart);

    const bool result =
        !grid.Has(site.x, site.y, TOWERCHAIN_DANGER) && TowerChain_IsInView(grid, site, TaskTowerChain_GetRules(team));

    if (result) {
        TeamState& state = TaskTowerChain_Teams[team];

        state.start_radius = std::min(state.start_radius, TaskTowerChain_GetRules(team).sight_radius);

    } else {
        ++TaskTowerChain_Teams[team].stats.taken_back;
    }

    return result;
}

int32_t TaskTowerChain_GetReservedRaw(uint16_t team) {
    return TaskTowerChain_GetMode(team) != TOWERCHAIN_MODE_OFF ? TaskTowerChain_Teams[team].reserved : 0;
}

const TowerChainStats& TaskTowerChain_GetStats(uint16_t team) { return TaskTowerChain_Teams[team].stats; }

void TaskTowerChain_Clear() { TaskTowerChain_Teams.fill(TeamState{}); }

TaskTowerChain::TaskTowerChain(TaskManageBuildings* manager_)
    : Task(manager_->GetTeam(), manager_, manager_->GetPriority()),
      scout_turn(0),
      target(-1, -1),
      stopped_turns(0),
      last_sight_radius(0) {
    manager = manager_;
}

TaskTowerChain::~TaskTowerChain() {}

std::string TaskTowerChain::WriteStatusLog() const { return "Tower chain"; }

uint8_t TaskTowerChain::GetType() const { return TaskType_TaskTowerChain; }

bool TaskTowerChain::IsNeeded() { return true; }

TowerChainRules TaskTowerChain::GetRules() { return TaskTowerChain_GetRules(m_team); }

TowerChainGrid TaskTowerChain::CreateGrid() {
    TowerChainGrid grid(ResourceManager_MapSize.x, ResourceManager_MapSize.y);
    const uint32_t team_bit = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;

    for (int32_t y = 0; y < grid.height; ++y) {
        for (int32_t x = 0; x < grid.width; ++x) {
            const uint8_t surface_type = Access_GetModifiedSurfaceType(x, y);
            const uint32_t cargo = ResourceManager_CargoMap[grid.GetIndex(x, y)];

            if (surface_type == SURFACE_TYPE_LAND || surface_type == SURFACE_TYPE_COAST) {
                grid.Set(x, y, TOWERCHAIN_PASSABLE);
            }

            /* good mining ground stays free, as for the connectors of the base */
            if (surface_type == SURFACE_TYPE_LAND && !((cargo & team_bit) && (cargo & 0x1F) >= 8)) {
                grid.Set(x, y, TOWERCHAIN_BUILDABLE);
            }
        }
    }

    TaskTowerChain_MarkKnowledge(m_team, grid, TaskTowerChain_SeenTurns);

    std::map<Complex*, bool> has_store;
    const auto is_supplied = [&has_store](UnitInfo& unit) {
        Complex* const complex = unit.GetComplex();

        if (!complex) {
            return false;
        }

        const auto [entry, is_new] = has_store.try_emplace(complex, false);

        if (is_new) {
            Cargo materials;
            Cargo capacity;

            complex->GetCargoInfo(materials, capacity);
            entry->second = capacity.raw >= TaskTowerChain_StoreSize;
        }

        return entry->second;
    };

    for (SmartList<UnitInfo>* const list : {&UnitsManager_StationaryUnits, &UnitsManager_GroundCoverUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const ResourceID unit_type = (*it).GetUnitType();
            const bool is_own = (*it).team == m_team;

            if (unit_type == ROAD || unit_type == WTRPLTFM || unit_type == LRGSLAB || unit_type == SMLSLAB ||
                (!is_own && !(*it).IsVisibleToTeam(m_team))) {
                continue;
            }

            Rect bounds;
            uint8_t flag{0};

            (*it).GetBounds(&bounds);

            if (is_own && (*it).IsComplexMember()) {
                flag = is_supplied(*it) ? TOWERCHAIN_CONNECTED : TOWERCHAIN_LINK;
            }

            for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
                for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
                    grid.Clear(x, y, TOWERCHAIN_BUILDABLE);
                    grid.Set(x, y, flag);
                }
            }
        }
    }

    for (auto it = manager->tasks.Begin(), it_end = manager->tasks.End(); it != it_end; ++it) {
        Rect bounds;

        (*it).GetBounds(&bounds);

        for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
            for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
                grid.Clear(x, y, TOWERCHAIN_BUILDABLE);

                if ((*it).GetUnitType() == CNCT_4W && !grid.Has(x, y, TOWERCHAIN_CONNECTED)) {
                    grid.Set(x, y, TOWERCHAIN_LINK);
                }
            }
        }
    }

    for (const Avoided& entry : avoided) {
        grid.Clear(entry.site.x, entry.site.y, TOWERCHAIN_BUILDABLE);
    }

    return grid;
}

/* The chain keeps its target as long as the enemy building stands there, as far as the team knows, so that it does not
 * grow in all directions. A new one is the enemy mine with the shortest way over land, without one the closest other
 * building. Units that move are no targets: they are elsewhere by the time a tower stands.
 */
bool TaskTowerChain::FindTarget(const TowerChainGrid& grid, const std::vector<TowerChainCover>& covers) {
    std::vector<Point> starts;
    Point best(-1, -1);
    int32_t best_rank{2};
    int32_t best_distance{TOWERCHAIN_FAR};

    if (stopped_turns >= TaskTowerChain_StoppedTurns) {
        avoided_targets.push_back({target, GameManager_TurnCounter + 2 * TaskTowerChain_OrderTurns});
        target = Point(-1, -1);
        stopped_turns = 0;
    }

    std::erase_if(avoided_targets, [](const Avoided& entry) { return entry.until <= GameManager_TurnCounter; });

    for (const TowerChainCover& cover : covers) {
        starts.push_back(cover.position);
    }

    const std::vector<int32_t> distances = TowerChain_GetDistances(grid, starts);
    SmartList<SpottedUnit>& spotted_units = AiPlayer_Teams[m_team].GetSpottedUnits();

    for (auto it = spotted_units.Begin(), it_end = spotted_units.End(); it != it_end; ++it) {
        const Point position = (*it).GetLastPosition();

        if ((*it).IsArea() || (*it).GetUnitTeam() == PLAYER_TEAM_ALIEN || !((*it).GetUnitFlags() & STATIONARY) ||
            !grid.IsInside(position.x, position.y) ||
            std::any_of(avoided_targets.begin(), avoided_targets.end(),
                        [&position](const Avoided& entry) { return entry.site == position; })) {
            continue;
        }

        const int32_t distance = distances[grid.GetIndex(position.x, position.y)];

        if (distance == TOWERCHAIN_FAR) {
            continue;
        }

        if (position == target) {
            return true;
        }

        const int32_t rank = (*it).GetUnitType() == MININGST ? 0 : 1;

        if (rank < best_rank || (rank == best_rank && distance < best_distance)) {
            best_rank = rank;
            best_distance = distance;
            best = position;
        }
    }

    target = best;
    stopped_turns = 0;

    return best_distance != TOWERCHAIN_FAR;
}

/* What became of the orders since the last turn. An order that has not begun is taken back when its site stays in danger
 * or out of view, or nothing has come of it for a long time. An enemy that only passes by does not end it: until then the
 * engineer waits, see TaskTowerChain_IsSiteClear().
 */
void TaskTowerChain::ReviewOrders(const TowerChainGrid& grid, const TowerChainRules& rules) {
    TowerChainStats& stats = TaskTowerChain_Teams[m_team].stats;
    std::vector<SmartPointer<TaskCreateBuilding>> dropped;
    /* a building that has begun did so with what was known last turn: an enemy tower that was discovered since, with a
     * longer range, does not count, nor does one that was forgotten for a while
     */
    TowerChainRules start_rules = rules;

    start_rules.sight_radius =
        std::min({rules.sight_radius, last_sight_radius, TaskTowerChain_Teams[m_team].start_radius});
    TaskTowerChain_Teams[m_team].start_radius = INT32_MAX;
    last_sight_radius = rules.sight_radius;

    std::erase_if(avoided, [](const Avoided& entry) { return entry.until <= GameManager_TurnCounter; });

    for (Order& order : orders) {
        const bool is_connector = order.unit_type == CNCT_4W;

        if (!order.task) {
            if (TaskTowerChain_GetTower(m_team, order.unit_type, order.site.x, order.site.y)) {
                ++(is_connector ? stats.connectors_built : stats.towers_built);

            } else {
                stats.lost += order.was_building ? 1 : 0;
                avoided.push_back({order.site, GameManager_TurnCounter + (is_connector ? 2 : 5)});
            }

        } else if (order.task->IsActivelyBuilding()) {
            if (!order.was_building && !is_connector && !TowerChain_IsInView(grid, order.site, start_rules)) {
                ++stats.blind_starts;
            }

            order.was_building = true;

        } else if (grid.Has(order.site.x, order.site.y, TOWERCHAIN_DANGER) ||
                   (!is_connector && !TowerChain_IsInView(grid, order.site, rules))) {
            if (++order.unclear_turns < TaskTowerChain_UnclearTurns) {
                continue;
            }

            ++stats.taken_back;
            dropped.push_back(order.task);

        } else if (order.unclear_turns = 0; GameManager_TurnCounter - order.planned_turn >= TaskTowerChain_OrderTurns) {
            avoided.push_back({order.site, GameManager_TurnCounter + TaskTowerChain_OrderTurns});
            dropped.push_back(order.task);
        }
    }

    /* a step whose missile turret is given up ends, apart from what is under construction */
    for (const Order& order : orders) {
        const auto is_turret = [this, &order, &dropped](const Order& other) {
            return other.unit_type == ANTIMSSL && other.block == order.block && other.task &&
                   std::find_if(dropped.begin(), dropped.end(), [&other](const auto& task) {
                       return task.Get() == other.task.Get();
                   }) == dropped.end();
        };

        if (order.task && order.unit_type != ANTIMSSL && !order.task->IsActivelyBuilding() &&
            std::none_of(orders.begin(), orders.end(), is_turret) && !HasTower(ANTIMSSL, order.block) &&
            std::none_of(dropped.begin(), dropped.end(),
                         [&order](const auto& task) { return task.Get() == order.task.Get(); })) {
            dropped.push_back(order.task);
        }
    }

    std::erase_if(orders, [&dropped](const Order& order) {
        return !order.task || std::any_of(dropped.begin(), dropped.end(),
                                          [&order](const auto& task) { return task.Get() == order.task.Get(); });
    });

    for (const auto& task : dropped) {
        task->RemoveSelf();
    }
}

/* a tower of the type stands in the 2 x 2 block */
bool TaskTowerChain::HasTower(ResourceID unit_type, Point block) const {
    for (int32_t i = 0; i < 4; ++i) {
        if (TaskTowerChain_GetTower(m_team, unit_type, block.x + i % 2, block.y + i / 2)) {
            return true;
        }
    }

    return false;
}

/* counts the steps and the blocks that were finished, and the turns they took */
void TaskTowerChain::ReviewBlocks() {
    TowerChainStats& stats = TaskTowerChain_Teams[m_team].stats;

    std::erase_if(blocks, [this, &stats](Block& block) {
        bool has_orders{false};
        bool has_tower_orders{false};

        for (const Order& order : orders) {
            if (order.block == block.site) {
                has_orders = true;

                if (order.unit_type != CNCT_4W) {
                    has_tower_orders = true;

                    if (block.start_turn == 0 && order.was_building) {
                        block.start_turn = GameManager_TurnCounter;
                    }
                }
            }
        }

        const bool has_turret = HasTower(ANTIMSSL, block.site);

        if (has_turret && !block.has_turret) {
            block.has_turret = true;
            ++stats.steps_done;
            stats.step_turns += GameManager_TurnCounter - block.planned_turn;
        }

        if (has_turret && !has_tower_orders && block.start_turn > 0 && HasTower(RADAR, block.site) &&
            (TaskTowerChain_GetMode(m_team) != TOWERCHAIN_MODE_BLOCK || HasTower(GUNTURRT, block.site))) {
            ++stats.blocks;
            stats.block_turns += GameManager_TurnCounter - block.start_turn;

            return true;
        }

        /* a turret that stands still gets the rest of its block */
        return !has_turret && !has_orders;
    });
}

/* The 2 x 2 block around a missile turret: of the four possible ones the one with the most of its towers standing, and
 * with room for those that are missing. \p missing gets these in the order in which they are built.
 */
Point TaskTowerChain::FindBlock(const TowerChainGrid& grid, Point turret, std::vector<Part>& missing) {
    std::vector<ResourceID> wanted{RADAR};
    Point result = turret;
    int32_t most_standing{-1};

    if (TaskTowerChain_GetMode(m_team) == TOWERCHAIN_MODE_BLOCK) {
        wanted.push_back(GUNTURRT);

        if (AiPlayer_Teams[m_team].GetEnemyModel().GetAllEnemies().ClassShare(AI_ENEMY_CLASS_AIR) > 0.0f) {
            wanted.push_back(ANTIAIR);
        }
    }

    missing.clear();

    for (int32_t i = 0; i < 4; ++i) {
        const Point block(turret.x - i % 2, turret.y - i / 2);
        /* the two squares next to the turret come first: only these connect to it */
        const int32_t other_x = block.x + 1 - i % 2;
        const int32_t other_y = block.y + 1 - i / 2;
        const std::array<Point, 3> squares{Point(other_x, turret.y), Point(turret.x, other_y), Point(other_x, other_y)};
        std::vector<Part> parts;
        std::array<bool, 3> is_taken{};
        int32_t standing{0};

        for (const ResourceID unit_type : wanted) {
            bool is_found{false};

            for (size_t j = 0; j < squares.size() && !is_found; ++j) {
                bool is_ordered{false};

                for (const Order& order : orders) {
                    is_ordered = is_ordered || (order.unit_type == unit_type && order.site == squares[j]);
                }

                if (is_ordered || TaskTowerChain_GetTower(m_team, unit_type, squares[j].x, squares[j].y)) {
                    is_found = true;
                    is_taken[j] = true;
                    ++standing;
                }
            }

            if (!is_found) {
                parts.push_back({unit_type, Point(-1, -1)});
            }
        }

        bool is_possible{true};

        for (Part& part : parts) {
            size_t j{0};

            while (j < squares.size() && (is_taken[j] || !grid.IsBuildSite(squares[j].x, squares[j].y))) {
                ++j;
            }

            if (j == squares.size() || (part.unit_type == RADAR && j == 2)) {
                is_possible = false;
                break;
            }

            is_taken[j] = true;
            part.site = squares[j];
        }

        if (is_possible && standing > most_standing) {
            most_standing = standing;
            result = block;
            missing = parts;
        }
    }

    return result;
}

/* The chain goes to the front of the queue for engineers, else the connectors, stores and power stations of the base
 * take every one that gets free and a tower waits up to 20 turns. In return it only has a part of them at a time
 * (GetFreeOrders()), and what is over is ordered in a later turn.
 */
void TaskTowerChain::AddOrder(ResourceID unit_type, Point site, Point block) {
    if (GetFreeOrders() <= 0) {
        return;
    }

    if (const int32_t crew = TaskTowerChain_GetCrewSize(m_team);
        crew > 0 && unit_type != CNCT_4W && std::count_if(orders.begin(), orders.end(), [](const Order& order) {
            return order.unit_type != CNCT_4W;
        }) >= crew) {
        return;
    }

    SmartPointer<TaskCreateBuilding> task(
        new (std::nothrow) TaskCreateBuilding(this, TASK_PRIORITY_BUILDING_CONNECTOR - TASK_PRIORITY_OFFSET_HALF_TIER,
                                              unit_type, site, &*manager));

    if (unit_type != CNCT_4W) {
        TaskTowerChain_Teams[m_team].sites.push_back(site);
    }

    orders.push_back({task, unit_type, site, block, GameManager_TurnCounter, false, 0});
    manager->AddCreateOrder(&*task);
}

/* The engineers that may work on the chain at a time: a third of the team's, at least two, and a whole crew once that
 * is no more than half of them
 */
int32_t TaskTowerChain::GetOrderLimit() const {
    int32_t engineers{0};

    UnitsManager_MobileLandSeaUnits.ForEachRaw([this, &engineers](const UnitInfo& unit) {
        engineers += unit.team == m_team && unit.GetUnitType() == ENGINEER ? 1 : 0;
    });

    const int32_t crew = TaskTowerChain_GetCrewSize(m_team);

    return std::max({2, engineers / 3, engineers >= 2 * crew ? crew : 0});
}

/* the engineers the chain may still ask for */
int32_t TaskTowerChain::GetFreeOrders() const { return GetOrderLimit() - static_cast<int32_t>(orders.size()); }

/* The other towers of a block whose missile turret is on its way, as far as there are engineers for them: the radar,
 * the gun turret, and the anti-air turret once enemy aircraft are known
 */
void TaskTowerChain::AddNeighbors(const TowerChainGrid& grid, Point turret, Point block) {
    AddNeighbor(grid, RADAR, turret, block);

    if (TaskTowerChain_GetMode(m_team) == TOWERCHAIN_MODE_BLOCK) {
        AddNeighbor(grid, GUNTURRT, turret, block);

        if (AiPlayer_Teams[m_team].GetEnemyModel().GetAllEnemies().ClassShare(AI_ENEMY_CLASS_AIR) > 0.0f) {
            AddNeighbor(grid, ANTIAIR, turret, block);
        }
    }
}

/* one tower next to a missile turret that is on its way */
void TaskTowerChain::AddNeighbor(const TowerChainGrid& grid, ResourceID unit_type, Point turret, Point block) {
    /* the squares of FindBlock() for a turret that stands there */
    const Point site(unit_type == GUNTURRT ? turret.x : 2 * block.x + 1 - turret.x,
                     unit_type == RADAR ? turret.y : 2 * block.y + 1 - turret.y);

    if (std::none_of(orders.begin(), orders.end(), [&site](const Order& order) { return order.site == site; }) &&
        grid.IsBuildSite(site.x, site.y)) {
        AddOrder(unit_type, site, block);
    }
}

void TaskTowerChain::AddConnectors(const std::vector<Point>& route, Point block) {
    int32_t open_orders{0};

    for (const Order& order : orders) {
        open_orders += order.unit_type == CNCT_4W ? 1 : 0;
    }

    for (const Point& site : route) {
        if (open_orders++ >= TaskTowerChain_ConnectorOrders) {
            break;
        }

        AddOrder(CNCT_4W, site, block);
    }
}

bool TaskTowerChain::HasOrder(ResourceID unit_type) const {
    return std::any_of(orders.begin(), orders.end(),
                       [unit_type](const Order& order) { return order.unit_type == unit_type; });
}

int32_t TaskTowerChain::GetStepPrice(int32_t connectors) const {
    const int32_t rate = TaskTowerChain_GetCrewSize(m_team) > 0
                             ? Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_TOWER_SPEED, TaskTowerChain_CrewSpeed)
                             : 1;
    const int32_t room =
        UnitsManager_TeamInfo[m_team].team_units->GetBaseUnitValues(ENGINEER)->GetAttribute(ATTRIB_STORAGE);
    const auto get_price = [this, rate, room](ResourceID unit_type) {
        return TowerChain_GetPrice(BuildMenu_GetTurnsToBuild(unit_type, m_team), rate, room).raw;
    };
    int32_t price = get_price(ANTIMSSL) + get_price(RADAR) + connectors * TaskTowerChain_GetPrice(m_team, CNCT_4W);

    if (TaskTowerChain_GetMode(m_team) == TOWERCHAIN_MODE_BLOCK) {
        price += get_price(GUNTURRT) + get_price(ANTIAIR);
    }

    return price;
}

void TaskTowerChain::MoveFinishedCallback(Task* task, UnitInfo* unit, char result) {
    TaskTowerChain* const chain = dynamic_cast<TaskTowerChain*>(task);

    if (chain && chain->scout.Get() == unit && result != TASKMOVE_RESULT_SUCCESS) {
        chain->ReleaseScout();
    }
}

/* The closest scout, AWAC or scanner that nothing urgent holds looks at the ground around the next site */
void TaskTowerChain::SendScout(Point site) {
    UnitInfo* best{nullptr};
    int32_t best_distance{0};

    if (scout) {
        if (scout->hits > 0 && scout->GetTask() && GameManager_TurnCounter - scout_turn < TaskTowerChain_ScoutTurns) {
            return;
        }

        ReleaseScout();
    }

    for (SmartList<UnitInfo>* const list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const ResourceID unit_type = (*it).GetUnitType();

            if ((unit_type == SCOUT || unit_type == AWAC || unit_type == SCANNER) &&
                Task_IsRecruitable(it->Get(), m_team, TASK_PRIORITY_FRONTIER)) {
                const int32_t distance = Access_GetSquaredDistance(it->Get(), site);

                if (!best || distance < best_distance) {
                    best = it->Get();
                    best_distance = distance;
                }
            }
        }
    }

    if (best) {
        const int32_t scan = best->GetBaseValues()->GetAttribute(ATTRIB_SCAN);

        ++TaskTowerChain_Teams[m_team].stats.scouts_sent;

        SmartPointer<UnitInfo> unit(best);

        /* first of all: the end of an older trip of the same unit for this chain would release the scout again */
        unit->RemoveTasks();

        scout = unit;
        scout_turn = GameManager_TurnCounter;

        scout->AddTask(this);

        SmartPointer<TaskMove> move_task(new (std::nothrow) TaskMove(&*scout, this, std::max(1, scan / 4),
                                                                     CAUTION_LEVEL_AVOID_ALL_DAMAGE, site,
                                                                     &MoveFinishedCallback));

        TaskManager.AppendTask(*move_task);
    }
}

void TaskTowerChain::ReleaseScout() {
    SmartPointer<UnitInfo> unit(scout);

    scout = nullptr;

    if (unit && unit->hits > 0 && unit->GetTask() && Task_GetRoot(unit->GetTask()) == Task_GetRoot(this)) {
        TaskManager.ClearUnitTasksAndRemindAvailable(&*unit);
    }
}

void TaskTowerChain::Plan() {
    TeamState& state = TaskTowerChain_Teams[m_team];
    TowerChainStats& stats = state.stats;
    const TowerChainRules rules = GetRules();

    TaskTowerChain_UpdateView(m_team);

    {
        const TowerChainGrid grid = CreateGrid();

        ReviewOrders(grid, rules);
        ReviewBlocks();
    }

    /* the orders that ended give their squares back */
    TowerChainGrid grid = CreateGrid();
    std::vector<TowerChainCover> covers;
    std::vector<UnitInfo*> turrets;
    std::vector<Point> route;
    bool is_linking{false};
    bool is_filling{false};
    bool is_building = HasOrder(ANTIMSSL);
    const int32_t crew = TaskTowerChain_GetCrewSize(m_team);

    stats.turrets = 0;
    stats.cut_off = 0;
    stats.distance = -1;
    state.reserved = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team && (*it).GetUnitType() == ANTIMSSL && (*it).GetOrder() != ORDER_IDLE &&
            (*it).hits > 0) {
            const Point site((*it).grid_x, (*it).grid_y);

            if (TaskTowerChain_IsChainTower(*it)) {
                turrets.push_back(it->Get());

            } else {
                covers.push_back({site, (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE)});
            }
        }
    }

    /* a turret that was under construction when the game was loaded */
    for (auto it = manager->tasks.Begin(), it_end = manager->tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == ANTIMSSL && (*it).IsActivelyBuilding() &&
            !TaskTowerChain_IsNearBuilding(m_team, (*it).DeterminePosition())) {
            is_building = true;
        }
    }

    /* every turret is connected before the chain goes on; one that no line can reach is left behind */
    for (UnitInfo* const turret : turrets) {
        const Point site(turret->grid_x, turret->grid_y);
        const bool is_connected = grid.Has(site.x, site.y, TOWERCHAIN_CONNECTED);
        std::vector<Part> missing;
        const Point block = FindBlock(grid, site, missing);

        ++stats.turrets;
        stats.cut_off += is_connected ? 0 : 1;

        for (const Part& part : missing) {
            grid.Clear(part.site.x, part.site.y, TOWERCHAIN_BUILDABLE);
        }

        if (!is_connected && TowerChain_FindRoute(grid, block, site, route)) {
            is_linking = true;
            AddConnectors(route, block);

            for (const Point& square : route) {
                grid.Clear(square.x, square.y, TOWERCHAIN_BUILDABLE);
                grid.Set(square.x, square.y, TOWERCHAIN_LINK);
            }

        } else if (is_connected) {
            covers.push_back({site, turret->GetBaseValues()->GetAttribute(ATTRIB_RANGE)});
        }

        for (const Part& part : missing) {
            if (TowerChain_IsInView(grid, part.site, rules)) {
                is_filling = true;
                AddOrder(part.unit_type, part.site, block);
            }
        }
    }

    /* the line to the turret that is on its way */
    for (const Order& order : std::vector<Order>(orders)) {
        if (order.unit_type == ANTIMSSL) {
            AddNeighbor(grid, RADAR, order.site, order.block);

            if (TowerChain_FindRoute(grid, order.block, order.site, route)) {
                AddConnectors(route, order.block);
            }

            if (crew > 0) {
                AddNeighbors(grid, order.site, order.block);

            } else if (TaskTowerChain_GetMode(m_team) == TOWERCHAIN_MODE_BLOCK) {
                AddNeighbor(grid, GUNTURRT, order.site, order.block);
            }
        }

        is_filling = is_filling || (order.unit_type != CNCT_4W && order.unit_type != ANTIMSSL &&
                                    !order.task->IsActivelyBuilding());
    }

    int32_t status{TOWERCHAIN_STATUS_NO_TARGET};

    if (!covers.empty() && FindTarget(grid, covers)) {
        const std::vector<int32_t> distances = TowerChain_GetDistances(grid, {target});

        for (const UnitInfo* const turret : turrets) {
            const int32_t distance = distances[grid.GetIndex(turret->grid_x, turret->grid_y)];

            if (distance != TOWERCHAIN_FAR &&
                (stats.distance < 0 || distance / TOWERCHAIN_STEP < stats.distance)) {
                stats.distance = distance / TOWERCHAIN_STEP;
            }
        }

        if (is_building) {
            status = TOWERCHAIN_STATUS_BUILDING;

        } else if (is_linking) {
            status = TOWERCHAIN_STATUS_LINKING;

        } else if (is_filling || GetFreeOrders() < std::max(2, std::min(crew, GetOrderLimit()))) {
            status = TOWERCHAIN_STATUS_FILLING;

        } else if ((AiEconomy_GetPointsRaceRules(m_team) & POINTSRACE_CHAIN_WAITS) &&
                   AiEconomy_GetNeededSpheres(m_team) > 0) {
            /* behind in victory points: the material goes into eco-spheres first */
            status = TOWERCHAIN_STATUS_NO_MATERIAL;

        } else {
            TowerChainSite site;
            Point look_at;

            switch (TowerChain_FindSite(grid, covers, distances, rules, site, look_at)) {
                case TOWERCHAIN_SEARCH_NO_SITE: {
                    status = TOWERCHAIN_STATUS_NO_SITE;
                } break;

                case TOWERCHAIN_SEARCH_NO_VIEW: {
                    status = TOWERCHAIN_STATUS_NO_VIEW;
                    SendScout(look_at);
                } break;

                case TOWERCHAIN_SEARCH_NO_ROUTE: {
                    status = TOWERCHAIN_STATUS_NO_ROUTE;
                } break;

                default: {
                    const int32_t price = GetStepPrice(static_cast<int32_t>(site.route.size()));

                    state.reserved = price;

                    if (AiEconomy_GetComingRaw(m_team, 0) < price / 2 ||
                        AiEconomy_GetComingRaw(m_team, TaskTowerChain_MaterialTurns) <
                            price + TaskTowerChain_Reserve) {
                        status = TOWERCHAIN_STATUS_NO_MATERIAL;
                        break;
                    }

                    std::vector<Part> missing;

                    status = TOWERCHAIN_STATUS_STEP;
                    stats.steps_cut_off += stats.cut_off > 0 ? 1 : 0;

                    AILOG(log, "Tower chain: next block at [{},{}], turret at [{},{}], {} connectors, target [{},{}].",
                          site.block.x + 1, site.block.y + 1, site.turret.x + 1, site.turret.y + 1, site.route.size(),
                          target.x + 1, target.y + 1);

                    blocks.push_back({site.block, GameManager_TurnCounter, 0, false});

                    AddOrder(ANTIMSSL, site.turret, site.block);

                    if (crew > 0) {
                        /* a crew builds the whole block at once, the connectors get the engineers that are left */
                        AddNeighbors(grid, site.turret, site.block);
                        AddConnectors(site.route, site.block);

                    } else {
                        AddNeighbor(grid, RADAR, site.turret, site.block);
                        AddConnectors(site.route, site.block);

                        if (TaskTowerChain_GetMode(m_team) == TOWERCHAIN_MODE_BLOCK) {
                            AddNeighbor(grid, GUNTURRT, site.turret, site.block);
                        }
                    }
                } break;
            }
        }
    }

    if (status == TOWERCHAIN_STATUS_NO_SITE || status == TOWERCHAIN_STATUS_NO_ROUTE) {
        ++stopped_turns;

    } else if (status == TOWERCHAIN_STATUS_STEP) {
        stopped_turns = 0;
    }

    if (scout && status != TOWERCHAIN_STATUS_NO_VIEW) {
        ReleaseScout();
    }

    ++stats.turns[status];
}

void TaskTowerChain::BeginTurn() {
    if (TaskTowerChain_GetMode(m_team) != TOWERCHAIN_MODE_OFF && Builder_IsBuildable(m_team, ANTIMSSL) &&
        Builder_IsBuildable(m_team, RADAR)) {
        Plan();
    }
}

void TaskTowerChain::ChildComplete(Task* task) {
    for (Order& order : orders) {
        if (order.task.Get() == task) {
            order.task = nullptr;
        }
    }
}

void TaskTowerChain::RemoveSelf() {
    ReleaseScout();

    manager = nullptr;
    m_parent = nullptr;

    for (Order& order : orders) {
        order.task = nullptr;
    }

    orders.clear();

    TaskManager.RemoveTask(*this);
}

void TaskTowerChain::RemoveUnit(UnitInfo& unit) {
    if (scout.Get() == &unit) {
        scout = nullptr;
    }
}

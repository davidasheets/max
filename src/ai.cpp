/* Copyright (c) 2022 M.A.X. Port Team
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

#include "ai.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <vector>

#include "access.hpp"
#include "aiattack.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "aifavorite.hpp"
#include "airules.hpp"
#include "ailog.hpp"
#include "debuginspect.hpp"
#include "aiplayer.hpp"
#include "airescout.hpp"
#include "airesearch.hpp"
#include "aistealth.hpp"
#include "autohistory.hpp"
#include "autotransfer.hpp"
#include "autounits.hpp"
#include "behaviordefaults.hpp"
#include "ignoredunits.hpp"
#include "leadalerts.hpp"
#include "lineunits.hpp"
#include "buildmenu.hpp"
#include "buildingsets.hpp"
#include "buildwait.hpp"
#include "waypoints.hpp"
#include "constructorblocks.hpp"
#include "constructorseries.hpp"
#include "controlgroups.hpp"
#include "economyreport.hpp"
#include "elimination.hpp"
#include "factoryrally.hpp"
#include "fogmemory.hpp"
#include "fillarrival.hpp"
#include "gamerecord.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "menu.hpp"
#include "missionmanager.hpp"
#include "pathchain.hpp"
#include "production_manager.hpp"
#include "randomizer.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "researchbalance.hpp"
#include "researchmenu.hpp"
#include "reportmenu.hpp"
#include "resource_manager.hpp"
#include "sentryfire.hpp"
#include "seriescont.hpp"
#include "settings.hpp"
#include "surveycoordination.hpp"
#include "task_manager.hpp"
#include "taskattack.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "taskautosurvey.hpp"
#include "taskclearzone.hpp"
#include "taskmanagebuildings.hpp"
#include "taskfollow.hpp"
#include "tasktowerchain.hpp"
#include "turnsummary.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "world.hpp"

#define AI_SAFE_ENEMY_DISTANCE 400

/* Limits of the "distant_opponents_percent" setting of custom and hot seat games: the share of the map diagonal
 * that computer opponents keep away from human landing sites. 0 turns the rule off, 100 asks for more than any map
 * has, so the computer lands as far away as possible.
 */
#define AI_DISTANT_START_MIN_PERCENT 0
#define AI_DISTANT_START_MAX_PERCENT 100

static AiReactionStateType Ai_AiReactionState = AI_REACTION_STATE_IDLE;

/* Set while a landing site is chosen without the distance rule, see Ai_SetupStrategy(). */
static bool Ai_DistantStartRelaxed = false;
// the last event that kept the computers from ending their turns, for the log of a turn that runs out of time
static const char* Ai_LastPendingEvent = "none";

// the build turns of each type by definition, before clans and research change them
static int32_t Ai_DefinitionTurns[UNIT_END];

#if !defined(NDEBUG)
// a turn of computers runs up to two hundred end turn sweeps of all teams, a stuck turn whose sweeps restart the end
// turn checks runs them until the turn timer
static constexpr uint32_t Ai_EndTurnSweepLimit = 400;

static uint32_t Ai_EndTurnSweepCount;
static int32_t Ai_EndTurnSweepCountedTurn = -1;
#endif /* !defined(NDEBUG) */

static bool Ai_IsValidStartingPosition(Rect* bounds);
static bool Ai_IsSafeStartingPosition(int32_t grid_x, int32_t grid_y, uint16_t team);
static bool Ai_AreThereActiveCombatEffects();
static bool Ai_AreThereMovingUnits();

AiReactionStateType Ai_GetReactionState() { return Ai_AiReactionState; }

void Ai_SetReactionState(const AiReactionStateType state) { Ai_AiReactionState = state; }

int32_t Ai_GetNormalRateBuildCost(ResourceID unit_type, uint16_t team) {
    int32_t turns = BuildMenu_GetTurnsToBuild(unit_type, team);
    int32_t result;

    if (ResourceManager_GetUnit(unit_type).GetFlags() & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) {
        result = turns * Cargo_GetRawConsumptionRate(LANDPLT, 1);

    } else {
        result = turns * Cargo_GetRawConsumptionRate(CONSTRCT, 1);
    }

    return result;
}

/* Raises the cost by the values twice in the ratio of the type's build turns by definition to those of the values: once
 * to the cost by definition, and once more as the team gets that many more units for the same materials.
 */
static int32_t Ai_RaiseCost(ResourceID unit_type, UnitValues* values, int32_t cost) {
    const int32_t definition_turns = Ai_DefinitionTurns[unit_type];
    const int32_t turns = std::max(1, values->GetAttribute(ATTRIB_TURNS));

    return (cost * definition_turns * definition_turns + turns * turns / 2) / (turns * turns);
}

int32_t Ai_GetStrength(const UnitInfo& unit) {
    return Ai_RaiseCost(unit.GetUnitType(), unit.GetBaseValues(), unit.GetNormalRateBuildCost());
}

int32_t Ai_GetStrength(const SpottedUnit& target) {
    return Ai_RaiseCost(target.GetUnitType(), target.GetValues(), target.GetNormalRateBuildCost());
}

int32_t Ai_GetStrengthInTurns(const SpottedUnit& target) {
    return Ai_RaiseCost(target.GetUnitType(), target.GetValues(), target.GetValues()->GetAttribute(ATTRIB_TURNS));
}

int32_t Ai_GetDefinitionTurns(ResourceID unit_type) { return Ai_DefinitionTurns[unit_type]; }

bool Ai_IsValidStartingPosition(Rect* bounds) {
    for (int32_t x = bounds->ulx; x <= bounds->lrx; ++x) {
        for (int32_t y = bounds->uly; y <= bounds->lry; ++y) {
            if (Access_GetModifiedSurfaceType(x, y) != SURFACE_TYPE_LAND) {
                return false;
            }
        }
    }

    return true;
}

bool Ai_IsSafeStartingPosition(int32_t grid_x, int32_t grid_y, uint16_t team) {
    Rect bounds;
    Point point;

    rect_init(&bounds, grid_x - 2, grid_y - 2, grid_x + 2, grid_y + 2);

    if (Ai_IsValidStartingPosition(&bounds)) {
        for (int32_t i = 0; i < PLAYER_TEAM_MAX - 1; ++i) {
            if (team != i && UnitsManager_TeamMissionSupplies[i].units.GetCount()) {
                point.x = grid_x - UnitsManager_TeamMissionSupplies[i].starting_position.x;
                point.y = grid_y - UnitsManager_TeamMissionSupplies[i].starting_position.y;

                if (point.x * point.x + point.y * point.y < AI_SAFE_ENEMY_DISTANCE) {
                    return false;
                }
            }
        }

        return true;

    } else {
        return false;
    }
}

void Ai_SelectStartingPosition(uint16_t team) {
    Point position;

    do {
        position.x = Randomizer_Generate(ResourceManager_MapSize.x - 6) + 3;
        position.y = Randomizer_Generate(ResourceManager_MapSize.y - 6) + 3;
    } while (!Ai_IsSafeStartingPosition(position.x, position.y, team));

    UnitsManager_TeamMissionSupplies[team].starting_position = position;
}

/* Landing sites the player picked for computer teams ("choose_computer_sites"), used once by Ai_SetupStrategy(). */
static bool Ai_HasManualStartingPosition[PLAYER_TEAM_MAX];
static Point Ai_ManualStartingPosition[PLAYER_TEAM_MAX];

void Ai_SetManualStartingPosition(uint16_t team, Point site) {
    if (team < PLAYER_TEAM_MAX) {
        Ai_HasManualStartingPosition[team] = true;
        Ai_ManualStartingPosition[team] = site;
    }
}

/* The landing options of the Options Menu apply to custom and hot seat games on this computer. */
bool Ai_IsCustomGameSetup() {
    if (Remote_IsNetworkGame) {
        return false;
    }

    const auto mission = ResourceManager_GetMissionManager()->GetMission();

    if (!mission) {
        return false;
    }

    const auto category = mission->GetCategory();

    return category == MISSION_CATEGORY_CUSTOM || category == MISSION_CATEGORY_HOT_SEAT;
}

/* The clan the player chose for computer team \p team on the Choose Player menu of a custom or hot seat game, or
 * TEAM_CLAN_RANDOM when the AI picks one to suit its strategy.
 */
int32_t Ai_GetChosenClan(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX - 1 || !Ai_IsCustomGameSetup()) {
        return TEAM_CLAN_RANDOM;
    }

    const int32_t clan = ResourceManager_GetSettings()->GetNumericValue(menu_team_computer_clan_setting[team]);

    return (clan >= TEAM_CLAN_THE_CHOSEN && clan <= TEAM_CLAN_AXIS_INC) ? clan : TEAM_CLAN_RANDOM;
}

/* The strategy the player chose for computer team \p team on the Choose Player menu of a custom or hot seat game, or
 * AI_STRATEGY_RANDOM when the AI picks one.
 */
int32_t Ai_GetChosenStrategy(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX - 1 || !Ai_IsCustomGameSetup()) {
        return AI_STRATEGY_RANDOM;
    }

    const int32_t strategy = ResourceManager_GetSettings()->GetNumericValue(menu_team_computer_strategy_setting[team]);

    return (strategy > AI_STRATEGY_RANDOM && strategy < AI_STRATEGY_MAX) ? strategy : AI_STRATEGY_RANDOM;
}

static bool Ai_IsDistantStartEnabled() {
    if (ResourceManager_GetSettings()->GetNumericValue("distant_opponents_percent") <= 0) {
        return false;
    }

    return Ai_IsCustomGameSetup();
}

int32_t Ai_GetDistantStartDistance() {
    if (Ai_DistantStartRelaxed || !Ai_IsDistantStartEnabled()) {
        return 0;
    }

    const double diagonal = std::sqrt(static_cast<double>(ResourceManager_MapSize.x) * ResourceManager_MapSize.x +
                                      static_cast<double>(ResourceManager_MapSize.y) * ResourceManager_MapSize.y);

    const int32_t percent = std::clamp(ResourceManager_GetSettings()->GetNumericValue("distant_opponents_percent"),
                                       AI_DISTANT_START_MIN_PERCENT, AI_DISTANT_START_MAX_PERCENT);

    return static_cast<int32_t>(std::ceil(diagonal * percent / 100.0));
}

/* With the "distant_opponents_ai" option computer teams also keep the distance from the computer teams that landed
 * before them, otherwise only from the human players.
 */
static bool Ai_IsComputerSpacingEnabled() { return ResourceManager_GetSettings()->GetNumericValue("distant_opponents_ai") != 0; }

/* Squared distance from \p site to the closest landing site that \p team has to keep away from, or INT32_MAX if
 * there is none. Human players land around their starting position, computer teams in the 4x4 area right and
 * below it, so both are measured from the middle of their landing zone.
 */
static int32_t Ai_GetOtherTeamsDistanceSquared(Point site, uint16_t team) {
    const bool space_computers = Ai_IsComputerSpacingEnabled();
    int32_t result = INT32_MAX;

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (i == team || UnitsManager_TeamMissionSupplies[i].units.GetCount() == 0) {
            continue;
        }

        const auto team_type = UnitsManager_TeamInfo[i].team_type;
        Point other = UnitsManager_TeamMissionSupplies[i].starting_position;

        if (team_type == TEAM_TYPE_COMPUTER) {
            /* computer teams land in team order, the ones after this team have no landing site yet */
            if (!space_computers || i > team) {
                continue;
            }

            other.x += 1;
            other.y += 1;

        } else if (team_type != TEAM_TYPE_PLAYER) {
            continue;
        }

        const int32_t dx = site.x - other.x;
        const int32_t dy = site.y - other.y;

        result = std::min(result, dx * dx + dy * dy);
    }

    return result;
}

bool Ai_IsFarFromOtherTeams(Point site, uint16_t team) {
    const int32_t minimum_distance = Ai_GetDistantStartDistance();

    if (minimum_distance <= 0) {
        return true;
    }

    /* the computer lands in the 4x4 area right and below the site, measure from its middle */
    site.x += 1;
    site.y += 1;

    return Ai_GetOtherTeamsDistanceSquared(site, team) >= minimum_distance * minimum_distance;
}

/* Moves a computer team to a landing site at least the required distance from every human player (and every computer
 * team that already landed, with "distant_opponents_ai"), chosen at random, or to the site farthest from them if the
 * map has no such place. Sites keep the rules of Continent::IsViableSite(): a 4x4 land area away from the other
 * teams' proximity zones.
 */
static void Ai_MoveAwayFromOtherTeams(uint16_t team, int32_t minimum_distance) {
    const int32_t proximity_range = ResourceManager_GetSettings()->GetNumericValue("proximity_range") + 4;
    const int32_t required = minimum_distance * minimum_distance;
    std::vector<Point> far_sites;
    Point best_site = UnitsManager_TeamMissionSupplies[team].starting_position;
    int32_t best_distance = Ai_GetOtherTeamsDistanceSquared(Point(best_site.x + 1, best_site.y + 1), team);

    for (int32_t x = 1; x < ResourceManager_MapSize.x - 4; ++x) {
        for (int32_t y = 1; y < ResourceManager_MapSize.y - 4; ++y) {
            bool viable = true;

            for (int32_t i = x; i < x + 4 && viable; ++i) {
                for (int32_t j = y; j < y + 4 && viable; ++j) {
                    viable = Access_GetModifiedSurfaceType(i, j) == SURFACE_TYPE_LAND;
                }
            }

            for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1 && viable; ++i) {
                if (i != team && UnitsManager_TeamMissionSupplies[i].units.GetCount() > 0 &&
                    UnitsManager_TeamInfo[i].team_type != TEAM_TYPE_PLAYER) {
                    viable = labs(x - UnitsManager_TeamMissionSupplies[i].starting_position.x) > proximity_range ||
                             labs(y - UnitsManager_TeamMissionSupplies[i].starting_position.y) > proximity_range;
                }
            }

            if (!viable) {
                continue;
            }

            const int32_t distance = Ai_GetOtherTeamsDistanceSquared(Point(x + 1, y + 1), team);

            if (distance >= required) {
                far_sites.emplace_back(x, y);
            }

            if (distance > best_distance) {
                best_distance = distance;
                best_site = Point(x, y);
            }
        }
    }

    if (!far_sites.empty()) {
        best_site = far_sites[Randomizer_Generate(far_sites.size())];

    } else {
        SDL_Log("AI: no landing site for team %i is %i tiles from the other teams, using the farthest one (%i).",
                team, minimum_distance, static_cast<int32_t>(std::sqrt(static_cast<double>(best_distance))));
    }

    UnitsManager_TeamMissionSupplies[team].starting_position = best_site;
}

bool Ai_SetupStrategy(uint16_t team) {
    ResourceManager_GetSettings()->SetStringValue(menu_team_name_setting[team], "Computer");

    if (team < PLAYER_TEAM_MAX && Ai_HasManualStartingPosition[team]) {
        /* the player picked the landing site, the strategy and the supplies are still the computer's choice */
        const Point site = Ai_ManualStartingPosition[team];

        Ai_HasManualStartingPosition[team] = false;
        Ai_DistantStartRelaxed = true;

        bool result = AiPlayer_Teams[team].SelectStrategy();

        Ai_DistantStartRelaxed = false;

        if (result) {
            UnitsManager_TeamMissionSupplies[team].starting_position = site;

            SDL_Log("AI: team %i lands at %i,%i, the site the player picked.", team, site.x, site.y);
        }

        return result;
    }

    Ai_DistantStartRelaxed = false;

    const int32_t minimum_distance = Ai_GetDistantStartDistance();
    bool result = AiPlayer_Teams[team].SelectStrategy();

    if (minimum_distance > 0) {
        if (!result) {
            /* the strategy found no continent with a far enough site, choose one the usual way and move it */
            SDL_Log("AI: team %i finds no distant landing site for its strategy, choosing again.", team);

            UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_COMPUTER;
            Ai_DistantStartRelaxed = true;

            result = AiPlayer_Teams[team].SelectStrategy();

            Ai_DistantStartRelaxed = false;
        }

        if (result && !Ai_IsFarFromOtherTeams(UnitsManager_TeamMissionSupplies[team].starting_position, team)) {
            Ai_MoveAwayFromOtherTeams(team, minimum_distance);
        }

        if (result) {
            const Point site = UnitsManager_TeamMissionSupplies[team].starting_position;
            const int32_t distance = Ai_GetOtherTeamsDistanceSquared(Point(site.x + 1, site.y + 1), team);

            SDL_Log("AI: team %i lands at %i,%i, %i tiles from the nearest team it keeps away from (at least %i "
                    "requested).",
                    team,
                    site.x, site.y,
                    distance == INT32_MAX ? -1 : static_cast<int32_t>(std::sqrt(static_cast<double>(distance))),
                    minimum_distance);
        }
    }

    return result;
}

void Ai_SetInfoMapPoint(Point point, uint16_t team) {
    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
        AiPlayer_Teams[team].SetInfoMapPoint(point);
    }
}

void Ai_MarkMineMapPoint(Point point, uint16_t team) {
    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
        AiPlayer_Teams[team].MarkMineMapPoint(point);
    }
}

void Ai_UpdateMineMap(Point point, uint16_t team) {
    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
        AiPlayer_Teams[team].UpdateMineMap(point);
    }
}

static int32_t Ai_OfferLimitCounts[PLAYER_TEAM_MAX];
static int32_t Ai_RoundLimitCounts[PLAYER_TEAM_MAX];

void Ai_CountOfferLimit(uint16_t team) {
    if (team < PLAYER_TEAM_MAX) {
        ++Ai_OfferLimitCounts[team];
    }
}

void Ai_CountRoundLimit(uint16_t team) {
    if (team < PLAYER_TEAM_MAX) {
        ++Ai_RoundLimitCounts[team];
    }
}

int32_t Ai_GetOfferLimitCount(uint16_t team) { return team < PLAYER_TEAM_MAX ? Ai_OfferLimitCounts[team] : 0; }

int32_t Ai_GetRoundLimitCount(uint16_t team) { return team < PLAYER_TEAM_MAX ? Ai_RoundLimitCounts[team] : 0; }

static int32_t Ai_AttackHeldMarginCounts[PLAYER_TEAM_MAX];
static int32_t Ai_AttackHeldGatherCounts[PLAYER_TEAM_MAX];

void Ai_CountAttackHeldMargin(uint16_t team) {
    if (team < PLAYER_TEAM_MAX) {
        ++Ai_AttackHeldMarginCounts[team];
    }
}

void Ai_CountAttackHeldGather(uint16_t team) {
    if (team < PLAYER_TEAM_MAX) {
        ++Ai_AttackHeldGatherCounts[team];
    }
}

int32_t Ai_GetAttackHeldMarginCount(uint16_t team) {
    return team < PLAYER_TEAM_MAX ? Ai_AttackHeldMarginCounts[team] : 0;
}

int32_t Ai_GetAttackHeldGatherCount(uint16_t team) {
    return team < PLAYER_TEAM_MAX ? Ai_AttackHeldGatherCounts[team] : 0;
}

void Ai_SetTasksPendingFlag(const char* event, int32_t team) {
    /* Activity of a team's own units (moves, builds, transfers) keeps only that team from ending its turn; combat keeps
     * every computer player awake. In the original any unit moving anywhere woke every computer player: a team that was
     * done ran its whole end of turn again in each pause of the other teams' moves (up to 40 rounds a turn, see
     * AiPlayer::CheckEndTurn), which took a large part of the late turns of simultaneous games.
     */
    Ai_LastPendingEvent = event;

    if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_MAX - 1) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            AiPlayer_Teams[team].ChangeTasksPendingFlag(true);
        }

        return;
    }

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (UnitsManager_TeamInfo[i].team_type == TEAM_TYPE_COMPUTER) {
            AiPlayer_Teams[i].ChangeTasksPendingFlag(true);
        }
    }
}

void Ai_BeginTurn(uint16_t team) {
    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
        AiPlayer_Teams[team].BeginTurn();
    }
}

void Ai_Init() {
#if !defined(NDEBUG)
    /* the traces, records and overlays of the debug commands of Set AJ belong to the game played before */
    DebugInspect_Clear();
#endif /* !defined(NDEBUG) */

    AiEconomy_Init();
    AiEconomy_ClearPointsRace();
    AiResearch_Init();
    AiDifficulty_Init();
    Elimination_Init();
    RepairUpgrade_Init();
    AiFavorite_Init();
    AiRules_Init();
    GameRecord_Init();
    EconomyReport_ClearHistory();
    SurveyCoordination_Clear();
    AutoBulldozer_Clear();
    AutoRepair_Clear();
    AutoSupply_Clear();
    TaskClearZone_ClearRecords();
    TaskManageBuildings_ClearMineSiteRecords();
    TaskTowerChain_Clear();
    AutoScout_Clear();
    AutoUnits_AreaClear();
    AutoHistory_Clear();
    Follow_Clear();
    ControlGroups_Clear();
    FactoryRally_Clear();
    FogMemory_Clear();
    SentryFire_Clear();
    BehaviorDefaults_Init();
    IgnoredUnits_Clear();
    AiRescout_Init();
    AiStealth_Clear();
    AutoTransfer_Clear();
    FillOnArrival_Clear();
    BuildWait_Clear();
    ConstructorSeries_Clear();
    PathChain_Clear();
    SeriesCont_Clear();
    LineUnits_Clear();
    AutoRoadBridge_Clear();
    BuildingSets_ClearActive();
    Waypoints_ClearAll();
    ResearchBalance_Clear();
    ResearchMenu_ClearRespreadPending();
    ReportMenu_ClearState();
    /* the turn overview of an earlier game in this session must not show in a new one (item 57) */
    TurnSummary_Clear();
    LeadAlerts_Clear();

    TaskManager.Clear();

    AiPlayer_TerrainDistanceField.reset();

    for (int32_t unit_type = 0; unit_type < UNIT_END; ++unit_type) {
        UnitAttributes attributes;

        if (ResourceManager_GetUnitAttributes(unit_type, &attributes)) {
            Ai_DefinitionTurns[unit_type] = attributes.turns_to_build;
        }
    }

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        AiPlayer_Teams[team].Init(team);
    }
}

void Ai_FileLoad(SmartFileReader& file) {
    Ai_Init();

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            AiPlayer_Teams[team].FileLoad(file);
        }
    }
}

void Ai_FileSave(SmartFileWriter& file) {
    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            AiPlayer_Teams[team].FileSave(file);
        }
    }
}

void Ai_AddUnitToTrackerList(UnitInfo* unit) { TaskManager.EnqueueUnitForReactionCheck(*unit); }

void Ai_EnableAutoSurvey(UnitInfo* unit) {
    SmartPointer<Task> task(new (std::nothrow) TaskAutoSurvey(unit));

    TaskManager.AppendTask(*task);
}

void Ai_EnableAutoBulldozer(UnitInfo* unit) {
    SmartPointer<Task> task(new (std::nothrow) TaskAutoBulldozer(unit));

    TaskManager.AppendTask(*task);
}

void Ai_EnableAutoRepair(UnitInfo* unit) {
    SmartPointer<Task> task(new (std::nothrow) TaskAutoRepair(unit));

    TaskManager.AppendTask(*task);
}

void Ai_EnableAutoSupply(UnitInfo* unit) {
    SmartPointer<Task> task(new (std::nothrow) TaskAutoSupply(unit));

    TaskManager.AppendTask(*task);
}

bool Ai_IsDangerousLocation(UnitInfo* unit, Point destination, int32_t caution_level) {
    bool result;

    if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER && caution_level != CAUTION_LEVEL_NONE) {
        int16_t** damage_potential_map = AiPlayer_Teams[unit->team].GetDamagePotentialMap(unit, caution_level);
        int32_t unit_hits = unit->hits;

        if (caution_level == CAUTION_LEVEL_AVOID_ALL_DAMAGE) {
            unit_hits = 1;
        }

        if (damage_potential_map && damage_potential_map[destination.x][destination.y] >= unit_hits) {
            result = true;

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

void Ai_UpdateTerrainDistanceField(UnitInfo* unit) {
    if (AiPlayer_TerrainDistanceField) {
        if (unit->flags & STATIONARY) {
            if (unit->GetUnitType() == BRIDGE) {
                AiPlayer_TerrainDistanceField->OnTerrainChanged(Point(unit->grid_x, unit->grid_y),
                                                                SURFACE_TYPE_LAND | SURFACE_TYPE_WATER);
            }

            if (unit->GetUnitType() == WTRPLTFM) {
                AiPlayer_TerrainDistanceField->OnTerrainChanged(Point(unit->grid_x, unit->grid_y), SURFACE_TYPE_LAND);
            }

            if (unit->GetUnitType() != CNCT_4W && !(unit->flags & GROUND_COVER)) {
                AiPlayer_TerrainDistanceField->OnTerrainChanged(Point(unit->grid_x, unit->grid_y), SURFACE_TYPE_NONE);
            }
        }
    }

    if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER &&
        unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO) > 0) {
        AiPlayer_Teams[unit->team].AddMilitaryUnit(unit);
    }
}

void Ai_CheckEndTurn() {
    if (GameManager_PlayMode == PLAY_MODE_TURN_BASED) {
        if (GameManager_GameState == GAME_STATE_8_IN_GAME) {
            if (UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type == TEAM_TYPE_COMPUTER) {
                if (!UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].finished_turn) {
                    AiPlayer_Teams[GameManager_ActiveTurnTeam].CheckEndTurn();
                }
            }
        }

    } else {
        if (GameManager_GameState == GAME_STATE_9_END_TURN || GameManager_GameState == GAME_STATE_8_IN_GAME) {
            for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
                if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
                    if (!UnitsManager_TeamInfo[team].finished_turn) {
                        if (AiPlayer_Teams[team].CheckEndTurn()) {
                            return;
                        }
                    }
                }
            }

            if (GameManager_GameState == GAME_STATE_8_IN_GAME) {
                if (UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type == TEAM_TYPE_COMPUTER) {
                    if (UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].finished_turn) {
                        AILOG(log, "Error- had to force ENDTURN!");
                        GameManager_GameState = GAME_STATE_9_END_TURN;
                    }
                }
            }
        }
    }
}

void Ai_ClearTasksPendingFlags() {
    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        AiPlayer_Teams[team].ChangeTasksPendingFlag(false);
    }
}

#if !defined(NDEBUG)
/* Logs the end turn state of each computer team.
 */
static void Ai_LogEndTurnStates() {
    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            AiPlayer_Teams[team].LogEndTurnState();
        }
    }
}

/* Starts the count of end turn sweeps anew in a new turn.
 */
static void Ai_SyncEndTurnSweepCount() {
    if (Ai_EndTurnSweepCountedTurn != GameManager_TurnCounter) {
        Ai_EndTurnSweepCount = 0;
        Ai_EndTurnSweepCountedTurn = GameManager_TurnCounter;
    }
}

void Ai_CountEndTurnSweep() {
    Ai_SyncEndTurnSweepCount();

    ++Ai_EndTurnSweepCount;

    const bool is_end_turn_sweep_loop = Ai_EndTurnSweepCount == Ai_EndTurnSweepLimit && AiPlayer::IsDemoMode();

    if (is_end_turn_sweep_loop) {
        AILOG(log, "Sweep loop: {} end turn sweeps in turn {}, last pending event: {}.", Ai_EndTurnSweepCount,
              GameManager_TurnCounter, Ai_LastPendingEvent);

        Ai_LogEndTurnStates();
    }

    SDL_assert(!is_end_turn_sweep_loop);
}

void Ai_LogTurnTimeout() {
    Ai_SyncEndTurnSweepCount();

    AILOG(log, "Turn timer ran out after {} end turn sweeps, last pending event: {}.", Ai_EndTurnSweepCount,
          Ai_LastPendingEvent);

    Ai_LogEndTurnStates();
}
#endif /* !defined(NDEBUG) */

/* A member of a running strike holds out until its part is done, as the strike has weighed its losses.
 */
int32_t Ai_DetermineCautionLevel(UnitInfo* unit) {
    int32_t result;

    if ((unit->GetAiStateBits() & UnitInfo::AI_STATE_NO_RETREAT) || TaskAttack::IsStriking(unit)) {
        result = CAUTION_LEVEL_NONE;

    } else if (unit->GetTask()) {
        result = unit->GetTask()->GetCautionLevel(*unit);

    } else {
        result = CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE;
    }

    return result;
}

void Ai_RemoveUnit(UnitInfo* unit) {
    Point site;

    if (unit->flags & STATIONARY) {
        Rect bounds;
        int32_t surface_type;

        unit->GetBounds(&bounds);

        auto world = ResourceManager_GetActiveWorld();

        for (site.x = bounds.ulx; site.x < bounds.lrx; ++site.x) {
            for (site.y = bounds.uly; site.y < bounds.lry; ++site.y) {
                surface_type = world->GetSurfaceType(site.x, site.y);

                const auto units = Hash_MapHash[Point(site.x, site.y)];

                if (units) {
                    // the end node must be cached in case Hash_MapHash.Remove() deletes the list
                    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
                        if ((*it).GetUnitType() == BRIDGE) {
                            surface_type |= SURFACE_TYPE_LAND;
                        }

                        if ((*it).GetUnitType() == WTRPLTFM) {
                            surface_type = SURFACE_TYPE_LAND;
                        }

                        if ((*it).GetUnitType() != CNCT_4W &&
                            (((*it).flags & (GROUND_COVER | STATIONARY)) == STATIONARY)) {
                            surface_type = SURFACE_TYPE_NONE;
                            break;
                        }
                    }
                }

                if (AiPlayer_TerrainDistanceField) {
                    AiPlayer_TerrainDistanceField->OnTerrainChanged(site, surface_type);
                }
            }
        }
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
            AiPlayer_Teams[team].RemoveUnit(unit);
        }
    }

    TaskManager.RemoveDestroyedUnit(unit);
}

/* A unit was destroyed in combat; the computers note the loss on their kill zone maps.
 */
void Ai_UnitLost(UnitInfo* unit) {
    if (!(unit->flags & GROUND_COVER)) {
        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
                AiPlayer_Teams[team].UnitLost(unit);
            }
        }
    }
}

void Ai_UnitSpotted(UnitInfo* unit, uint16_t team) {
    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER && (unit->flags & SELECTABLE)) {
        AiPlayer_Teams[team].UnitSpotted(unit);

        AiStealth_UnitSpotted(unit, team);
    }

    TaskManager.AddSpottedUnit(unit);
}

// a unit was hit by an attacker its team does not see
void Ai_AttackerUnseen(UnitInfo* attacker, UnitInfo* target) {
    if (UnitsManager_TeamInfo[target->team].team_type == TEAM_TYPE_COMPUTER && (attacker->flags & SELECTABLE)) {
        AiPlayer_Teams[target->team].AttackerUnseen(attacker, Point(target->grid_x, target->grid_y));
    }
}

void Ai_UnitHidden(UnitInfo* unit, uint16_t team) {
    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER && (unit->flags & SELECTABLE)) {
        AiPlayer_Teams[team].UnitHidden(unit);
    }
}

void Ai_EvaluateAttackTargets(UnitInfo* unit) { TaskManager.CollectPotentialAttackTargets(unit); }

void Ai_CheckComputerReactions() { TaskManager.CheckComputerReactions(); }

void Ai_CheckMines(UnitInfo* unit) {
    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (unit->team != team && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER &&
            unit->IsVisibleToTeam(team)) {
            AiPlayer_Teams[team].FindMines(unit);
        }
    }
}

bool Ai_AreThereActiveCombatEffects() {
    bool result;

    if (UnitsManager_ParticleUnits.GetCount() > 0 || UnitsManager_PendingAttacks.GetCount() > 0) {
        result = true;

    } else {
        result = UnitsManager_CombatEffectsActive;
    }

    return result;
}

bool Ai_AreThereMovingUnits() {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetOrder() == ORDER_MOVE &&
            ((*it).GetOrderState() == ORDER_STATE_IN_PROGRESS || (*it).GetOrderState() == ORDER_STATE_IN_TRANSITION)) {
            return true;
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetOrder() == ORDER_MOVE &&
            ((*it).GetOrderState() == ORDER_STATE_IN_PROGRESS || (*it).GetOrderState() == ORDER_STATE_IN_TRANSITION)) {
            return true;
        }
    }

    return false;
}

void Ai_CheckReactions() {
    if (GameManager_PlayMode != PLAY_MODE_UNKNOWN) {
        if (Ai_AreThereActiveCombatEffects()) {
            Ai_AiReactionState = AI_REACTION_STATE_ANIMATIONS_ACTIVE;

        } else if (Ai_AiReactionState == AI_REACTION_STATE_ANIMATIONS_ACTIVE) {
            Ai_AiReactionState = AI_REACTION_STATE_PROCESSING;

            TaskManager.CheckComputerReactions();

        } else {
            if (Ai_AreThereMovingUnits()) {
                Ai_AiReactionState = AI_REACTION_STATE_PROCESSING;

            } else if (Ai_AiReactionState != AI_REACTION_STATE_IDLE) {
                Ai_AiReactionState = AI_REACTION_STATE_IDLE;

                TaskManager.CheckComputerReactions();

                return;
            }

            TaskManager.ExecuteReminders();
        }
    }
}

bool TaskManager_NeedToReserveRawMaterials(uint16_t team) {
    int32_t raw_materials = -10;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == team &&
            ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() == Unit::CargoType::CARGO_TYPE_RAW) {
            raw_materials += (*it).storage;

            if ((*it).GetUnitType() == ENGINEER) {
                raw_materials += -15;
            }

            if ((*it).GetUnitType() == CONSTRCT) {
                raw_materials += -30;
            }
        }
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team) {
            raw_materials -= Cargo_GetRawConsumptionRate((*it).GetUnitType(), 1);

            if (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() == Unit::CargoType::CARGO_TYPE_RAW) {
                raw_materials += (*it).storage;

                if ((*it).storage == (*it).GetBaseValues()->GetAttribute(ATTRIB_STORAGE)) {
                    return false;
                }
            }
        }
    }

    return raw_materials < 0;
}

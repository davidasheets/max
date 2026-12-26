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

#ifndef TASKRAID_HPP
#define TASKRAID_HPP

#include <map>

#include "smartlist.hpp"
#include "spottedunit.hpp"
#include "task.hpp"

enum TaskRaidKind : uint8_t {
    /* option A: 3 to 6 units hit a building no known tower covers from where they fire, then leave */
    TASK_RAID_BUILDING,
    /* option B: every unit in reach goes for a tower that creeps toward the team's base, or its builder */
    TASK_RAID_CREEP,
    /* the battery: 2 to 4 missile launchers and a spotter fire at a tower from squares no known tower covers, then go
     * on to the next one
     */
    TASK_RAID_BATTERY,
};

/* A small group with one target and a time limit. It does not own the record of its target: the attacks of the team may
 * go for the same one. It takes no new units, a target that needs more gets another raid.
 */
class TaskRaid : public Task {
    SmartPointer<SpottedUnit> target;
    SmartList<UnitInfo> units;
    std::map<uint32_t, int32_t> orders;
    /* where the units stood at their last order to move */
    std::map<uint32_t, Point> start_sites;
    int32_t orders_turn{-1};
    int32_t last_action_turn;
    int32_t end_turn;
    int32_t gather_turn{-1};
    TaskRaidKind kind;
    /* a raid waits outside the defense until its units are together */
    bool is_gathered;
    bool avoid_towers;
    bool has_hit{false};
    bool is_finished{false};

    [[nodiscard]] bool IsTargetLeft() const;
    [[nodiscard]] int32_t GetArmedCount(Point site, int32_t distance) const;
    [[nodiscard]] bool IsAtGatherSite(UnitInfo& unit) const;
    void CheckGathered();
    void OrderUnits();
    [[nodiscard]] bool HasSpotter() const;
    /* the battery: the next tower for the launchers that are left */
    bool TakeNextTarget();
    bool ExecuteSpotter(UnitInfo& unit);
    bool ExecuteLauncher(UnitInfo& unit);
    /* one turn on the way to a square within \p range of the target that no known tower covers */
    bool MoveToSite(UnitInfo& unit, int32_t range);
    void Finish();

public:
    TaskRaid(uint16_t team, SpottedUnit* target, TaskRaidKind kind, bool avoid_towers);
    ~TaskRaid();

    [[nodiscard]] TaskRaidKind GetKind() const { return kind; }
    [[nodiscard]] uint32_t GetTargetId() const { return target->GetUnitId(); }

    bool IsUnitTransferable(UnitInfo& unit);
    int32_t GetCautionLevel(UnitInfo& unit);
    std::string WriteStatusLog() const;
    Rect* GetBounds(Rect* bounds);
    uint8_t GetType() const;
    /* the battery: the launcher is in its place and no enemy unit can destroy it there */
    [[nodiscard]] bool HoldsSite(UnitInfo& unit) const;
    void AddUnit(UnitInfo& unit);
    void BeginTurn();
    void EndTurn();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

/* The options A to E against a player behind many towers (docs/plans/human-fortress-attacks.md), see aifortress.hpp for
 * their rules. All of them do nothing for a team that sets none of their test switches.
 */

/* forgets what the options know of the team: a new or loaded game */
void AiFortress_Reset(uint16_t team);
/* once a turn, before the team makes its attacks: raids, strikes, the kind of the enemy and the risk of the turn */
void AiFortress_BeginTurn(uint16_t team);
/* the unit stays where it would retreat: its group went in, or it defends its base in an even fight */
[[nodiscard]] bool AiFortress_HoldsPosition(UnitInfo* unit);
/* the missile launchers the team has and those its plants build */
[[nodiscard]] int32_t AiFortress_CountLaunchers(uint16_t team);
/* for the test metrics: the attacker hit the target, which has 0 hits left when it was destroyed */
void AiFortress_RecordHit(UnitInfo* attacker, const UnitInfo* target);
/* E: a worse exchange is acceptable this turn */
[[nodiscard]] bool AiFortress_IsRiskActive(uint16_t team);
/* E: a group of \p value goes in at the worse exchange; false when the groups that did take 40% of the army already */
[[nodiscard]] bool AiFortress_TakeRisk(uint16_t team, int32_t value);
/* D: percent on the weight of a unit type, 100 without a fortress */
[[nodiscard]] int32_t AiFortress_GetUnitWeight(uint16_t team, ResourceID unit_type);
/* D: the team has enough units of the type for now */
/* the team builds an army against a fortress (test switch siege_army) */
[[nodiscard]] bool AiFortress_IsSiegeArmy(uint16_t team);
[[nodiscard]] bool AiFortress_IsUnitCapped(uint16_t team, ResourceID unit_type);
/* D: percent on the research weight of a topic, 100 without a fortress */
[[nodiscard]] int32_t AiFortress_GetResearchWeight(uint16_t team, int32_t research_topic);

#endif /* TASKRAID_HPP */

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

#ifndef TASKATTACK_HPP
#define TASKATTACK_HPP

#include <vector>

#include "spottedunit.hpp"
#include "taskkillunit.hpp"
#include "tasksupportattack.hpp"

struct AiForceEntry;

enum {
    ATTACK_STATE_INIT = 0x0,
    ATTACK_STATE_WAIT = 0x1,
    ATTACK_STATE_GATHER_FORCES = 0x2,
    ATTACK_STATE_ADVANCE = 0x3,
    ATTACK_STATE_ADVANCE_USING_TRANSPORT = 0x4,
    ATTACK_STATE_NORMAL_SEARCH = 0x5,
    ATTACK_STATE_BOLD_SEARCH = 0x6,
    ATTACK_STATE_ATTACK = 0x7,
};

class TaskAttack : public Task {
    uint16_t target_team;
    uint8_t op_state;
    SmartList<TaskKillUnit> primary_targets;
    SmartList<TaskKillUnit> secondary_targets;
    SmartPointer<TaskKillUnit> kill_unit_task;
    SmartPointer<TaskSupportAttack> support_attack_task;
    SmartPointer<UnitInfo> leader;
    SmartPointer<Task> leader_task;
    uint32_t access_flags;
    SmartPointer<UnitInfo> recon_unit;
    SmartObjectArray<ResourceID> managed_unit_types;
    bool attack_zone_reached;
    /* units this attack gave back this turn because they cannot attack its target: not taken again before the next turn
     * (the original took a spotter that could not reach the target back at once, gave it back, and so on all turn) */
    std::vector<SmartPointer<UnitInfo>> released_units;
    int32_t released_turn{-1};
    /* the turn this attack last swapped its spotter: at most once a turn, two attacks swapped their spotters back and
     * forth without end when each one's spotter was nearer the other's target */
    int32_t exchange_turn{-1};
    /* the AI economy values Attack margin and Attack gathering: whether the current hold was counted already (one
     * count for each hold, not for each check), the turn the attack entered GATHER_FORCES and whether gathering was
     * given up after 5 turns */
    bool margin_held{false};
    bool gather_held{false};
    bool gather_waived{false};
    int32_t gather_start_turn{-1};
    int32_t recon_hold_start_turn{-1};
    // the defenders' fire on the current target, summed once per turn and target
    const SpottedUnit* fire_target{nullptr};
    int32_t fire_turn{-1};
    int32_t defenders_fire{0};
    /* the decision of the group (test switches group_decision and risk_budget), made once a turn and target: whether it
     * goes in, and whether enough of it is together to do so
     */
    int32_t decision_turn{-1};
    uint32_t decision_target{UINT32_MAX};
    bool is_decision_go{false};
    bool is_committed{false};
    bool is_risk_taken{false};
    int32_t risk_turn{-1};
    /* the turn the group last changed its target by the decision: at most once a turn */
    int32_t target_turn{-1};
    /* the test metrics of attacks (item 217): the zone reach and the ending are counted once */
    bool reach_recorded{false};
    bool end_recorded{false};

    void RecordReach();
    void RecordEnd(int32_t event);

    [[nodiscard]] bool IsGroupDeciding() const;
    [[nodiscard]] std::vector<AiForceEntry> GetForceNear(Point site, int32_t distance, int32_t* armed_count);
    [[nodiscard]] float GetTargetExchange(const std::vector<AiForceEntry>& force, const SpottedUnit& target,
                                          float* required, bool is_risk, bool is_going) const;
    void DecideGroup();
    bool ChooseGroupTarget(TaskKillUnit* previous);
    [[nodiscard]] int32_t GetFireShare(UnitInfo* unit);
    [[nodiscard]] bool IsLeaderStuck(UnitInfo* unit);

    int32_t GetAttackMargin() const;
    bool IsUnitInAssaultRange(UnitInfo* unit);
    bool IsGatherShareReached();
    bool IsSiegeAttack();

    void ReleaseThisTurn(UnitInfo* unit);
    bool EvaluateLandAttack();
    void Finish();
    bool PruneDeadTargets();
    bool RequestReconUnit(ResourceID unit_type, int32_t safe_distance);
    bool FindReconUnit(ResourceID unit_type, int32_t safe_distance);
    bool IsReconUnitUsable(UnitInfo* unit);
    bool IsWithinAttackRange(SpottedUnit* target, Point position);
    void GetSafeDistances(int32_t* safe_distance_air, int32_t* safe_distance_ground);
    void UpdateReconUnit();
    void ChooseFirstTarget();
    void CopyTargets(TaskAttack* other);
    bool IsTargetGroupInSight();
    bool IsThereTimeToPrepare();
    bool MoveUnit(Task* task, UnitInfo* unit, Point site, int32_t caution_level);
    Point FindClosestDirectRoute(UnitInfo* unit, int32_t caution_level);
    bool MoveReconUnit(int32_t caution_level);
    bool IsAttackUnderControl();
    bool PlanMoveForReconUnit();
    bool IsViableLeader(UnitInfo* unit);
    Point GetLeaderDestination();
    void FindNewSiteForUnit(UnitInfo* unit);
    bool MoveUnits();
    bool IsAnyTargetInRange();
    bool IsReconUnitAvailable();
    void EvaluateAttackReadiness();
    bool IsDefenderDangerous(SpottedUnit* spotted_unit);
    void RemoveTask(TaskKillUnit* task);
    void AssessEnemyUnits();
    void HandOverUnit(UnitInfo& unit, TaskKillUnit& task);
    void AddTargetsWithinReach(SmartList<UnitInfo>& units);

public:
    bool IsReleasedThisTurn(UnitInfo* unit) const;
    /* the attack has units under a leader (test metrics, item 217) */
    [[nodiscard]] bool HasLeader() const { return leader != nullptr; }
    TaskAttack(SpottedUnit* spotted_unit, uint16_t task_priority);
    ~TaskAttack();

    /* Keeps the units of a kill task whose target was destroyed for the targets they can strike this turn.
     */
    void PressOn(TaskKillUnit& task);

    bool IsUnitUsable(UnitInfo& unit);
    int32_t GetCautionLevel(UnitInfo& unit);
    uint16_t GetPriority() const;
    std::string WriteStatusLog() const;
    Rect* GetBounds(Rect* bounds);
    uint8_t GetType() const;
    bool IsNeeded();
    void AddUnit(UnitInfo& unit);
    void Init();
    void BeginTurn();
    void ChildComplete(Task* task);
    void EndTurn();
    bool ExchangeOperator(UnitInfo& unit);
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
    void EventTargetLost(SpottedUnit& target);

    UnitInfo* DetermineLeader();
    bool MoveCombatUnit(Task* task, UnitInfo* unit);
    int32_t GetHighestScan();
    bool IsDestinationReached(UnitInfo* unit);
    uint32_t GetAccessFlags() const;
    bool IsExecutionPhase();
    bool HasLocalForceSuperiority();
    /* the group decided to go in and the unit is with it: it does not turn back on its own */
    [[nodiscard]] bool IsUnitCommitted(UnitInfo* unit);
    bool HasActualLocalSuperiority();
    std::vector<AiForceEntry> GetGroupForce(int32_t* armed_count = nullptr, bool* has_spotter = nullptr);

    /* Sums the build cost of the units in the attack's kill tasks.
     */
    int32_t GetUnitValue();

    /* Sums the attack times rounds of the armed enemies that cover the current target.
     */
    int32_t GetDefendersFire();
    int32_t CountDefendersFire(SpottedUnit& target) const;

    bool IsCurrentTarget(const TaskKillUnit* task) const;
    TaskKillUnit* GetFinisherTask() const;

    /* the line of this attack in the attack census of the AI log, changes nothing in the attack */
    std::string GetCensus();
};

#endif /* TASKATTACK_HPP */

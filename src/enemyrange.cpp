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
#include "enemyrange.hpp"

#include <cstdint>
#include <set>
#include <vector>

#include "access.hpp"
#include "game_manager.hpp"
#include "ticktimer.hpp"
#include "units_manager.hpp"

namespace {

/* the cached answers are no older than this many milliseconds */
constexpr uint64_t EnemyRange_CacheTime{250};

struct EnemyRange_Cache {
    bool valid{false};
    uint16_t team{0};
    int32_t turn{-1};
    uint16_t selected_id{0xFFFF};
    uint64_t time{0};
    std::set<uint16_t> threatened;
    std::set<uint16_t> threatened_by_selected;
    /* threatened, but no enemy that can fire at the unit belongs to a team that sees it now */
    std::set<uint16_t> threatened_hidden;
    std::vector<SmartPointer<UnitInfo>> enemies;
};

EnemyRange_Cache EnemyRange_State;

/* an enemy that is on the map and can shoot at all, for units of \p team */
bool EnemyRange_IsActiveEnemy(UnitInfo* enemy, uint16_t team) {
    return enemy->team != team && enemy->IsVisibleToTeam(team) && enemy->hits > 0 &&
           enemy->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0 && !enemy->IsDisabled() &&
           enemy->GetOrder() != ORDER_IDLE;
}

bool EnemyRange_IsCandidate(UnitInfo* unit) {
    return unit->hits > 0 && !(unit->flags & GROUND_COVER) && unit->GetOrder() != ORDER_IDLE;
}

bool EnemyRange_CanFireAtSquare(UnitInfo* enemy, UnitInfo* unit, Point square) {
    return EnemyRange_CanFireAtSquare(enemy, unit, unit->flags, square);
}

bool EnemyRange_CanFireAtChecked(UnitInfo* enemy, UnitInfo* unit) {
    const int32_t size = (unit->flags & BUILDING) ? 2 : 1;

    for (int32_t dx = 0; dx < size; ++dx) {
        for (int32_t dy = 0; dy < size; ++dy) {
            if (EnemyRange_CanFireAtSquare(enemy, unit, Point(unit->grid_x + dx, unit->grid_y + dy))) {
                return true;
            }
        }
    }

    return false;
}

template <typename Function>
void EnemyRange_ForEachUnit(Function function) {
    for (auto* list : {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            function(it->Get());
        }
    }
}

void EnemyRange_Refresh(uint16_t team) {
    UnitInfo* const selected = GameManager_SelectedUnit.Get();
    const uint16_t selected_id = selected ? selected->GetId() : 0xFFFF;
    const uint64_t time = TickTimer_GetGameTime();

    if (EnemyRange_State.valid && EnemyRange_State.team == team && EnemyRange_State.turn == GameManager_TurnCounter &&
        EnemyRange_State.selected_id == selected_id && time - EnemyRange_State.time < EnemyRange_CacheTime) {
        return;
    }

    EnemyRange_State.valid = true;
    EnemyRange_State.team = team;
    EnemyRange_State.turn = GameManager_TurnCounter;
    EnemyRange_State.selected_id = selected_id;
    EnemyRange_State.time = time;
    EnemyRange_State.threatened.clear();
    EnemyRange_State.threatened_by_selected.clear();
    EnemyRange_State.threatened_hidden.clear();

    EnemyRange_State.enemies.clear();

    EnemyRange_ForEachUnit([&](UnitInfo* unit) {
        if (EnemyRange_IsActiveEnemy(unit, team)) {
            EnemyRange_State.enemies.emplace_back(unit);
        }
    });

    const auto& enemies = EnemyRange_State.enemies;

    const bool selected_is_enemy = selected && EnemyRange_IsActiveEnemy(selected, team);

    if (enemies.empty() && !selected_is_enemy) {
        return;
    }

    EnemyRange_ForEachUnit([&](UnitInfo* unit) {
        if (unit->team != team || !EnemyRange_IsCandidate(unit)) {
            return;
        }

        bool is_threatened = false;
        bool is_seen = false;

        for (const auto& enemy : enemies) {
            if (EnemyRange_CanFireAtChecked(enemy.Get(), unit)) {
                is_threatened = true;

                if (unit->IsVisibleToTeam(enemy->team)) {
                    is_seen = true;

                    break;
                }
            }
        }

        if (is_threatened) {
            EnemyRange_State.threatened.insert(unit->GetId());

            if (!is_seen) {
                EnemyRange_State.threatened_hidden.insert(unit->GetId());
            }
        }

        if (selected_is_enemy && EnemyRange_CanFireAtChecked(selected, unit)) {
            EnemyRange_State.threatened_by_selected.insert(unit->GetId());
        }
    });
}

}  // namespace

bool EnemyRange_CanFireAtSquare(UnitInfo* enemy, UnitInfo* unit, uint32_t unit_flags, Point square) {
    ResourceID unit_type = unit->GetUnitType();

    /* a builder at work */
    if ((unit_type == LRGTAPE || unit_type == SMLTAPE) && unit->GetParent()) {
        unit_type = unit->GetParent()->GetUnitType();
    }

    const bool is_valid_target =
        ((enemy->flags & MOBILE_AIR_UNIT) && !(enemy->flags & HOVERING))
            /* aircraft in flight, as AccessMap::ProcessDangers sees them */
            ? Access_IsValidAttackTargetType(enemy->GetUnitType(), unit->GetUnitType())
            : Access_IsValidAttackTarget(enemy->GetUnitType(), enemy->flags, unit_type, unit_flags, square);

    return is_valid_target &&
           Access_IsWithinAttackRange(enemy, square.x, square.y, enemy->GetBaseValues()->GetAttribute(ATTRIB_RANGE));
}

bool EnemyRange_IsKnownArmedEnemy(UnitInfo* enemy, uint16_t team) { return EnemyRange_IsActiveEnemy(enemy, team); }

bool EnemyRange_CanFireAt(UnitInfo* enemy, UnitInfo* unit) {
    return enemy && unit && EnemyRange_IsActiveEnemy(enemy, unit->team) && EnemyRange_IsCandidate(unit) &&
           EnemyRange_CanFireAtChecked(enemy, unit);
}

bool EnemyRange_IsThreatened(UnitInfo* unit) {
    EnemyRange_Refresh(unit->team);

    return EnemyRange_State.threatened.contains(unit->GetId());
}

bool EnemyRange_IsSquareThreatened(UnitInfo* unit, Point square) {
    EnemyRange_Refresh(unit->team);

    const int32_t size = (unit->flags & BUILDING) ? 2 : 1;

    for (const auto& enemy : EnemyRange_State.enemies) {
        if (enemy->hits <= 0) {
            continue;
        }

        for (int32_t dx = 0; dx < size; ++dx) {
            for (int32_t dy = 0; dy < size; ++dy) {
                if (EnemyRange_CanFireAtSquare(enemy.Get(), unit, Point(square.x + dx, square.y + dy))) {
                    return true;
                }
            }
        }
    }

    return false;
}

bool EnemyRange_IsThreatenedHidden(UnitInfo* unit) {
    EnemyRange_Refresh(unit->team);

    return EnemyRange_State.threatened_hidden.contains(unit->GetId());
}

bool EnemyRange_IsThreatenedBySelected(UnitInfo* unit) {
    EnemyRange_Refresh(unit->team);

    return EnemyRange_State.threatened_by_selected.contains(unit->GetId());
}

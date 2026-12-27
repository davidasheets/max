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
#include "whynot.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>

#include "access.hpp"
#include "enums.hpp"
#include "order_gate.hpp"
#include "resource_manager.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "unitvalues.hpp"

int32_t WhyNot_GetMissingRange(UnitInfo* unit, Point square, int32_t range) {
    const int32_t limit = ResourceManager_MapSize.x + ResourceManager_MapSize.y;
    int32_t missing = 0;

    while (missing < limit && !Access_IsWithinAttackRange(unit, square.x, square.y, range + missing)) {
        ++missing;
    }

    return missing;
}

static WhyNotReason WhyNot_GetCannotHit(const UnitInfo* target) {
    WhyNotReason result;

    if ((target->flags & MOBILE_AIR_UNIT) && (target->flags & HOVERING)) {
        result = WHY_NOT_CANNOT_HIT_AIR;

    } else if (target->GetUnitType() == SUBMARNE) {
        result = WHY_NOT_CANNOT_HIT_SUBMARINE;

    } else if ((target->flags & MOBILE_SEA_UNIT) && !(target->flags & MOBILE_LAND_UNIT)) {
        result = WHY_NOT_CANNOT_HIT_SHIP;

    } else {
        result = WHY_NOT_CANNOT_HIT_LAND;
    }

    return result;
}

WhyNotReason WhyNot_GetSurfaceReason(uint8_t wanted, uint8_t surface) {
    WhyNotReason result;

    if (wanted & surface) {
        result = WHY_NOT_OCCUPIED;

    } else if (surface & SURFACE_TYPE_WATER) {
        result = WHY_NOT_WATER;

    } else if ((surface & SURFACE_TYPE_LAND) && (wanted & SURFACE_TYPE_WATER)) {
        result = WHY_NOT_LAND;

    } else {
        result = WHY_NOT_BLOCKED;
    }

    return result;
}

/* the unit cannot drive to the square, which it was found not to be accessible for */
static WhyNotInfo WhyNot_GetMoveReason(UnitInfo* unit, uint16_t team, Point square) {
    if (Access_GetEnemyUnit(team, square.x, square.y, SELECTABLE)) {
        return {WHY_NOT_OCCUPIED};
    }

    return {WhyNot_GetSurfaceReason(ResourceManager_GetUnit(unit->GetUnitType()).GetLandType(),
                                    Access_GetModifiedSurfaceType(square.x, square.y))};
}

static WhyNotInfo WhyNot_GetBuilderReason(UnitInfo* unit, Point square, Point line_start) {
    if (unit->GetOrderState() == ORDER_STATE_UNIT_READY) {
        return {WHY_NOT_NEXT_TO_BUILDING};
    }

    if (unit->GetOrderState() != ORDER_STATE_SELECT_SITE) {
        return {};
    }

    if (unit->GetUnitType() == ENGINEER) {
        if (square.x != line_start.x && square.y != line_start.y) {
            return {WHY_NOT_STRAIGHT_LINE};
        }

    } else if (std::abs(square.x - unit->grid_x) > 1 || std::abs(square.y - unit->grid_y) > 1) {
        return {WHY_NOT_NEXT_TO_BUILDER};
    }

    return {WHY_NOT_CANNOT_BUILD};
}

/* \p unit wants to fire at \p target on the square; WHY_NOT_NONE if it can, or can drive into range */
static WhyNotInfo WhyNot_GetAttackReason(UnitInfo* unit, UnitInfo* target, Point square) {
    if (unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) == 0) {
        if ((unit->flags & STATIONARY) || unit->GetUnitType() == COMMANDO) {
            return {};
        }

        return {WHY_NOT_UNARMED};
    }

    if (target && !Access_IsValidAttackTarget(unit, target, square)) {
        return {WhyNot_GetCannotHit(target)};
    }

    if (unit->ammo == 0) {
        return {WHY_NOT_NO_AMMO};
    }

    if (unit->targeting_mode && unit->shots == 0) {
        return {WHY_NOT_NO_SHOTS};
    }

    if (unit->targeting_mode || (unit->flags & STATIONARY)) {
        const int32_t missing =
            WhyNot_GetMissingRange(unit, square, unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE));

        if (missing > 0) {
            return {WHY_NOT_OUT_OF_RANGE, missing};
        }
    }

    return {};
}

WhyNotInfo WhyNot_Get(UnitInfo* unit, uint16_t team, Point square, Point line_start) {
    if (!unit || unit->team != team || square.x < 0 || square.y < 0 || square.x >= ResourceManager_MapSize.x ||
        square.y >= ResourceManager_MapSize.y) {
        return {};
    }

    if (unit->IsDisabled()) {
        return {WHY_NOT_DISABLED};
    }

    if (!OrderGate_Admit(unit, ORDER_ISSUER_PLAYER, team)) {
        return {};
    }

    if ((unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING) &&
        (unit->flags & MOBILE_LAND_UNIT)) {
        return WhyNot_GetBuilderReason(unit, square, line_start);
    }

    if (unit->GetOrder() == ORDER_IDLE && !(unit->flags & STATIONARY)) {
        /* a unit in a building or transport leaves onto a square next to it */
        return {WHY_NOT_NEXT_TO_BUILDING};
    }

    UnitInfo* target = Access_GetEnemyUnit(team, square.x, square.y, SELECTABLE);

    if (target && ((target->flags & GROUND_COVER) && target->GetUnitType() != LANDMINE &&
                   target->GetUnitType() != SEAMINE)) {
        target = nullptr;
    }

    if (unit->targeting_mode || target) {
        if (!target) {
            target = Access_GetTeamUnit(square.x, square.y, team, SELECTABLE);
        }

        const WhyNotInfo info = WhyNot_GetAttackReason(unit, target, square);

        if (info.reason != WHY_NOT_NONE || unit->targeting_mode) {
            return info;
        }
    }

    if (unit->enter_mode) {
        return {WHY_NOT_NOTHING_TO_ENTER};
    }

    if ((unit->flags & STATIONARY) || !(unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT))) {
        return {};
    }

    if (unit->GetOrder() == ORDER_CLEAR) {
        return {WHY_NOT_CLEARING};
    }

    if (unit->GetOrder() != ORDER_AWAIT && unit->GetOrder() != ORDER_SENTRY && unit->GetOrder() != ORDER_MOVE) {
        return {};
    }

    return WhyNot_GetMoveReason(unit, team, square);
}

std::string WhyNot_GetText(const WhyNotInfo& info) {
    switch (info.reason) {
        case WHY_NOT_DISABLED:
            return _(dfa4);
        case WHY_NOT_NO_SHOTS:
            return _(dfa5);
        case WHY_NOT_NO_AMMO:
            return _(dfa6);
        case WHY_NOT_OUT_OF_RANGE: {
            char text[100];

            SDL_snprintf(text, sizeof(text), _(dfa7), info.amount);

            return text;
        }
        case WHY_NOT_CANNOT_HIT_AIR:
            return _(dfa8);
        case WHY_NOT_CANNOT_HIT_SUBMARINE:
            return _(dfa9);
        case WHY_NOT_CANNOT_HIT_SHIP:
            return _(dfaa);
        case WHY_NOT_CANNOT_HIT_LAND:
            return _(dfab);
        case WHY_NOT_UNARMED:
            return _(dfac);
        case WHY_NOT_WATER:
            return _(dfad);
        case WHY_NOT_LAND:
            return _(dfae);
        case WHY_NOT_BLOCKED:
            return _(dfaf);
        case WHY_NOT_OCCUPIED:
            return _(dfb0);
        case WHY_NOT_CLEARING:
            return _(dfb1);
        case WHY_NOT_NOTHING_TO_ENTER:
            return _(dfb2);
        case WHY_NOT_NEXT_TO_BUILDER:
            return _(dfb3);
        case WHY_NOT_STRAIGHT_LINE:
            return _(dfb4);
        case WHY_NOT_CANNOT_BUILD:
            return _(dfb5);
        case WHY_NOT_NEXT_TO_BUILDING:
            return _(dfb6);
        default:
            return {};
    }
}

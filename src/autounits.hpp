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

#ifndef AUTOUNITS_HPP
#define AUTOUNITS_HPP

#include <cstdint>

#include "point.hpp"
#include "resourcetable.hpp"

class UnitInfo;
class TransporterMap;

/* What the auto units of human players (auto survey, auto bulldozers, later auto follow, repair and supply) have in
 * common: they keep out of the fire of known enemies when the preference "auto_units_avoid_danger" is on.
 */

/* the unit is on auto survey or auto bulldozer; new kinds of auto units are added here */
[[nodiscard]] bool AutoUnits_IsAuto(const UnitInfo* unit);

/* the preference "auto_units_avoid_danger" is on */
[[nodiscard]] bool AutoUnits_IsAvoidDangerOn();

/* the unit belongs to a human team, avoidance is on and the unit is an auto unit: its moves avoid enemy fire */
[[nodiscard]] bool AutoUnits_AvoidsDanger(const UnitInfo* unit);

/* the caution level of the path of a move of the unit: all damage is avoided by auto units of human teams that do not
 * stand in enemy fire, no other path avoids anything
 */
[[nodiscard]] uint8_t AutoUnits_GetPathCautionLevel(UnitInfo* unit);

/* the caution level the auto units of \p team use to look for targets they can reach: all damage is avoided, except
 * for human teams with the preference off, where nothing is
 */
[[nodiscard]] uint8_t AutoUnits_GetCautionLevel(uint16_t team);

/* A unit that avoids danger and stands where a known enemy can fire at it moves to the nearest square it can reach
 * that is out of fire. True if a move was ordered; false if the unit is safe, cannot move, no safe square is in
 * reach, or the same move was tried from this square in this turn already.
 */
bool AutoUnits_LeaveDanger(UnitInfo* unit);

/* An auto unit with empty cargo takes raw material from the nearest complex of its team that has some and is in
 * reach, as the player's fill button does: the unit drives there or transfers right away. The complex search of
 * \p blocked_turn is skipped for the turn it was set in, so an unreachable supply is looked for again next turn.
 * \p access_type is the unit class the reachable squares are searched for, \p label names the unit in the ai log.
 * True if a transfer or a drive to a complex was ordered.
 */
bool AutoUnits_RefillFromComplex(UnitInfo* unit, int32_t& blocked_turn, ResourceID access_type, const char* label);

#endif /* AUTOUNITS_HPP */

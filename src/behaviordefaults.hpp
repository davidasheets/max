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

#ifndef BEHAVIORDEFAULTS_HPP
#define BEHAVIORDEFAULTS_HPP

#include <cstdint>
#include <string>

#include "resourcetable.hpp"

class UnitInfo;

/* Item 229: the mode a newly made unit of a type starts in, chosen per player team in the Behavior panel of the top
 * bar. A unit made by a factory or a builder of a human player is marked when it is made and gets the mode of its type
 * the first time it waits for orders on the map (after it left the factory, or when the new turret has unfolded).
 * Captured units are not made and get nothing. Without a choice a unit starts as it always did: turrets on sentry
 * against units (Wait takes a new turret off sentry), the other kinds waiting for orders. The rules that switch a mode
 * off still win: an auto mode whose rule is off is not applied, a turret against buildings without the rules for it
 * stands on sentry against units. Never in network games (the mode would be set on one computer only).
 *
 * The defaults are kept in the save (extension "behavior_defaults", with the units still waiting for theirs) and, for
 * new games, in the setting "behavior_defaults" (the last ones chosen).
 */

enum BehaviorKind : int32_t {
    BEHAVIOR_REPAIR,
    BEHAVIOR_BULLDOZER,
    BEHAVIOR_SUPPLY,
    BEHAVIOR_SURVEYOR,
    BEHAVIOR_SCOUT,
    BEHAVIOR_AWAC,
    BEHAVIOR_FASTBOAT,
    BEHAVIOR_GUN_TURRET,
    BEHAVIOR_ANTI_AIR,
    BEHAVIOR_MISSILE_TURRET,
    BEHAVIOR_ARTILLERY_TURRET,
    BEHAVIOR_ATTACK_PLANE, /* item 300: ground attack planes, sentry modes like the turrets, waiting by default */
    BEHAVIOR_KIND_COUNT
};

/* the modes; which of them a kind has, see BehaviorDefaults_GetModes() */
enum BehaviorMode : int32_t {
    BEHAVIOR_MODE_WAIT = 0,
    BEHAVIOR_MODE_AUTO = 1,
    BEHAVIOR_MODE_REPAIR = 2,
    BEHAVIOR_MODE_UPGRADE = 3,
    BEHAVIOR_MODE_REPAIR_UPGRADE = 4,
    BEHAVIOR_MODE_SENTRY_UNITS = 5,
    BEHAVIOR_MODE_SENTRY_BUILDINGS = 6,
    BEHAVIOR_MODE_SENTRY_BOTH = 7,
    BEHAVIOR_MODE_COUNT
};

/* the panel and the defaults are in use (not in network games) */
[[nodiscard]] bool BehaviorDefaults_IsAvailable();

[[nodiscard]] ResourceID BehaviorDefaults_GetUnitType(BehaviorKind kind);
[[nodiscard]] const char* BehaviorDefaults_GetKindName(BehaviorKind kind);
[[nodiscard]] const char* BehaviorDefaults_GetModeName(BehaviorMode mode);

/* the modes of \p kind that can be chosen now (the rules that are off take theirs away), Wait first; returns the
 * count written to \p modes (at most BEHAVIOR_MODE_COUNT)
 */
int32_t BehaviorDefaults_GetModes(BehaviorKind kind, BehaviorMode* modes);

[[nodiscard]] BehaviorMode BehaviorDefaults_GetMode(uint16_t team, BehaviorKind kind);

/* sets the default of \p kind for \p team and keeps the defaults of the team as the last chosen (settings.json) */
void BehaviorDefaults_SetMode(uint16_t team, BehaviorKind kind, BehaviorMode mode);

/* item 234: gives the default of \p kind for \p team to every unit of the kind the team has on the map now (Shift on
 * the Behavior panel); units in a factory, a depot or a transport, or still waiting for their default, are left alone
 * (they get the default when they come out). Returns the number of units changed.
 */
int32_t BehaviorDefaults_ApplyToAll(uint16_t team, BehaviorKind kind);

/* a factory or a builder made \p unit: it gets the default of its type when it first waits for orders */
void BehaviorDefaults_MarkNew(UnitInfo* unit);

/* \p unit changed team before it entered service: captured units do not get a pending default */
void BehaviorDefaults_Unmark(const UnitInfo* unit);

/* \p unit is still marked to receive its default mode when it first waits on the map */
[[nodiscard]] bool BehaviorDefaults_IsPending(const UnitInfo* unit);

/* \p unit waits for orders: a marked unit gets the default of its type now */
void BehaviorDefaults_ApplyIfPending(UnitInfo* unit);

/* item 255: a player turret whose attack is over resets to its turret type's current Behavior panel default */
[[nodiscard]] bool BehaviorDefaults_ApplyTurretDefault(UnitInfo* unit);

/* a new game: every team starts from the last defaults chosen, no unit waits */
void BehaviorDefaults_Init();

[[nodiscard]] std::string BehaviorDefaults_SaveState();
void BehaviorDefaults_LoadState(const std::string& text);

#endif /* BEHAVIORDEFAULTS_HPP */

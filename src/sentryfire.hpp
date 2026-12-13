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

#ifndef SENTRYFIRE_HPP
#define SENTRYFIRE_HPP

#include <cstdint>
#include <string>

class UnitInfo;

/* Turrets and units on sentry (items 144 to 147), for the units of human players only.
 *
 * 144, rule "turrets_abort_attack": a turret that attacked a unit or building stays in ORDER_MOVE_TO_ATTACK, locked on
 * its target (UnitsManager_PursueEnemy), until the target is destroyed, gone out of range or sight, or the turret has
 * no ammunition left. With the rule on such a turret has a Stop button, it ends the attack with the orders the Sentry
 * and Stop buttons use (they go out to the other players of a network game like a click does) and the turret is back
 * on sentry when it was on sentry before the attack (UnitInfo::attack_from_sentry) or when the preference
 * "auto_sentry_turrets" is on, else it waits for orders.
 *
 * 145 and 146, rules "turrets_target_buildings" and "units_target_buildings": when the player ends the turn
 * (GameManager_RefreshOrders), every turret (145) or mobile land or sea unit (146) on sentry that has shots left
 * attacks one target in range, with the order of a click on the target (GameManager_OrderAttack), so the shots are
 * shown and counted like the player's own: an enemy unit if there is one in range, else an enemy building by the
 * priorities of sentrytargets.hpp. The unit goes on shooting as long as it has shots, the target is alive and in
 * sight, then it is back on sentry (UnitInfo::sentry_fire, UnitsManager_ReturnTurretToSentry). Units do not move for
 * it, only targets in range from where they stand count. The end of the turn waits for the shots
 * (SentryFire_IsPending). The orders act on the computer of the player only (the choice depends on what the player
 * sees now), so both rules are off in network games.
 *
 * 147, rule "building_attack_button": the units that can attack buildings have a BLD ATK button next to Sentry, and
 * only units on sentry that were put there by it (UnitInfo::sentry_buildings, saved in the extension
 * "sentry_buildings") take part in 145 and 146; the Sentry button is then the original sentry. A new order of the
 * player clears the mode. The button is there only while 145 (turrets) or 146 (units) is on.
 */

/* Rules 145, 146 and 147 are not used in network games. */
[[nodiscard]] bool SentryFire_IsAvailable();

/* The unit is a turret that has been ordered to attack and waits for the target to be gone: it gets a Stop button
 * (rule 144, the unit is the player's)
 */
[[nodiscard]] bool SentryFire_IsStopAvailable(const UnitInfo* unit);

/* The Stop button: ends the attack of the turret, see above. */
void SentryFire_StopAttack(UnitInfo* unit);

/* The unit can attack buildings (a gun, artillery or missile turret, a land or sea unit with a weapon for ground
 * targets, not an anti-aircraft unit).
 */
[[nodiscard]] bool SentryFire_CanAttackBuildings(const UnitInfo* unit);

/* The unit has a BLD ATK button (rule 147, and the rule 145 or 146 of its kind is on). */
[[nodiscard]] bool SentryFire_IsBuildingButtonAvailable(const UnitInfo* unit);

/* The unit stands on sentry in the BLD ATK mode (and that mode is in use: rule 147 is on). */
[[nodiscard]] bool SentryFire_IsBuildingMode(const UnitInfo* unit);

/* The BLD ATK button: puts the unit on sentry in that mode, or takes it off sentry when it is in it. */
void SentryFire_BuildingButtonClick(UnitInfo* unit);

/* The Sentry button of a unit that has the BLD ATK button: true when the click only ended the BLD ATK mode (the unit
 * stays on sentry), false when the order of the button is to be given (the mode is cleared).
 */
[[nodiscard]] bool SentryFire_SentryButtonClick(UnitInfo* unit);

/* The unit takes part in the shots of the end of the turn (rules 145 to 147). */
[[nodiscard]] bool SentryFire_TakesPart(const UnitInfo* unit);

/* A new order of the player: the unit's state of this file ends. \p attacks the new order is an attack, which keeps
 * the state "attacked from sentry" the unit had.
 */
void SentryFire_OrderGiven(UnitInfo* unit, bool attacks);

/* The unit is on sentry or attacks from sentry, the next attack order puts the attack on it. */
[[nodiscard]] bool SentryFire_IsAttackFromSentry(const UnitInfo* unit);

/* Called when the player ends the turn: the shots of rules 145 and 146 are ordered. */
void SentryFire_RunEndTurnPass(uint16_t team);

/* The unit ends its attack (shots, target) and goes back on sentry (the shots of the end of the turn). */
[[nodiscard]] bool SentryFire_ReturnsToSentry(const UnitInfo* unit);

/* The unit's shots at its target are over and it has shots left: it shoots at the next target (rules 145, 146). */
void SentryFire_Continue(UnitInfo* unit);

/* The unit was ordered to shoot at the end of the turn and has not yet: the end of the turn waits for it. Ends the
 * attack of a unit that does not start in good time.
 */
[[nodiscard]] bool SentryFire_IsPending(const UnitInfo& unit);

/* item 173: Sentry targeting mode (Units only, Buildings only, or Both) */
enum SentryFireMode : int32_t {
    SENTRY_MODE_UNITS = 0,
    SENTRY_MODE_BUILDINGS = 1,
    SENTRY_MODE_BOTH = 2,
};

[[nodiscard]] SentryFireMode SentryFire_GetMode(const UnitInfo* unit);
void SentryFire_SetMode(UnitInfo* unit, SentryFireMode mode, bool auto_select = true);
[[nodiscard]] bool SentryFire_IsBuildingsOnly(const UnitInfo* unit);

/* the units in the BLD ATK mode, as a list of their ids, for the save file (extension "sentry_buildings") */
[[nodiscard]] std::string SentryFire_SaveState();
bool SentryFire_LoadState(const std::string& text);
void SentryFire_Clear();

#endif /* SENTRYFIRE_HPP */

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

#ifndef ENEMYRANGE_HPP
#define ENEMYRANGE_HPP

#include "point.hpp"

class UnitInfo;

/* Which units of a team a known enemy can fire at, for the displays "mark_in_selected_enemy_range" and
 * "mark_in_enemy_range" and for auto units that keep out of enemy fire ("auto_units_avoid_danger").
 *
 * An enemy counts when it belongs to another team, is visible to the team of the unit now (what the AI knows but the
 * player does not never counts), is alive, armed, not disabled, not stored in another unit, and the unit is a valid
 * target for it at the square of the unit, within its attack range. A building is threatened when one of its four
 * squares is.
 */

/* \p enemy belongs to another team than \p team, is visible to it now and can shoot at all (alive, armed, not
 * disabled, not stored): the enemies the checks above go through (item 165)
 */
[[nodiscard]] bool EnemyRange_IsKnownArmedEnemy(UnitInfo* enemy, uint16_t team);

/* \p enemy can fire at \p unit where it stands now */
[[nodiscard]] bool EnemyRange_CanFireAt(UnitInfo* enemy, UnitInfo* unit);

/* The weapon of \p enemy can hit \p unit on the square \p square and reaches it from where the enemy stands;
 * \p unit_flags are the flags of the unit there (HOVERING for an aircraft in the air).
 */
[[nodiscard]] bool EnemyRange_CanFireAtSquare(UnitInfo* enemy, UnitInfo* unit, uint32_t unit_flags, Point square);

/* a known enemy can fire at the unit; the answers are cached for a quarter of a second, until the turn changes or
 * another unit is selected
 */
[[nodiscard]] bool EnemyRange_IsThreatened(UnitInfo* unit);

/* a known enemy can fire at the unit, but none of the enemies that can fire at it belongs to a team that sees it now
 * (a stealthy unit not detected, or a unit beyond the scan of the enemy but within its range), cached like
 * EnemyRange_IsThreatened
 */
[[nodiscard]] bool EnemyRange_IsThreatenedHidden(UnitInfo* unit);

/* a known enemy can fire at \p unit if it stood on \p square (a square of its upper left corner for a building), with
 * the enemies of the cache of EnemyRange_IsThreatened
 */
[[nodiscard]] bool EnemyRange_IsSquareThreatened(UnitInfo* unit, Point square);

/* the enemy unit that is selected now can fire at the unit (always false if the selected unit is not an enemy of the
 * team of the unit), cached like EnemyRange_IsThreatened
 */
[[nodiscard]] bool EnemyRange_IsThreatenedBySelected(UnitInfo* unit);

#endif /* ENEMYRANGE_HPP */

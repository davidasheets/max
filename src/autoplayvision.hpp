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

#ifndef AUTOPLAYVISION_HPP
#define AUTOPLAYVISION_HPP

#include <cstdint>
#include <nlohmann/json.hpp>

/* Vision metrics of test games (item 232): how much of the map a team sees and how well a computer player knows its
 * enemies. Since the klei1984/max merge (item 231) computer players attack only what their records hold, so a team that
 * stops looking forgets its enemies. The metrics read the game and never change it.
 *
 * Per team and turn (computer teams only for the enemy record values):
 * - map_seen_pct: squares the team has seen at a turn start since the game started (or was loaded), percent of the map;
 * - map_seen_recent_pct: squares seen at a turn start within the last 10 turns, percent of the map;
 * - enemy_true_buildings / enemy_true_mobile: the enemy units that exist (other teams and aliens, not ground cover);
 * - enemy_known_buildings / enemy_known_mobile: records of the team for enemy units that still exist;
 * - enemy_visible: records whose unit the team sees right now;
 * - enemy_stale: records of units that died out of sight or of mobile units now more than 10 squares away from where
 *   the record has them;
 * - enemy_areas: records of areas unseen attackers fired from;
 * - records_forgotten / records_disproved / records_explained: records dropped so far (sums);
 * - damage_from_unseen / hits_from_unseen: damage taken from attackers the team did not see when they fired (sums);
 * - scouts / awacs: the scouts and AWACs of the team.
 */

enum AutoplayVisionDrop { AUTOPLAY_VISION_FORGOTTEN, AUTOPLAY_VISION_DISPROVED, AUTOPLAY_VISION_EXPLAINED };

/* a new game or a loaded one: nothing seen, the sums start over */
void AutoplayVision_Reset();

/* marks what every team sees at the start of turn \p turn */
void AutoplayVision_TurnStart(int32_t turn);

/* a unit of team \p team took \p damage from an attacker it did not see */
void AutoplayVision_RecordUnseenDamage(uint16_t team, int32_t damage);

/* team \p team dropped a record of an enemy unit or area */
void AutoplayVision_RecordDrop(uint16_t team, AutoplayVisionDrop kind);

/* adds the vision metrics of team \p team in turn \p turn to its metrics line */
void AutoplayVision_AddMetrics(uint16_t team, int32_t turn, nlohmann::json& line);

#endif /* AUTOPLAYVISION_HPP */

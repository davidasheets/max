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

#ifndef SURVEYCOORDINATION_HPP
#define SURVEYCOORDINATION_HPP

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "point.hpp"

class UnitInfo;

/* Surveyors of one team that keep apart: the automated surveyors of the player and the surveyors of the computer
 * players choose their next square with a penalty for squares near other surveyors of the team and near the squares
 * these are heading for. The penalty only orders the choices, a surveyor always goes on surveying and takes the best
 * choice there is, however bad.
 */

/* a surveyor reveals the 3x3 squares around it, this keeps the revealed areas apart */
#define SURVEY_COORDINATION_SPACING 4

/* rings of the search of the computer players that look for a site without penalty beyond the first with one */
#define SURVEY_COORDINATION_EXTRA_RADIUS 3

/* \p unit now heads for \p site, replaces its old claim */
void SurveyCoordination_Claim(UnitInfo* unit, Point site);

/* \p unit now drives the lane from \p start to \p end (item 151, surveylanes.hpp), replaces its old claim: the band of
 * the lane is claimed, other surveyors of the team keep out of it while the claim stands
 */
void SurveyCoordination_ClaimLane(UnitInfo* unit, Point start, Point end);

/* the lanes (start, end) that the other surveyors of the team of \p unit have claimed; claims of units that are gone
 * are dropped on the way
 */
[[nodiscard]] std::vector<std::pair<Point, Point>> SurveyCoordination_GetOtherLanes(UnitInfo* unit);

void SurveyCoordination_Release(UnitInfo* unit);

/* new game */
void SurveyCoordination_Clear();

/* computer players: the AI economy value, all other teams: the setting auto_survey_coordination */
[[nodiscard]] bool SurveyCoordination_IsOn(uint16_t team);

/* 0 when the rule is off for the team of \p unit or when no other surveyor is within SURVEY_COORDINATION_SPACING
 * squares of \p site or of the site it is heading for. Claims of units that are gone are dropped on the way.
 */
[[nodiscard]] int32_t SurveyCoordination_GetPenalty(UnitInfo* unit, Point site);

/* the claims as JSON text for save files, damaged or missing claims load as none */
[[nodiscard]] std::string SurveyCoordination_SaveState();
bool SurveyCoordination_LoadState(const std::string& text);

#endif /* SURVEYCOORDINATION_HPP */

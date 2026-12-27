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

#ifndef AISTEALTH_HPP
#define AISTEALTH_HPP

#include <cstdint>

#include "point.hpp"

class UnitInfo;

/* Stealth watch (AI_ECONOMY_STEALTH_WATCH): what a computer team remembers of the stealth units that threaten it, to
 * keep detectors at its base, see TaskDefenseReserve. A sea threat is an enemy submarine, a land threat an enemy
 * commando.
 */
enum AiStealthKind : int32_t { AI_STEALTH_SEA, AI_STEALTH_LAND, AI_STEALTH_KIND_COUNT };

/* a threat counts for this many turns after it was last noted */
constexpr int32_t AI_STEALTH_THREAT_TURNS{20};
/* squares from a building of the team within which a spotted stealth unit is a threat */
constexpr int32_t AI_STEALTH_THREAT_RANGE{20};

/* \p unit became visible to \p team (Ai_UnitSpotted): notes a threat when it is a stealth unit near a building of the
 * team or a commando that is disabling or stealing a unit of the team
 */
void AiStealth_UnitSpotted(UnitInfo* unit, uint16_t team);

/* notes the visible stealth units near the buildings of \p team, at most once in a turn */
void AiStealth_Update(uint16_t team);

/* true when a threat of \p kind was noted at most AI_STEALTH_THREAT_TURNS turns ago */
bool AiStealth_IsThreatActive(uint16_t team, AiStealthKind kind);

/* a game begins or is loaded: no threat is known */
void AiStealth_Clear();

#endif /* AISTEALTH_HPP */

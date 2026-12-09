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

#ifndef AISTYLE_HPP
#define AISTYLE_HPP

#include <cstdint>
#include <optional>
#include <string>

#include "resourcetable.hpp"

class UnitInfo;

/* Scripted opponent styles for AI test games (item 215): a computer team that plays like a typical human style, so the
 * AI can be measured against more than copies of itself. A style is a bundle of existing settings (strategy, economy
 * values, build speed) that the autoplay spec applies, plus the posture below, which only teams with a style have.
 * Styles are set by autoplay only and are not saved: games without a style play as before.
 */
enum AiStyleType : int32_t {
    AI_STYLE_NONE,
    /* a normal economy behind a turret wall with artillery, mines covered, no attack far from the base before
     * hold_until
     */
    AI_STYLE_TURTLE,
    /* tanks early at the fastest build speed (raiding mines and builders is an option) */
    AI_STYLE_RUSH,
    /* mostly bombers and fighters */
    AI_STYLE_AIR,
    /* mostly ships (on maps with water) */
    AI_STYLE_NAVAL,
    AI_STYLE_COUNT
};

struct AiStyleConfig {
    int32_t style{AI_STYLE_NONE};
    /* no attack on targets out of reach of the team's buildings before this turn, 0 for none */
    int32_t hold_until{0};
    /* enemy mining stations, eco-spheres and builders are attack targets wherever they are seen (not only near the
     * team's units); they are not raised to priority targets, which made the attacks switch targets all the time
     */
    bool raid{false};
};

/* the style named by \p name (turtle, rush, air, naval; any case), AI_STYLE_NONE when unknown */
[[nodiscard]] int32_t AiStyle_Find(const std::string& name);
[[nodiscard]] const char* AiStyle_GetName(int32_t style);
/* the posture defaults of a style */
[[nodiscard]] AiStyleConfig AiStyle_GetDefaultConfig(int32_t style);

void AiStyle_SetTeam(int32_t team, const std::optional<AiStyleConfig>& config);
void AiStyle_ClearAll();
[[nodiscard]] int32_t AiStyle_GetStyle(int32_t team);

/* the style keeps \p strategy even where the map would rule it out (Air: aircraft reach every map; Rush: tank horde) */
[[nodiscard]] bool AiStyle_IsForcedStrategy(int32_t team, int32_t strategy);
/* the percent the style puts on the weight of \p unit_type where the AI picks among units, 100 for no change */
[[nodiscard]] int32_t AiStyle_GetUnitWeightPercent(int32_t team, ResourceID unit_type);
/* the factory the style builds right after the light and heavy plants (Air: air plant, Naval: shipyard), INVALID_ID
 * for none
 */
[[nodiscard]] ResourceID AiStyle_GetFirstFactory(int32_t team);
/* the team does not start attacks on targets out of reach of its buildings this turn */
[[nodiscard]] bool AiStyle_IsAttackHeld(int32_t team);
/* the team raids: \p target is a mining station, eco-sphere or builder it attacks wherever it sees it */
[[nodiscard]] bool AiStyle_IsRaidTarget(int32_t team, ResourceID target_type);

#endif /* AISTYLE_HPP */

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

#ifndef SENTRYTARGETS_HPP
#define SENTRYTARGETS_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

#include "resourcetable.hpp"

/* What a turret or unit on sentry shoots at when the human player ends the turn (items 145 and 146, see
 * sentryfire.hpp). Pure functions of the values, the game state is read by the callers.
 *
 * The targets have a class, a lower class is shot first: the enemy units in range, then the buildings in the order of
 * the player's priority list. Within a class the target the shots left can destroy comes first, then the most damaged
 * one, then the nearest, then the one with the lowest id (so that the choice never depends on the order of the list).
 */
enum SentryTargetClass : uint8_t {
    /* an enemy unit (mobile) */
    SENTRY_TARGET_UNIT = 0,
    /* an armed building that has a unit or building of the player in its range */
    SENTRY_TARGET_THREAT = 1,
    /* any other armed building */
    SENTRY_TARGET_ARMED = 2,
    /* a factory (land, light vehicle, ship, air, training hall), and a connector that splits a complex in two */
    SENTRY_TARGET_FACTORY = 3,
    SENTRY_TARGET_MINING = 4,
    /* generators and power stations */
    SENTRY_TARGET_POWER = 5,
    /* storage, habitats, research, eco-spheres, ... */
    SENTRY_TARGET_OTHER = 6,
    /* a connector that holds nothing together */
    SENTRY_TARGET_CONNECTOR = 7
};

struct SentryCandidate {
    uint32_t id;
    SentryTargetClass target_class;
    /* the shots the shooter has left destroy the target */
    bool can_destroy;
    int32_t hits;
    int32_t max_hits;
    /* squared distance from the shooter in squares */
    int32_t distance_squared;
};

/* The class of an enemy building. \p armed: it has a weapon; \p threatens: it has a unit or building of the player in
 * range; \p splits_complex: for a connector, taking it out cuts its complex in two.
 */
[[nodiscard]] SentryTargetClass SentryTargets_GetBuildingClass(ResourceID type, bool armed, bool threatens,
                                                               bool splits_complex);

/* true when \p first is shot before \p second */
[[nodiscard]] bool SentryTargets_IsBefore(const SentryCandidate& first, const SentryCandidate& second);

/* the index of the candidate to shoot at, -1 for an empty list */
[[nodiscard]] int32_t SentryTargets_Choose(const std::vector<SentryCandidate>& candidates);

/* The graph of a complex: the neighbours of each node (a building or connector it is connected to). True when taking
 * out \p node leaves its neighbours in more than one piece, that is when \p node is the only link between two parts of
 * the complex; a node with fewer than two neighbours splits nothing.
 */
[[nodiscard]] bool SentryTargets_SplitsGraph(const std::vector<std::vector<size_t>>& neighbours, size_t node);

#endif /* SENTRYTARGETS_HPP */

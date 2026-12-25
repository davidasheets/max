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

#ifndef AIBUILDSPEED_HPP
#define AIBUILDSPEED_HPP

#include <cstdint>

#include "resourcetable.hpp"

class UnitInfo;

/* The build speed (x1, x2 or x4) a computer player gives \p builder for an item of \p unit_type, following the build
 * speed mode of its team (AI_ECONOMY_BUILD_SPEED, see aieconomy.hpp). \p builder is a factory or a constructor /
 * engineer. \p original_rate is the speed the rules of the original game pick, the mode Original returns it unchanged.
 * Every other mode never picks a speed the builder cannot do (a training hall builds at x1 only). The choice is
 * written to the AI log. The speed of roads is not chosen here, it stays x1.
 */
[[nodiscard]] int32_t AiBuildSpeed_Choose(UnitInfo* builder, ResourceID unit_type, int32_t original_rate);

/* The material a mobile builder fetches for an item that costs \p demand at x1: more when it is urgent
 * (AiOpening_IsUrgent()) or an eco-sphere for the race for points (POINTSRACE_FAST) and the stores can spare it, so
 * that the builder can go faster.
 */
[[nodiscard]] int32_t AiBuildSpeed_GetLoad(UnitInfo* builder, ResourceID unit_type, int32_t demand);

#endif /* AIBUILDSPEED_HPP */

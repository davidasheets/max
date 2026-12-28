/* Copyright (c) 2022 M.A.X. Port Team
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

#ifndef SURVEY_HPP
#define SURVEY_HPP

#include "unitinfo.hpp"

/* how the survey display writes the amounts (item 134), the values of the setting "clear_survey_numbers" */
enum SurveyNumberStyle : uint8_t {
    SURVEY_NUMBERS_ORIGINAL, /* the markers of the original game */
    SURVEY_NUMBERS_RING,     /* large in an open ring */
    SURVEY_NUMBERS_CORNER,   /* small in the lower right corner, with a thin ring */
};

/* the style of the setting; a value that is none of them (typed into the file) counts as the nearest one */
[[nodiscard]] SurveyNumberStyle Survey_GetNumberStyle();
/* the styles other than the original one are drawn where the squares are wide enough */
void Survey_RenderMarker(WindowInfo* window, int32_t grid_x, int32_t grid_y, uint16_t material_type,
                         SurveyNumberStyle style = SURVEY_NUMBERS_ORIGINAL);
void Survey_SurveyArea(UnitInfo* unit, int32_t radius);
void Survey_RenderMarkers(uint16_t team, int32_t grid_ulx, int32_t grid_uly, int32_t grid_lrx);
/* whether the survey display shows a marker on the square for \p team, if the display is on */
bool Survey_IsMarkerShown(uint16_t team, int32_t grid_x, int32_t grid_y);
void Survey_GetResourcesInArea(int32_t grid_x, int32_t grid_y, int32_t radius, int32_t resource_limit, int16_t* raw,
                               int16_t* gold, int16_t* fuel, bool mode, uint16_t team);
void Survey_GetTotalResourcesInArea(int32_t grid_x, int32_t grid_y, int32_t radius, int16_t* raw, int16_t* gold,
                                    int16_t* fuel, bool mode, uint16_t team);

#endif /* SURVEY_HPP */

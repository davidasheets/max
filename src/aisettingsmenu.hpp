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

#ifndef AISETTINGSMENU_HPP
#define AISETTINGSMENU_HPP

#include "aieconomy.hpp"
#include "aitargeting.hpp"

/* Modal dialogs that edit the computer player settings, of all computer players and of single teams.
 *
 * \p in_game selects what the Defaults button restores for all computer players: the values of the settings during a
 * game, the built-in values on the setup screens. In a game the dialogs offer the teams of the computer players, on the
 * setup screens every team. They return true if the player accepted the changes, \p configs then holds them.
 */
bool AiTargetingMenu_Menu(AiTargetingTeamConfigs& configs, bool in_game);
bool AiEconomyMenu_Menu(AiEconomyTeamConfigs& configs, bool in_game);

/* Opens the dialog from a preferences screen: during a game it edits the game being played, otherwise the settings
 * new games start with.
 */
void AiTargetingMenu_Edit(bool in_game);
void AiEconomyMenu_Edit(bool in_game);

/* The AI button of the Files screen: lists the computer players of the game being played with their team and clan and
 * lets the player change their AI strategies. The new strategies are in force at once and saved with the game.
 */
void AiStrategyMenu_Edit();

/* The Elimination button of the Options Menu: edits the rule that eliminates nearly dead teams for the new game, see
 * elimination.hpp.
 */
void EliminationMenu_Edit();

/* The Actions button of More Preferences: switches for the quick actions and extra displays of this port and the keys
 * of the quick actions, see the settings quick_fill_empty, key_fill, key_empty, quick_repeat_build, key_repeat_build,
 * square_build_button, max_material_button, connector_transfer, unit_info_lines, upgrade_cost_hints and economy_report.
 * The new values are kept when the dialog is accepted.
 */
void ActionsMenu_Edit();

#endif /* AISETTINGSMENU_HPP */

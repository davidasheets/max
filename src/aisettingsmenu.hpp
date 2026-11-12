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
#include "airesearch.hpp"
#include "aitargeting.hpp"

/* Modal dialogs that edit the computer player settings, of all computer players and of single teams.
 *
 * \p in_game selects what the Defaults button restores for all computer players: the values of the settings during a
 * game, the built-in values on the setup screens. In a game the dialogs offer the teams of the computer players, on the
 * setup screens every team. They return true if the player accepted the changes, \p configs then holds them.
 */
bool AiTargetingMenu_Menu(AiTargetingTeamConfigs& configs, bool in_game);
bool AiEconomyMenu_Menu(AiEconomyTeamConfigs& configs, bool in_game);
bool AiResearchMenu_Menu(AiResearchTeamConfigs& configs, bool in_game);

/* Opens the dialog from a preferences screen: during a game it edits the game being played, otherwise the settings
 * new games start with.
 */
void AiTargetingMenu_Edit(bool in_game);
void AiEconomyMenu_Edit(bool in_game);
void AiResearchMenu_Edit(bool in_game);

/* Lists the computer players of the game being played with their team and clan and lets the player change their AI
 * strategies. The new strategies are in force at once and saved with the game.
 */
void AiStrategyMenu_Edit();

/* The Loadouts button of the Custom Game Menu: a saved loadout (see loadout.hpp) or "AI choice" for each computer team
 * of the new game, kept in the settings. Warns when a chosen loadout costs more than the game's starting credits.
 */
void AiLoadoutMenu_Edit();

/* The AI button of the preferences and of the Options Menu: a small screen with a button for each of the dialogs above
 * (economy, targeting, research) and the strategies, which need a game being played with computer players.
 */
void AiPreferencesMenu_Menu(bool in_game);

/* The Rules button of the preferences and of the Options Menu: the rules of the game, see elimination.hpp and
 * repairupgrade.hpp. Outside a game the dialog edits the settings new games start with, during a game (\p in_game) the
 * game being played, where the rules are locked if the game is a campaign or network game or an older save.
 */
void EliminationMenu_Edit(bool in_game);

/* The Toggles button of More Preferences: the keys of the map displays, see hotkeys.hpp. The new keys are kept when
 * the dialog is accepted.
 */
void TogglesMenu_Edit();

/* The Actions button of More Preferences: switches for the quick actions and extra displays of this port and the keys
 * of the quick actions, see the settings quick_fill_empty, key_fill, key_empty, quick_repeat_build, key_repeat_build,
 * square_build_button, max_material_button, connector_transfer, unit_info_lines, upgrade_cost_hints, economy_report and
 * start_new_buildings.
 * The new values are kept when the dialog is accepted.
 */
void ActionsMenu_Edit();

#endif /* AISETTINGSMENU_HPP */

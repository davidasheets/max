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

/* Lists the computer players of the game being played ("all computers" first) with their level and cheating level and
 * lets the player change them: the level and cheating of the game, or those of one team (or "Game"). The new values are
 * in force from the next computer turn and saved with the game. Campaign and network games show them but keep them.
 * Outside a game (\p in_game false) it has the level and cheating of all computers only, the settings "opponent" and
 * "cheating_computer" that the next game starts with.
 */
void AiDifficultyMenu_Edit(bool in_game);

/* The Loadouts button of the Custom Game Menu: a saved loadout (see loadout.hpp) or "AI choice" for each computer team
 * of the new game, kept in the settings. Warns when a chosen loadout costs more than the game's starting credits.
 */
void AiLoadoutMenu_Edit();

/* The AI button of the preferences and of the Options Menu: a small screen with a button for each of the dialogs above
 * (economy, targeting, research) and the strategies, which need a game being played with computer players.
 */
void AiPreferencesMenu_Menu(bool in_game);

/* The Rules button of More Preferences and of the Options Menu: the rules of the game, in four pages (Victory, Units
 * and buildings, Automation, Safety), see elimination.hpp and repairupgrade.hpp. Outside a game the dialog edits the
 * settings new games start with, during a game (\p in_game) the game being played, where the rules are locked if the
 * game is a campaign or network game or an older save.
 */
void EliminationMenu_Edit(bool in_game);

/* The Displays button of More Preferences: everything that only changes what is drawn or written on the screen, in four
 * pages (Map markers, Status marks, Panels and reports, Warnings). A row that has a color has a color button right of
 * its value, a click on it opens a grid of colors next to the row. The new values and colors are kept when the dialog
 * is accepted.
 */
void DisplaysMenu_Edit();

/* The Controls button of More Preferences: the switches of the quick actions and of the buttons of the panels, which
 * only give a faster way to do something the game allows (Unit actions, Panel buttons). The new values are kept when
 * the dialog is accepted.
 */
void ControlsMenu_Edit();

/* The Keys button of More Preferences: the letter keys of the quick actions (Fill, Empty, Repeat build) and the keys of
 * the range and survey displays, see hotkeys.hpp. The new keys are kept when the dialog is accepted.
 */
void KeysMenu_Edit();

#endif /* AISETTINGSMENU_HPP */

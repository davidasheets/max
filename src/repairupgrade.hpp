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

#ifndef REPAIRUPGRADE_HPP
#define REPAIRUPGRADE_HPP

#include <cstdint>
#include <string>

class UnitInfo;

/* Game rule: repair units can upgrade the units next to them to the team's latest research, for the same material a
 * depot would take, paid from the repair unit's cargo. It is a rule of the game: custom and hot seat games take it
 * from the settings ("repair_upgrades" in OPTIONS) when they start and keep it in their save files. A network game
 * takes it from the settings too: the host's rules were sent to every player with the game settings (networkrules.hpp)
 * and are the same everywhere, nothing changes them while the game is played. It is off in campaign and scenario
 * games and in games saved before it existed.
 */

/* The rules are read from the settings when a game starts: a custom or hot seat game, or a network game. */
[[nodiscard]] bool Rules_AreFromSettings();

/* new game */
void RepairUpgrade_Init();
void RepairUpgrade_InitOff();
/// A custom game saved before the rules existed: every rule takes its default and can be changed (Rules dialog).
void RepairUpgrade_InitDefaults();

[[nodiscard]] bool RepairUpgrade_IsOn();

/* The rules of this file can be changed in the running game: it is a custom or hot seat game that keeps them in its
 * save file. Campaign and scenario games, older saved games and network games (they play by the host's rules) have
 * them locked.
 */
[[nodiscard]] bool RepairUpgrade_AreRulesAvailable();

void RepairUpgrade_SetOn(bool on);
void BuilderSupply_SetOn(bool on);
void BulldozerFix_SetOn(bool on);
void ClearingTarget_SetOn(bool on);
void LineBuilders_SetOn(bool on);
void TransportBuilders_SetOn(bool on);
void FactoryProgress_SetOn(bool on);
void MiningSpare_SetOn(bool on);
void TurretsAbortAttack_SetOn(bool on);
void TurretsTargetBuildings_SetOn(bool on);
void UnitsTargetBuildings_SetOn(bool on);
void BuildingAttackButton_SetOn(bool on);
void AutoTransfer_SetOn(bool on);
void AutoTransferButton_SetOn(bool on);
void ConstructorRoads_SetOn(bool on);
void ConstructorPlatforms_SetOn(bool on);
void ConstructorBridges_SetOn(bool on);
void SmallMiningStation_SetOn(bool on);
void AutoBulldozers_SetOn(bool on);

/* Game rule: "Original game" ("original_game" in OPTIONS, the checkbox of the More Preferences dialog). While it is on,
 * every rule of the Rules dialog has the value of the original game: the switches are off (so are all the X_IsOn()
 * functions of this file and Elimination_IsOn()), the rules read from the settings at any time come from
 * Rules_GetValue(). The values the player chose are not changed, they are shown dimmed in the Rules dialog and come
 * back when it is switched off. Kept like the rules: custom, hot seat and network games take it from the settings
 * (in a network game those of the host), the save files keep it (a save without it has it off), campaign games start
 * with it off.
 */
[[nodiscard]] bool OriginalGame_IsOn();

/// It can be switched in every running game but a network game, whose players all keep the host's choice.
[[nodiscard]] bool OriginalGame_IsAvailable();

void OriginalGame_SetOn(bool on);

/* The value the original game has for a row of the Rules dialog, by its setting name: 0 for every switch and for the
 * elimination units (the rule is off), the default for the elimination turns (they do not matter while it is off).
 */
[[nodiscard]] int32_t Rules_GetOriginalValue(const char* key);

/* The value of a row of the Rules dialog that the game reads from the settings whenever it needs it: the original
 * game's value while "Original game" is on, else the setting (\p default_value when it has none).
 */
[[nodiscard]] int32_t Rules_GetValue(const char* key, int32_t default_value = 0);

/* The value the game being played has stored for a switch of the rules of this file, whether "Original game" is on or
 * not; false for a key that is not one of them. The Rules dialog shows these.
 */
[[nodiscard]] bool Rules_GetStoredSwitch(const char* key);

/* The value the game being played has stored for any key of NetworkRules_GetFields() (the switches, "original_game",
 * the elimination values, the cheating of the computer players "computer_cheating"): what the desync check of a
 * network game compares.
 */
[[nodiscard]] int32_t Rules_GetStateValue(const char* key);

/* \p repair_unit may upgrade \p unit now: the rule is on, both are of one team, \p unit is a mobile unit next to it
 * that is not in the air and has older values than the team's research
 */
[[nodiscard]] bool RepairUpgrade_CanUpgrade(UnitInfo* repair_unit, UnitInfo* unit);

[[nodiscard]] std::string RepairUpgrade_SaveState();
bool RepairUpgrade_LoadState(const std::string& text);

/* Game rule: constructors and engineers that are building, or waiting in the building they finished, can trade
 * material ("supply_busy_builders" in OPTIONS), see UnitInfo::GetBuildReserve(). Kept like the rule above: custom and
 * hot seat and network games take it from the settings, the save files keep it, campaign and older games have it off.
 * The functions of the rule above set it up and keep it in the same save file entry.
 */
[[nodiscard]] bool BuilderSupply_IsOn();

/* Game rule: a bulldozer clearing large debris collects the 2x2 squares of that pile ("bulldozer_pile_fix" in
 * OPTIONS). The original game takes the 2x2 squares from the bulldozer's square to the right and down, which also
 * sweeps up small debris next to the pile when the bulldozer stands on one of its other squares. Kept like the rules
 * above.
 */
[[nodiscard]] bool BulldozerFix_IsOn();

/* Game rule: a bulldozer clearing large debris can be attacked on every square of the pile, as a constructor building
 * a large building ("target_clearing_bulldozers" in OPTIONS), see UnitsManager_GetTargetPosition(). The original game
 * takes the corner square of the pile as the position of the bulldozer, which is not the nearest square to the
 * attacker for most of them, so the range check often failed although the cursor showed an attack. Kept like the rules
 * above.
 */
[[nodiscard]] bool ClearingTarget_IsOn();

/* Game rule: an engineer building a line (Path build) waits for the line builder in front of it to move on, instead of
 * ending its line ("line_builders_wait" in OPTIONS), see Access_SetUnitDestination(). Kept like the rules above.
 */
[[nodiscard]] bool LineBuilders_IsOn();

/* Game rule: an air transport can land on a constructor or engineer that waits in the building it finished and pick it
 * up, and a sea transport next to that building can take it in ("transport_builders" in OPTIONS), see
 * builderpickup.hpp. Kept like the rules above.
 */
[[nodiscard]] bool TransportBuilders_IsOn();

/* Game rule: Done on the build menu of a factory that is building keeps the turns left of the unit in progress when
 * that unit is still the first of the list ("factory_keeps_progress" in OPTIONS). The original game starts that unit
 * over. Kept like the rules above.
 */
[[nodiscard]] bool FactoryProgress_IsOn();

/* Game rule: when a complex is short of material, fuel or gold, the production manager first uses the mining capacity
 * its working mines still have free, before it moves mining over from the other kinds ("mining_spare_capacity" in
 * OPTIONS). The original game compared the free capacity of the last mine only, and the wrong way round, so it often
 * moved mining away from material where free capacity was there. Kept like the rules above.
 */
[[nodiscard]] bool MiningSpare_IsOn();

/* Game rule: a turret of a human player that attacked a unit or building without destroying it has a Stop button, it
 * ends the attack ("turrets_abort_attack" in OPTIONS, off by default), see sentryfire.hpp. Kept like the rules above;
 * the order of the button reaches the other players of a network game like the order of a click, so the rule works
 * there.
 */
[[nodiscard]] bool TurretsAbortAttack_IsOn();

/* Game rule: when the human player ends the turn, every turret on sentry that has shots left fires them, at an enemy
 * unit in range or else at an enemy building in range ("turrets_target_buildings" in OPTIONS, off by default), see
 * sentryfire.hpp. Kept like the rules above. It acts on the computer of the player only: it is off in network games.
 */
[[nodiscard]] bool TurretsTargetBuildings_IsOn();

/* Game rule: the same for the mobile units on sentry that can attack ground targets ("units_target_buildings" in
 * OPTIONS, off by default). Off in network games.
 */
[[nodiscard]] bool UnitsTargetBuildings_IsOn();

/* Game rule: units and turrets that can attack ground targets have a BLD ATK button next to Sentry, only units in that
 * sentry mode fire at buildings at the end of the turn ("building_attack_button" in OPTIONS, off by default); it only
 * does something while one of the two rules above is on.
 */
[[nodiscard]] bool BuildingAttackButton_IsOn();

/* Game rule (item 149): an engineer or constructor that builds a line or a square (or a series of buildings, item
 * 150) and has no material left for the next item takes what it needs from the complex it stands next to
 * ("auto_transfer" in OPTIONS, off by default), see autotransfer.hpp. The builder does it by itself on every computer,
 * which a network game does not send as an order of the player: the rule is off in network games.
 */
[[nodiscard]] bool AutoTransfer_IsOn();

/* Game rule (item 149a): the build menu of a builder has a button that switches the auto transfer of that builder on
 * and off ("auto_transfer_button" in OPTIONS, off by default); it needs Auto transfer.
 */
[[nodiscard]] bool AutoTransferButton_IsOn();

/* Game rules (items 152, 153, 187): a constructor can build a 2x2 block of four roads ("constructor_roads"), four water
 * platforms ("constructor_platforms") or four bridges ("constructor_bridges") in one go, see constructorblocks.hpp.
 * Kept like the rules above, they work in network games (the build order and the site go out as usual and every
 * computer puts the four units in).
 */
[[nodiscard]] bool ConstructorRoads_IsOn();
[[nodiscard]] bool ConstructorPlatforms_IsOn();
[[nodiscard]] bool ConstructorBridges_IsOn();

/* Game rule (item 172): constructors can build the 1x1 Small Mining Station ("small_mining_station" in OPTIONS, off by
 * default) that mines only the single square beneath it. Kept like the rules above and synced in network games.
 */
[[nodiscard]] bool SmallMiningStation_IsOn();

/* Game rule: a bulldozer of a human player has an Auto button, it then clears the debris it can see and brings the
 * material to a complex on its own ("auto_bulldozers" in OPTIONS), see taskautobulldozer.hpp. Saved with the rules
 * above; a game without it in its save takes the setting.
 */
[[nodiscard]] bool AutoBulldozers_IsOn();

/// The Rules dialog can switch auto bulldozers in every running game but a network game (whose players keep the host's
/// choice): unlike the rules above it only helps the player, its orders reach the other players like those of a click,
/// so older, campaign and scenario games may have it.
[[nodiscard]] bool AutoBulldozers_IsAvailable();

/* Game rule: a repair unit of a human player has Auto buttons for repairing and for upgrading damaged or upgradeable
 * units on its own ("auto_repair" in OPTIONS), see taskautorepair.hpp. Like auto bulldozers it can be switched in
 * every running game but a network game.
 */
[[nodiscard]] bool AutoRepair_IsOn();

[[nodiscard]] bool AutoRepair_IsAvailable();

void AutoRepair_SetOn(bool on);

/* Game rule: a supply truck of a human player has an Auto button and delivers material to builders at work that
 * will run short of it for the item they build ("auto_supply" in OPTIONS), see taskautosupply.hpp. Like auto
 * bulldozers it can be switched in every running game but a network game.
 */
[[nodiscard]] bool AutoSupply_IsOn();

[[nodiscard]] bool AutoSupply_IsAvailable();

void AutoSupply_SetOn(bool on);

/* Game rule: a scout, an AWAC and a fast boat of a human player have an Auto button and explore on their own, to the
 * parts of the map the team has not seen for the longest time ("auto_scouting" in OPTIONS), see taskautoscout.hpp.
 * Like auto bulldozers it can be switched in every running game but a network game.
 */
[[nodiscard]] bool AutoScouting_IsOn();

[[nodiscard]] bool AutoScouting_IsAvailable();

void AutoScouting_SetOn(bool on);

/* Game rule: the auto surveyors of a human player drive straight lanes that reveal the most new squares, and mow the
 * ground lane by lane, instead of driving to the nearest unsurveyed square ("surveyor_coverage" in OPTIONS, item 151),
 * see surveylanes.hpp. It only changes where the surveyors of the player choose to go, their orders are ordinary
 * moves, so it can be switched in every running game, a network game too
 * (the surveyors of the other players choose their destinations on their own computers).
 */
[[nodiscard]] bool SurveyorCoverage_IsOn();

void SurveyorCoverage_SetOn(bool on);

#endif /* REPAIRUPGRADE_HPP */

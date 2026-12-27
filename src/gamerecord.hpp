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

#ifndef GAMERECORD_HPP
#define GAMERECORD_HPP

#include <cstdint>
#include <filesystem>
#include <string>

class UnitInfo;
class UnitValues;

/* The game record: a small text file per game (game_records in the preferences folder) with the state at the start and
 * what every turn changed: units and buildings, what they build and how fast, stores, research, paid upgrades and
 * hits, and what every team saw. It is made to look at finished games, above all to compare what a player does with
 * what the computer players do (tools/gamerecord, docs/game-record.md). The Game Records screen (gamerecordmenu.hpp)
 * lists the records. Recording changes nothing in the game.
 *
 * Whether a game is recorded belongs to the game ("Record the game" in the Rules dialog): a new game takes it from the
 * setting game_record, it can be changed while the game is played, and the save file keeps it, with the name of the
 * record. A game that is loaded goes on in the same file with a line "load", so an attempt that was given up stays
 * there. In a network game only the player's own team is recorded.
 */

[[nodiscard]] bool GameRecord_IsOn();
void GameRecord_SetOn(bool on);

/* a new game, before its units are there: takes the setting, forgets the record of the game before */
void GameRecord_Init();

/* the game is on the map, new or loaded */
void GameRecord_GameStart();
/* every team has ended turn \p turn */
void GameRecord_EndTurn(int32_t turn);
/* the game is left */
void GameRecord_GameEnd();
/* The game is over: \p player_won tells whether the player at this computer has won, \p places holds the place of each
 * team up to PLAYER_TEAM_ALIEN, 0 for a team that was out before. Ends the record.
 */
void GameRecord_GameOver(bool player_won, const int32_t* places);
/* the record that GameRecord_GameOver() ended, empty when that game was not recorded */
[[nodiscard]] std::filesystem::path GameRecord_GetFinishedPath();

/* a game tick has passed */
void GameRecord_Tick();

/* The start of a turn, when the game can be saved: keeps a packed save in the first turn of the record and in every
 * tenth one. The game does not change by it. Not in a network game, whose save has the other players in it.
 */
void GameRecord_TurnStart(bool is_loaded);

/* the unit came to another square from this one, or appeared far from it, for example out of a transport */
void GameRecord_AddStep(const UnitInfo* unit, int32_t from_x, int32_t from_y);

/* the unit or factory begins to build, or goes on with it */
void GameRecord_AddJob(const UnitInfo* unit);

/* the unit or building was finished */
void GameRecord_AddFinished(const UnitInfo* unit);

/* \p attacker took \p damage hit points from \p target, whose team saw it fire or not */
void GameRecord_AddHit(const UnitInfo* target, const UnitInfo* attacker, int32_t damage, bool attacker_was_seen);
/* an enemy unit leaves the sight of \p team, its position is still the one where it was seen */
void GameRecord_UnitHidden(const UnitInfo* unit, uint16_t team);
/* no unit of the team scans the cell any more */
void GameRecord_CellHidden(uint16_t team, int32_t grid_x, int32_t grid_y);
/* the team paid for better values of a unit type */
void GameRecord_AddUpgrade(uint16_t team, int32_t unit_type, UnitValues& before, UnitValues& after);

/* The save of a record that the player plays on from (replaymenu.hpp) is unpacked to this file. */
[[nodiscard]] std::filesystem::path GameRecord_GetRestartPath();
/* A game was loaded from \p path. One that was restarted from a record gets a record of its own, the other one keeps
 * all its turns.
 */
void GameRecord_LoadedFrom(const std::filesystem::path& path);

/* what a save file keeps, as JSON */
[[nodiscard]] std::string GameRecord_SaveState();
bool GameRecord_LoadState(const std::string& text);

#endif /* GAMERECORD_HPP */

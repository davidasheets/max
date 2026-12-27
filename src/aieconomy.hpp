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

#ifndef AIECONOMY_HPP
#define AIECONOMY_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "enums.hpp"

/* How computer opponents grow their economy: mines, factories and surveyors.
 *
 * The original game builds a mine only when its production falls short of what its buildings use, and only once no
 * other building job is pending. Factories of the main type grow with a third of all factories. These values change
 * that. The built-in defaults reproduce the original game.
 *
 * The values of a game are kept in its save files. New custom and hot seat games take them from the settings (section
 * AI_ECONOMY), every other game uses the built-in defaults. Each computer player can have values of its own instead,
 * see aiteams.hpp.
 */

enum AiEconomyValue : int32_t {
    /* material per turn mined beyond the needs */
    AI_ECONOMY_SURPLUS_RAW,
    /* fuel per turn mined beyond the needs */
    AI_ECONOMY_SURPLUS_FUEL,
    /* gold per turn mined beyond the needs */
    AI_ECONOMY_SURPLUS_GOLD,
    /* percent of stored materials that count against the needs */
    AI_ECONOMY_STOCKPILE,
    /* factories of the main type grow with all factories divided by this */
    AI_ECONOMY_FACTORY_DIVISOR,
    /* one more factory every this many turns, 0 is off */
    AI_ECONOMY_FACTORY_TURNS,
    /* 1 checks for mines before the other building jobs */
    AI_ECONOMY_FIRST,
    /* mines kept at least */
    AI_ECONOMY_MIN_MINES,
    /* one more minimum mine every this many turns, 0 is off */
    AI_ECONOMY_MINE_TURNS,
    /* mines at most, 0 is no limit */
    AI_ECONOMY_MAX_MINES,
    /* surveyors kept searching */
    AI_ECONOMY_SURVEYORS,
    /* 1 keeps the surveyors apart from each other */
    AI_ECONOMY_SURVEY_COORDINATION,
    /* defensive turrets of each type wanted in range of every building */
    AI_ECONOMY_DEFENSE_DEPTH,
    /* turret orders per type and turn */
    AI_ECONOMY_DEFENSE_ORDERS,
    /* one builder (constructor or engineer) kept per this many mines, 0 is off */
    AI_ECONOMY_BUILDERS,
    /* no new factory before the team has this many mines, 0 is off */
    AI_ECONOMY_FIRST_FACTORY,
    /* mines kept at least for every factory the team has, 0 is off */
    AI_ECONOMY_MINES_PER_FACTORY,
    /* 1 gives every mine a gun turret before other buildings get a second one */
    AI_ECONOMY_MINE_COVER,
    /* 1 ranks mine sites by material first and allocates the mines with Max Material */
    AI_ECONOMY_MATERIAL_PRIORITY,
    /* 1 builds only on surveyed ground and keeps squares with resources free */
    AI_ECONOMY_SURVEY_FIRST,
    /* how fast builders and factories work, an AiEconomyBuildSpeed */
    AI_ECONOMY_BUILD_SPEED,
    /* turn until which the turret orders go before the other building jobs, 0 is off */
    AI_ECONOMY_EARLY_DEFENSE,
    /* 1 also builds artillery turrets */
    AI_ECONOMY_ARTILLERY,
    /* 1 wants every building inside the scan of a radar */
    AI_ECONOMY_RADAR_COVER,
    /* 1 plans the eco-spheres early: the first one without the air plant, all of them at a higher priority */
    AI_ECONOMY_ECOSPHERES_EARLY,
    /* eco-spheres per 10 factories, 0 is by strategy; a value also lets them go ahead without an air plant */
    AI_ECONOMY_ECOSPHERE_RATIO,
    /* turns of a stored unit without progress after which a repair shop is given up, 0 is off */
    AI_ECONOMY_REPAIR_GIVEUP,
    /* 1 keeps detectors (infantry, corvettes) at the base while stealth units threaten it */
    AI_ECONOMY_STEALTH_WATCH,
    /* percent of the required damage an attack needs projected before it starts and goes on, 0 is off (100) */
    AI_ECONOMY_ATTACK_MARGIN,
    /* percent of the units of an attack that must be near its leader before it moves on, 0 is off */
    AI_ECONOMY_ATTACK_GATHER,
    /* 1 plays as with eco-spheres early and an eco-sphere share of at least 10 while the team is 20% or more behind the
     * victory point leader (until within 10%) */
    AI_ECONOMY_POINTS_CHASE,
    /* 1 gives every eco-sphere a turret of each type before other buildings get a further one */
    AI_ECONOMY_ECOSPHERE_COVER,
    /* one more factory of the main type for every this many raw of spare mining capacity a turn, 0 is off */
    AI_ECONOMY_FACTORY_SPARE,
    AI_ECONOMY_COUNT
};

/* The choices of AI_ECONOMY_BUILD_SPEED. The built-in default is Original, new custom and hot seat games start with
 * By strategy. AiEconomy_GetBuildSpeedMode() resolves By strategy, so the others are all the rest of the game sees.
 */
enum AiEconomyBuildSpeed : int32_t {
    /* the mode follows the strategy of the team, see AiEconomy_GetBuildSpeedMode() */
    AI_BUILD_SPEED_BY_STRATEGY,
    /* the rules of the original game: x2 with plenty of material at Average and above, never x4 */
    AI_BUILD_SPEED_ORIGINAL,
    AI_BUILD_SPEED_X1_ONLY,
    /* fast where time matters: mines and power, combat units of a team that is behind */
    AI_BUILD_SPEED_BY_NEED,
    AI_BUILD_SPEED_PREFER_X4,
    /* the more material is stored, the faster */
    AI_BUILD_SPEED_BY_SURPLUS,
    /* the fastest possible economy buildings in the first turns, then By need */
    AI_BUILD_SPEED_EARLY_RUSH,
    /* combat units from factories at x4, the rest as Original */
    AI_BUILD_SPEED_MILITARY_X4,
    /* factories go x2 / x4 while the raw mining capacity exceeds the raw consumption by what that costs extra, the rest
     * as By need */
    AI_BUILD_SPEED_BY_SPARE_MINING,
    AI_BUILD_SPEED_COUNT
};

struct AiEconomyValueInfo {
    const char* key;
    int32_t default_value;
    int32_t minimum;
    int32_t maximum;
    int32_t step;
};

struct AiEconomyConfig {
    std::array<int32_t, AI_ECONOMY_COUNT> values{};

    bool operator==(const AiEconomyConfig&) const = default;
};

/* the values of all computer players and those of the teams that have values of their own */
struct AiEconomyTeamConfigs {
    AiEconomyConfig all;
    std::array<std::optional<AiEconomyConfig>, PLAYER_TEAM_MAX> teams;
};

[[nodiscard]] const AiEconomyValueInfo& AiEconomy_GetValueInfo(int32_t value);
[[nodiscard]] const char* AiEconomy_GetValueName(int32_t value);
[[nodiscard]] const char* AiEconomy_GetValueDescription(int32_t value);
[[nodiscard]] std::string AiEconomy_GetValueText(int32_t value, int32_t number);
[[nodiscard]] AiEconomyConfig AiEconomy_Clamp(const AiEconomyConfig& config);

/* the built-in defaults, the original game */
[[nodiscard]] AiEconomyConfig AiEconomy_GetDefaultConfig();

/* Presets: sets of values for a style of play, applied to a computer player in the AI economy dialog. The first one is
 * the built-in defaults. The values of the others are provisional, they are to be tuned with test games.
 */
enum AiEconomyPreset : int32_t {
    AI_ECONOMY_PRESET_BALANCED,
    AI_ECONOMY_PRESET_EXPANSION,
    AI_ECONOMY_PRESET_INDUSTRY,
    AI_ECONOMY_PRESET_TURTLE,
    AI_ECONOMY_PRESET_LARGE_MAP,
    AI_ECONOMY_PRESET_FORTRESS,
    AI_ECONOMY_PRESET_EARLY_ECONOMY,
    AI_ECONOMY_PRESET_COUNT
};

[[nodiscard]] const char* AiEconomy_GetPresetName(int32_t preset);
[[nodiscard]] const char* AiEconomy_GetPresetDescription(int32_t preset);
[[nodiscard]] AiEconomyConfig AiEconomy_GetPresetConfig(int32_t preset);
/* Presets leave the build speed of a team alone: the result has the values of \p preset and the build speed of
 * \p config.
 */
[[nodiscard]] AiEconomyConfig AiEconomy_ApplyPreset(const AiEconomyConfig& config, int32_t preset);
/* the preset that has exactly the values of \p config (not counting the build speed), -1 for none */
[[nodiscard]] int32_t AiEconomy_FindPreset(const AiEconomyConfig& config);

/* The values new custom games start with, from the settings. \p team is a team that may have values of its own, or
 * AI_TEAMS_ALL for the values of all computer players. A team without values of its own gets those of all.
 */
[[nodiscard]] AiEconomyConfig AiEconomy_GetSettingsConfig(int32_t team = -1);
[[nodiscard]] bool AiEconomy_HasSettingsTeamConfig(int32_t team);
/* setting the values of a team gives it values of its own */
void AiEconomy_SetSettingsConfig(const AiEconomyConfig& config, int32_t team = -1);
/* the team goes back to the values of all computer players */
void AiEconomy_ClearSettingsTeamConfig(int32_t team);

/* the values of the game being played, \p team as above */
[[nodiscard]] const AiEconomyConfig& AiEconomy_GetConfig(int32_t team = -1);
[[nodiscard]] int32_t AiEconomy_Get(int32_t team, int32_t value);
/* the attack margin, attack gathering and factory spare take only a few values (Off, 125, 150, 200; Off, 50, 75, 100;
 * Off, 6, 8, 10, 15): \p value moved \p direction steps along them, and \p value brought to the nearest allowed one at
 * or above it; other rows are returned as they are
 */
[[nodiscard]] int32_t AiEconomy_StepChoiceValue(int32_t row, int32_t value, int32_t direction);
[[nodiscard]] int32_t AiEconomy_SnapChoiceValue(int32_t row, int32_t value);

/* The AI Economy dialog shows the values on pages of related rows. */
constexpr int32_t AI_ECONOMY_PAGE_COUNT{3};
constexpr int32_t AI_ECONOMY_PAGE_ROWS{14};
/* the rows of \p page, up to AI_ECONOMY_PAGE_ROWS */
[[nodiscard]] int32_t AiEconomy_GetPageRows(int32_t page);
/* the value shown in \p row of \p page */
[[nodiscard]] int32_t AiEconomy_GetPageValue(int32_t page, int32_t row);
[[nodiscard]] const char* AiEconomy_GetPageName(int32_t page);

/* all values at once, of the settings and of the game being played */
[[nodiscard]] AiEconomyTeamConfigs AiEconomy_GetSettingsTeamConfigs();
void AiEconomy_SetSettingsTeamConfigs(const AiEconomyTeamConfigs& configs);
[[nodiscard]] AiEconomyTeamConfigs AiEconomy_GetTeamConfigs();
void AiEconomy_SetTeamConfigs(const AiEconomyTeamConfigs& configs);

/* Starts a new game: custom and hot seat games use the settings, every other game the built-in defaults. */
void AiEconomy_Init();

/* Called for games saved before the option existed, they keep the original rules. */
void AiEconomy_InitDefaults();

/* The build speed mode (AI_BUILD_SPEED_ORIGINAL to AI_BUILD_SPEED_MILITARY_X4) of computer player \p team: its value,
 * or for By strategy the mode of the strategy of the team.
 */
[[nodiscard]] int32_t AiEconomy_GetBuildSpeedMode(int32_t team);

/* The number of mines computer player \p team aims for at least on the present turn. */
[[nodiscard]] int32_t AiEconomy_GetMinimumMines(int32_t team);

/* The number of factories the expansion rules of computer player \p team add on the present turn. */
[[nodiscard]] int32_t AiEconomy_GetFactoryBonus(int32_t team);

/* The raw material per turn the mines of \p team could mine beyond what its buildings use now (the capacity of all
 * its mines at their maximum minus the raw consumption of its buildings, as the Economy report counts them), never
 * below 0.
 */
[[nodiscard]] int32_t AiEconomy_GetSpareRaw(int32_t team);

/* item 298: the raw material team \p team will have stored in \p turns turns if every mine worked at full capacity and
 * the buildings used what they use now: the stored raw of its complexes plus \p turns times (full mining - use). May be
 * negative.
 */
[[nodiscard]] int32_t AiEconomy_GetComingRaw(int32_t team, int32_t turns);

/* item 308: the number of turns ahead in which raw material that would pile up already asks for factories and builders:
 * 10 for the Builder strategy (test plans 27 and 28), 0 (off) for the others; the test switch surplus_turns goes over
 * it.
 */
[[nodiscard]] int32_t AiEconomy_GetSurplusTurns(int32_t team);

/* item 372: the rules (AiStoresRule, aistores.hpp) that keep team \p team from losing material and gold for want of
 * room: all of them; the test switch full_stores goes over it.
 */
[[nodiscard]] int32_t AiEconomy_GetStoreRules(int32_t team);

/* The factories of the main type that Factory spare adds for the spare raw mining of \p team (0 when Off). */
[[nodiscard]] int32_t AiEconomy_GetFactorySpareBonus(int32_t team);

/* True while the points chase of \p team is on (Points chase value): the team is 20% or more behind the leader in
 * victory points after turn 40, until it is within 10%. The state is updated once per turn on the first call, start
 * and end are written to the log. Always false when victory points do not decide the game.
 */
[[nodiscard]] bool AiEconomy_IsPointsChase(int32_t team);

/* Team \p team takes part in the race for victory points (pointsrace.hpp): Builder and Creeper (the test switch
 * points_race goes over it), never with the elimination victory.
 */
[[nodiscard]] bool AiEconomy_IsPointsRace(int32_t team);

/* forgets what was looked up for the race: a game begins or is loaded */
void AiEconomy_ClearPointsRace();

/* The eco-spheres the team needs to end the game with the most points (PointsRace_GetNeed()), 0 while it is ahead or
 * without the rule. Looked up once per turn from points and eco-spheres, which the Reports screen shows to every team.
 */
[[nodiscard]] int32_t AiEconomy_GetNeededSpheres(int32_t team);

/* the turns of this game so far in which the team was behind in the race */
[[nodiscard]] int32_t AiEconomy_GetPointsRaceTurns(int32_t team);

/* Game state for save files, a JSON text. */
[[nodiscard]] std::string AiEconomy_SaveState();
[[nodiscard]] bool AiEconomy_LoadState(const std::string& text);

/* Optional per-team Early / Mid / Late game-phase economy overrides (Stage 1, #167).
 * When active for a team, AiEconomy_Get() applies the current phase's non-empty overrides on top of the team's
 * base AiEconomyConfig. In Elimination victory mode, eco-sphere overrides are skipped automatically.
 */
struct AiEconomyPhaseOverrides {
    std::array<std::optional<int32_t>, AI_ECONOMY_COUNT> values{};
};

struct AiEconomyPhaseConfig {
    int32_t early_until{35};
    int32_t mid_until{75};
    AiEconomyPhaseOverrides early;
    AiEconomyPhaseOverrides mid;
    AiEconomyPhaseOverrides late;
};

void AiEconomy_SetTeamPhaseConfig(int32_t team, const std::optional<AiEconomyPhaseConfig>& config);
void AiEconomy_ClearAllPhaseConfigs();
[[nodiscard]] int32_t AiEconomy_ApplyPhaseOverride(int32_t value_id, int32_t base_value, int32_t turn,
                                                   int32_t victory_type, const AiEconomyPhaseConfig& phases);

#endif /* AIECONOMY_HPP */

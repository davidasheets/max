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

#include "aibuildspeed.hpp"

#include <algorithm>
#include <cstdint>
#include <string>

#include "ai.hpp"
#include "aieconomy.hpp"
#include "ailog.hpp"
#include "aiopening.hpp"
#include "aistores.hpp"
#include "autoplay.hpp"
#include "buildmenu.hpp"
#include "cargo.hpp"
#include "complex.hpp"
#include "economyreport.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "tasktowerchain.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

/* Early rush lasts for this many turns of the game */
constexpr int32_t AiBuildSpeed_RushTurns{20};

/* a speed and the reason for the log */
struct Decision {
    int32_t rate;
    const char* reason;
};

bool IsBuilderType(ResourceID type) { return type == CONSTRCT || type == ENGINEER; }

/* mines, power and storage: what the economy of the first turns is made of */
bool IsEconomyItem(ResourceID type) {
    return type == MININGST || type == POWGEN || type == POWERSTN || type == ADUMP || type == FDUMP || type == GOLDSM;
}

bool IsCombatUnit(uint16_t team, ResourceID type) {
    switch (type) {
        case CONSTRCT:
        case ENGINEER:
        case SURVEYOR:
        case SPLYTRCK:
        case FUELTRCK:
        case BULLDOZR:
        case REPAIR:
            return false;

        default:
            return UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[team], type)->GetAttribute(ATTRIB_ATTACK) >
                   0;
    }
}

/* the fastest speed the builder can do for the item, the material in its cargo (mobile builders) and the turns of the
 * item limit it
 */
int32_t GetMaxRate(UnitInfo* builder, ResourceID unit_type) {
    if (builder->GetUnitType() == TRAINHAL) {
        return 1;
    }

    const int32_t turns = BuildMenu_GetTurnsToBuild(unit_type, builder->team);
    const int32_t storage = (builder->flags & MOBILE_LAND_UNIT) ? builder->storage : INT16_MAX;

    return BuildMenu_GetMaxPossibleBuildRate(builder->GetUnitType(), turns, storage);
}

/* The raw material the complex of a factory keeps beyond the reserve is worth the whole item at \p rate, a mobile
 * builder pays the item from its own cargo.
 */
bool IsAffordable(UnitInfo* builder, ResourceID unit_type, int32_t rate, int32_t fixed_reserve = 0) {
    if (rate <= 1) {
        return true;
    }

    if (rate > GetMaxRate(builder, unit_type)) {
        return false;
    }

    if (builder->flags & MOBILE_LAND_UNIT) {
        return true;
    }

    Complex* const complex = builder->GetComplex();

    if (!complex) {
        return false;
    }

    Cargo materials;
    Cargo capacity;
    int32_t turns{0};

    complex->GetCargoInfo(materials, capacity);

    const int32_t cost = builder->GetTurnsToBuild(unit_type, rate, &turns);

    return materials.raw - cost >=
           (fixed_reserve > 0 ? fixed_reserve : std::max(50, static_cast<int32_t>(capacity.raw) / 4));
}

/* x4 if affordable, else x2 if affordable, else x1 */
int32_t GetFastestRate(UnitInfo* builder, ResourceID unit_type) {
    return IsAffordable(builder, unit_type, 4) ? 4 : IsAffordable(builder, unit_type, 2) ? 2 : 1;
}

/* the team mines less material or fuel per turn than its buildings use */
bool IsShort(uint16_t team) {
    const EconomyStats stats = EconomyReport_GetTeamStats(team);

    return stats[ECONOMY_RAW_MINED] < stats[ECONOMY_RAW_USED] || stats[ECONOMY_FUEL_MINED] < stats[ECONOMY_FUEL_USED];
}

/* another team that is still playing has more victory points */
bool IsBehind(uint16_t team) {
    for (int32_t other = PLAYER_TEAM_RED; other < PLAYER_TEAM_ALIEN; ++other) {
        const uint8_t type = UnitsManager_TeamInfo[other].team_type;

        if (other != team && type != TEAM_TYPE_NONE && type != TEAM_TYPE_ELIMINATED &&
            UnitsManager_TeamInfo[other].team_points > UnitsManager_TeamInfo[team].team_points) {
            return true;
        }
    }

    return false;
}

Decision ChooseByNeed(UnitInfo* builder, ResourceID unit_type) {
    const uint16_t team = builder->team;
    const bool is_mine = unit_type == MININGST;
    const bool reserve = TaskManager_NeedToReserveRawMaterials(team);

    if (reserve && !is_mine) {
        return {1, "material reserved"};
    }

    if (is_mine || unit_type == POWGEN || unit_type == POWERSTN) {
        if (IsShort(team) && IsAffordable(builder, unit_type, 4)) {
            return {4, "short of production"};
        }

        if (IsAffordable(builder, unit_type, 2)) {
            return {2, "mine or power"};
        }

        return {1, "mine or power, not affordable"};
    }

    if (!IsBuilderType(builder->GetUnitType()) && IsCombatUnit(team, unit_type) && IsBehind(team)) {
        if (IsAffordable(builder, unit_type, 2)) {
            return {2, "behind in points"};
        }

        return {1, "behind in points, not affordable"};
    }

    return {1, "no need"};
}

/* the stored raw material and the room for it, of the complex of a factory or of all complexes of the team */
void GetStoredRaw(UnitInfo* builder, int32_t& stored, int32_t& room) {
    stored = 0;
    room = 0;

    if (builder->flags & MOBILE_LAND_UNIT) {
        for (Complex* const complex : EconomyReport_GetComplexes(builder->team)) {
            Cargo materials;
            Cargo capacity;

            complex->GetCargoInfo(materials, capacity);

            stored += materials.raw;
            room += capacity.raw;
        }

    } else if (Complex* const complex = builder->GetComplex()) {
        Cargo materials;
        Cargo capacity;

        complex->GetCargoInfo(materials, capacity);

        stored = materials.raw;
        room = capacity.raw;
    }
}

/* the stores are fuller than \p x4_percent for x4 and \p x2_percent for x2 */
Decision ChooseBySurplus(UnitInfo* builder, ResourceID unit_type, int32_t x2_percent = AI_STORES_SPEND_X2,
                         int32_t x4_percent = AI_STORES_SPEND_X4) {
    int32_t stored;
    int32_t room;

    GetStoredRaw(builder, stored, room);

    const int32_t rate = AiStores_GetSpendRate(stored, room, x2_percent, x4_percent);

    if (rate == 4 && IsAffordable(builder, unit_type, 4)) {
        return {4, "very much stored"};
    }

    if (rate >= 2 && IsAffordable(builder, unit_type, 2)) {
        return {2, "much stored"};
    }

    return {1, "little stored"};
}

/* The extra raw per turn the factory uses at \p rate over x1 (the rates of the production balance, see
 * Cargo_GetRawConsumptionRate) */
int32_t GetExtraRawRate(UnitInfo* builder, int32_t rate) {
    return Cargo_GetRawConsumptionRate(builder->GetUnitType(), rate) -
           Cargo_GetRawConsumptionRate(builder->GetUnitType(), 1);
}

/* A factory goes x4 when the raw mining capacity of the team exceeds the raw its buildings use by the extra x4 costs,
 * x2 when by the extra x2 costs, and the complex keeps 50 material after the start. Everything else as By need.
 */
Decision ChooseBySpareMining(UnitInfo* builder, ResourceID unit_type) {
    if (!IsBuilderType(builder->GetUnitType()) && !(builder->flags & MOBILE_LAND_UNIT) &&
        builder->GetUnitType() != TRAINHAL && !TaskManager_NeedToReserveRawMaterials(builder->team)) {
        const int32_t spare = AiEconomy_GetSpareRaw(builder->team);

        if (spare >= GetExtraRawRate(builder, 4) && IsAffordable(builder, unit_type, 4, 50)) {
            return {4, "spare mining pays x4"};
        }

        if (spare >= GetExtraRawRate(builder, 2) && IsAffordable(builder, unit_type, 2, 50)) {
            return {2, "spare mining pays x2"};
        }

        return {1, "little spare mining"};
    }

    return ChooseByNeed(builder, unit_type);
}

/* item 298 (test switch fast_build): every item at the fastest affordable speed, the way a human player builds, unless
 * the team must reserve material. Affordable here keeps 50 raw in the complex of a factory (not a quarter of its room,
 * which holds back a large complex). x4 costs three times the material of x1 and x2 twice, so it is the first use of
 * material that would pile up.
 */
Decision ChooseFast(UnitInfo* builder, ResourceID unit_type) {
    if (TaskManager_NeedToReserveRawMaterials(builder->team)) {
        return ChooseByNeed(builder, unit_type);
    }

    if (IsAffordable(builder, unit_type, 4, 50)) {
        return {4, "fast build"};
    }

    if (IsAffordable(builder, unit_type, 2, 50)) {
        return {2, "fast build, x4 not affordable"};
    }

    return {1, "fast build, x2 not affordable"};
}

Decision ChooseEarlyRush(UnitInfo* builder, ResourceID unit_type) {
    if (GameManager_TurnCounter < AiBuildSpeed_RushTurns &&
        (IsEconomyItem(unit_type) || (!IsBuilderType(builder->GetUnitType()) && IsBuilderType(unit_type)))) {
        return {GetFastestRate(builder, unit_type), "early rush"};
    }

    return ChooseByNeed(builder, unit_type);
}

Decision ChooseMilitary(UnitInfo* builder, ResourceID unit_type, int32_t original_rate) {
    if (!IsBuilderType(builder->GetUnitType()) && IsCombatUnit(builder->team, unit_type)) {
        return {GetFastestRate(builder, unit_type), "combat unit"};
    }

    return {original_rate, "original rule"};
}

/* item 372 (AiEconomy_GetStoreRules()): stores as fast as the builder can, gold refineries at x2, and everything faster
 * while the stores for material are more than half or three quarters full
 */
Decision ChooseForStores(UnitInfo* builder, ResourceID unit_type, Decision decision) {
    const int32_t rules = AiEconomy_GetStoreRules(builder->team);

    // the choice x1 only means never faster
    if (AiEconomy_GetBuildSpeedMode(builder->team) == AI_BUILD_SPEED_X1_ONLY) {
        return decision;
    }

    if (((rules & AI_STORES_MATERIAL) && unit_type == ADUMP) || ((rules & AI_STORES_GOLD) && unit_type == GOLDSM)) {
        decision = {std::max(decision.rate, GetMaxRate(builder, unit_type)), "store"};
    }

    if ((rules & AI_STORES_GOLD) && unit_type == COMMTWR && decision.rate < 2 && IsAffordable(builder, unit_type, 2) &&
        !TaskManager_NeedToReserveRawMaterials(builder->team)) {
        decision = {2, "gold refinery"};
    }

    if (rules & AI_STORES_SPEND) {
        const Decision surplus = ChooseBySurplus(
            builder, unit_type, Autoplay_GetSwitch(builder->team, AUTOPLAY_SWITCH_SPEND_X2, AI_STORES_SPEND_X2),
            Autoplay_GetSwitch(builder->team, AUTOPLAY_SWITCH_SPEND_X4, AI_STORES_SPEND_X4));

        if (surplus.rate > decision.rate) {
            decision = surplus;
        }
    }

    return decision;
}

/* the cover of the opening: as fast as the material allows, a factory keeps 15 raw */
Decision ChooseUrgent(UnitInfo* builder, ResourceID unit_type) {
    const int32_t rate = IsAffordable(builder, unit_type, 4, 15) ? 4 : IsAffordable(builder, unit_type, 2, 15) ? 2 : 1;

    return {rate, "cover first"};
}

}  // namespace

int32_t AiBuildSpeed_GetLoad(UnitInfo* builder, ResourceID unit_type, int32_t demand) {
    if (!AiOpening_IsUrgent(builder->team, unit_type) &&
        AiOpening_GetFirstCoverRate(builder->team, unit_type) == 0 && !AiOpening_IsFastMine(builder->team, unit_type)) {
        return demand;
    }

    /* x4 costs three times the material of x1 */
    const int32_t room = builder->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
    const int32_t spare = AiEconomy_GetComingRaw(builder->team, 0) - 10 + builder->storage;

    return std::max(demand, std::min({demand * 3, room, spare}));
}

int32_t AiBuildSpeed_Choose(UnitInfo* builder, ResourceID unit_type, int32_t original_rate) {
    const int32_t mode = AiEconomy_GetBuildSpeedMode(builder->team);
    Decision decision{original_rate, "original rule"};

    switch (Autoplay_GetSwitch(builder->team, AUTOPLAY_SWITCH_FAST_BUILD, 0) > 0 ? -1 : mode) {
        case -1:
            decision = ChooseFast(builder, unit_type);
            break;

        case AI_BUILD_SPEED_X1_ONLY:
            decision = {1, "x1 only"};
            break;

        case AI_BUILD_SPEED_BY_NEED:
            decision = ChooseByNeed(builder, unit_type);
            break;

        case AI_BUILD_SPEED_PREFER_X4:
            decision = {GetFastestRate(builder, unit_type), "fastest affordable"};
            break;

        case AI_BUILD_SPEED_BY_SURPLUS:
            decision = ChooseBySurplus(builder, unit_type);
            break;

        case AI_BUILD_SPEED_EARLY_RUSH:
            decision = ChooseEarlyRush(builder, unit_type);
            break;

        case AI_BUILD_SPEED_MILITARY_X4:
            decision = ChooseMilitary(builder, unit_type, original_rate);
            break;

        case AI_BUILD_SPEED_BY_SPARE_MINING:
            decision = ChooseBySpareMining(builder, unit_type);
            break;

        default:
            /* Original keeps the speed of the old rules, whatever the builder can do */
            break;
    }

    decision = ChooseForStores(builder, unit_type, decision);

    if (AiOpening_IsUrgent(builder->team, unit_type)) {
        decision = ChooseUrgent(builder, unit_type);
    }

    if (const int32_t rate = AiOpening_GetFirstCoverRate(builder->team, unit_type); rate > decision.rate) {
        decision = {std::min(rate, GetMaxRate(builder, unit_type)), "first cover"};
    }

    if (const int32_t rate = GetMaxRate(builder, unit_type);
        rate > decision.rate && AiOpening_IsFastMine(builder->team, unit_type)) {
        decision = {rate, "first mines"};
    }

    if (const int32_t rate = TaskTowerChain_GetBuildRate(*builder); rate > 0) {
        decision = {std::max(1, std::min(rate, GetMaxRate(builder, unit_type))), "tower crew"};
    }

    if (mode != AI_BUILD_SPEED_ORIGINAL || Autoplay_GetSwitch(builder->team, AUTOPLAY_SWITCH_FAST_BUILD, 0) > 0) {
        decision.rate = std::max(1, std::min(decision.rate, GetMaxRate(builder, unit_type)));
    }

    [[maybe_unused]] const std::string mode_name = AiEconomy_GetValueText(AI_ECONOMY_BUILD_SPEED, mode);

    AILOG(log, "Build speed: team {}, mode {}, {} builds {} at x{} ({}).", builder->team + 1, mode_name,
          ResourceManager_GetUnit(builder->GetUnitType()).GetSingularName().data(),
          AiLog_GetUnitName(unit_type), decision.rate, decision.reason);

    return decision.rate;
}

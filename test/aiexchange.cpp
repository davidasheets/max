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

#include "aiexchange.hpp"

#include <gtest/gtest.h>

#include <cmath>

namespace {

AiUnitCombatStats MakeStats(ResourceID type, int16_t attack, int16_t shots, int16_t range, int16_t armor, int16_t hits,
                            int16_t speed, int16_t scan, int16_t cost, bool stationary = false) {
    AiUnitCombatStats s;
    s.unit_type = type;
    s.attack = attack;
    s.shots = shots;
    s.range = range;
    s.armor = armor;
    s.hits = hits;
    s.speed = speed;
    s.scan = scan;
    s.cost = cost;
    s.is_stationary = stationary;
    return s;
}

AiUnitCombatStats TankStats() { return MakeStats(TANK, 16, 1, 4, 12, 24, 6, 4, 12); }
AiUnitCombatStats ScoutStats() { return MakeStats(SCOUT, 6, 1, 4, 4, 12, 12, 9, 9); }
AiUnitCombatStats ArtilleryStats() { return MakeStats(ARTILLRY, 17, 1, 6, 4, 24, 6, 4, 12); }
AiUnitCombatStats MissllchStats() { return MakeStats(MISSLLCH, 18, 1, 10, 4, 16, 6, 4, 18); }
AiUnitCombatStats BomberStats() { return MakeStats(BOMBER, 20, 1, 3, 6, 20, 12, 6, 24); }
AiUnitCombatStats FighterStats() { return MakeStats(FIGHTER, 14, 1, 4, 4, 16, 14, 6, 18); }
AiUnitCombatStats SpFlakStats() { return MakeStats(SP_FLAK, 14, 2, 6, 6, 16, 6, 6, 15); }
AiUnitCombatStats SubmarineStats() { return MakeStats(SUBMARNE, 16, 1, 4, 6, 24, 6, 4, 18); }
AiUnitCombatStats GunTurretStats() { return MakeStats(GUNTURRT, 14, 1, 4, 12, 28, 0, 4, 12, true); }
AiUnitCombatStats AntiMsslStats() { return MakeStats(ANTIMSSL, 22, 1, 8, 10, 32, 0, 4, 18, true); }
AiUnitCombatStats AntiAirStats() { return MakeStats(ANTIAIR, 16, 2, 6, 8, 24, 0, 4, 12, true); }

}  // namespace

TEST(AiExchangeTest, SymmetricForcesEqualAndDoublingConcentrates) {
    const std::vector<AiForceEntry> four_tanks{{TankStats(), 4.0f}};
    const std::vector<AiForceEntry> eight_tanks{{TankStats(), 8.0f}};

    EXPECT_FLOAT_EQ(AiExchange_Value(four_tanks, four_tanks), 1.0f);
    const float doubled = AiExchange_Value(eight_tanks, four_tanks);
    EXPECT_GT(doubled, 2.5f);
}

TEST(AiExchangeTest, ArmorAboveAttackDealsMinimumDamage) {
    const AiUnitCombatStats peashooter = MakeStats(SCOUT, 4, 1, 4, 2, 12, 12, 6, 9);
    const AiUnitCombatStats fortress = MakeStats(TANK, 16, 1, 4, 20, 24, 6, 4, 12);

    const float e = AiExchange_Value({{peashooter, 4.0f}}, {{fortress, 4.0f}});
    EXPECT_LT(e, 0.35f);
}

TEST(AiExchangeTest, RespectsDomainAndBomberSubmarineRules) {
    // Artillery cannot hit aircraft; AA cannot hit tanks
    EXPECT_FLOAT_EQ(AiExchange_Value({{ArtilleryStats(), 4.0f}}, {{FighterStats(), 4.0f}}), 0.0f);
    EXPECT_FLOAT_EQ(AiExchange_Value({{SpFlakStats(), 4.0f}}, {{TankStats(), 4.0f}}), 0.0f);

    // Bombers deal half attack against submarines; pair both sides with an AntiAir turret so lost_a > 0 (no clamp to 8)
    const AiUnitCombatStats surface_proxy = MakeStats(TANK, 16, 1, 4, 6, 24, 6, 4, 18);
    const float vs_sub =
        AiExchange_Value({{BomberStats(), 4.0f}}, {{SubmarineStats(), 3.0f}, {AntiAirStats(), 1.0f}});
    const float vs_surface =
        AiExchange_Value({{BomberStats(), 4.0f}}, {{surface_proxy, 3.0f}, {AntiAirStats(), 1.0f}});
    EXPECT_GT(vs_sub, 0.0f);
    EXPECT_LT(vs_sub, vs_surface);
}

TEST(AiExchangeTest, StandoffAgainstTurretDependsOnLeakAndSpotter) {
    const std::vector<AiForceEntry> arty{{ArtilleryStats(), 4.0f}};
    const std::vector<AiForceEntry> turrets{{GunTurretStats(), 4.0f}};

    AiExchangeParams low_leak;
    low_leak.stand_off_leak = 0.2f;
    AiExchangeParams no_bonus;
    no_bonus.stand_off_leak = 1.0f;

    const float e_standoff = AiExchange_Value(arty, turrets, true, low_leak);
    const float e_no_bonus = AiExchange_Value(arty, turrets, true, no_bonus);
    EXPECT_GT(e_standoff, e_no_bonus * 1.5f);

    // Without a spotter, artillery's scan (4) clamps its range (6) down to the turret's range (4)
    const float e_blind = AiExchange_Value(arty, turrets, false, low_leak);
    EXPECT_LT(e_blind, e_standoff);
}

TEST(AiExchangeTest, UntargetableUnitHasZeroMarginalValue) {
    // Bug B regression: adding a Fighter against ground-only Tanks must yield 0 marginal value
    const std::vector<AiForceEntry> tanks{{TankStats(), 10.0f}};
    const float m_fighter = AiExchange_MarginalValue(tanks, tanks, FighterStats());
    const float m_tank = AiExchange_MarginalValue(tanks, tanks, TankStats());
    EXPECT_FLOAT_EQ(m_fighter, 0.0f);
    EXPECT_GT(m_tank, 0.0f);
}

TEST(AiExchangeTest, ExcessAntiAirDropsNearZeroOnceRareAirIsCovered) {
    // Bug A regression: against 100 Tanks + 1 Bomber, once A already has AA, another Fighter adds almost nothing
    const std::vector<AiForceEntry> enemy{{TankStats(), 100.0f}, {BomberStats(), 1.0f}};
    const std::vector<AiForceEntry> own_with_aa{{TankStats(), 20.0f}, {FighterStats(), 2.0f}};

    const float m_fighter = AiExchange_MarginalValue(own_with_aa, enemy, FighterStats());
    const float m_tank = AiExchange_MarginalValue(own_with_aa, enemy, TankStats());
    EXPECT_GT(m_tank, m_fighter * 3.0f);
}

TEST(AiExchangeTest, MarginalValueRanksExpectedCounters) {
    // Air-heavy enemy: Fighter / SpFlak beat Tank
    const std::vector<AiForceEntry> air_enemy{{BomberStats(), 6.0f}, {FighterStats(), 4.0f}};
    const std::vector<AiForceEntry> own_small{{TankStats(), 3.0f}, {FighterStats(), 1.0f}};
    EXPECT_GT(AiExchange_MarginalValue(own_small, air_enemy, FighterStats()),
              AiExchange_MarginalValue(own_small, air_enemy, TankStats()));
    EXPECT_GT(AiExchange_MarginalValue(own_small, air_enemy, SpFlakStats()),
              AiExchange_MarginalValue(own_small, air_enemy, TankStats()));

    // Turret line: Artillery / Missllch outrange GunTurret; Missllch also outranges AntiMssl (range 8)
    const std::vector<AiForceEntry> turret_enemy{{GunTurretStats(), 6.0f}};
    EXPECT_GT(AiExchange_MarginalValue({{TankStats(), 4.0f}}, turret_enemy, ArtilleryStats()),
              AiExchange_MarginalValue({{TankStats(), 4.0f}}, turret_enemy, TankStats()));
    EXPECT_GT(AiExchange_MarginalValue({{TankStats(), 4.0f}}, turret_enemy, MissllchStats()),
              AiExchange_MarginalValue({{TankStats(), 4.0f}}, turret_enemy, TankStats()));

    const std::vector<AiForceEntry> antimssl_enemy{{AntiMsslStats(), 6.0f}};
    EXPECT_GT(AiExchange_MarginalValue({{TankStats(), 4.0f}}, antimssl_enemy, MissllchStats()),
              AiExchange_MarginalValue({{TankStats(), 4.0f}}, antimssl_enemy, TankStats()));

    // Tanks: Tank beats Scout per material
    const std::vector<AiForceEntry> tank_enemy{{TankStats(), 6.0f}};
    EXPECT_GT(AiExchange_MarginalValue({{TankStats(), 4.0f}}, tank_enemy, TankStats()),
              AiExchange_MarginalValue({{TankStats(), 4.0f}}, tank_enemy, ScoutStats()));
}

TEST(AiExchangeTest, LowSampleEnemyStillProducesPositiveMarginalValue) {
    // 20 own units vs 1 spotted enemy unit: material matching keeps MarginalValue responsive instead of saturating
    const std::vector<AiForceEntry> own{{TankStats(), 20.0f}};
    const std::vector<AiForceEntry> one_enemy{{TankStats(), 1.0f}};
    EXPECT_GT(AiExchange_MarginalValue(own, one_enemy, TankStats()), 0.0f);
}

TEST(AiExchangeTest, UpgradeValueModelsShotsSmoothRangeAndIgnoresUnmodeledTopics) {
    const std::vector<AiForceEntry> own_tanks{{TankStats(), 6.0f}};
    const std::vector<AiForceEntry> enemy_tanks{{TankStats(), 6.0f}};
    const float shots_val = AiExchange_UpgradeValue(own_tanks, enemy_tanks, TANK, RESEARCH_TOPIC_SHOTS, 1, 10);
    EXPECT_GT(shots_val, 0.05f);

    // Multi-step range upgrade against range-8 AntiMssl: 6 -> 7 is positive, 8 -> 9 jumps higher
    const std::vector<AiForceEntry> arty_r6{{MakeStats(ARTILLRY, 17, 1, 6, 4, 24, 6, 12, 12), 4.0f}};
    const std::vector<AiForceEntry> arty_r8{{MakeStats(ARTILLRY, 17, 1, 8, 4, 24, 6, 12, 12), 4.0f}};
    const std::vector<AiForceEntry> enemy_turret{{AntiMsslStats(), 4.0f}};

    const float step_6_to_7 = AiExchange_UpgradeValue(arty_r6, enemy_turret, ARTILLRY, RESEARCH_TOPIC_RANGE, 1, 10);
    const float step_8_to_9 = AiExchange_UpgradeValue(arty_r8, enemy_turret, ARTILLRY, RESEARCH_TOPIC_RANGE, 1, 10);
    EXPECT_GT(step_6_to_7, 0.0f);
    EXPECT_GT(step_8_to_9, step_6_to_7);

    // Unmodeled topics return 0
    EXPECT_FLOAT_EQ(AiExchange_UpgradeValue(own_tanks, enemy_tanks, TANK, RESEARCH_TOPIC_SPEED, 1, 10), 0.0f);
    EXPECT_FLOAT_EQ(AiExchange_UpgradeValue(own_tanks, enemy_tanks, TANK, RESEARCH_TOPIC_COST, 1, 10), 0.0f);
}

TEST(AiExchangeTest, EmptyForcesProduceFiniteDefinedValues) {
    const std::vector<AiForceEntry> tanks{{TankStats(), 4.0f}};
    AiExchangeParams params;

    EXPECT_FLOAT_EQ(AiExchange_Value({}, {}, true, params), 1.0f);
    EXPECT_FLOAT_EQ(AiExchange_Value(tanks, {}, true, params), params.max_exchange);
    EXPECT_FLOAT_EQ(AiExchange_Value({}, tanks, true, params), 0.0f);

    const float m_empty_a = AiExchange_MarginalValue({}, tanks, TankStats(), true, params);
    EXPECT_TRUE(std::isfinite(m_empty_a));
    EXPECT_GT(m_empty_a, 0.0f);
    EXPECT_FLOAT_EQ(AiExchange_MarginalValue(tanks, {}, TankStats(), true, params), 0.0f);
    EXPECT_FLOAT_EQ(AiExchange_UpgradeValue({}, tanks, TANK, RESEARCH_TOPIC_ATTACK, 1, 10), 0.0f);
}

TEST(AiExchangeTest, CounterMultipliersShrinkWithConfidenceAndLeaveUnarmedNeutral) {
    const std::vector<AiForceEntry> own{{TankStats(), 4.0f}, {FighterStats(), 1.0f}};
    const std::vector<AiForceEntry> air_enemy{{BomberStats(), 6.0f}, {FighterStats(), 4.0f}};
    const AiUnitCombatStats scanner = MakeStats(SCANNER, 0, 0, 0, 4, 16, 8, 9, 10);
    const std::vector<AiUnitCombatStats> cands{FighterStats(), TankStats(), scanner};

    const std::vector<int32_t> full_c = AiExchange_ComputeCounterMultipliers(own, air_enemy, cands, 1.0f);
    const std::vector<int32_t> half_c = AiExchange_ComputeCounterMultipliers(own, air_enemy, cands, 0.5f);
    const std::vector<int32_t> zero_c = AiExchange_ComputeCounterMultipliers(own, air_enemy, cands, 0.0f);

    ASSERT_EQ(full_c.size(), 3u);
    EXPECT_EQ(full_c[2], 100);
    EXPECT_EQ(half_c[2], 100);
    EXPECT_EQ(zero_c[0], 100);
    EXPECT_EQ(zero_c[1], 100);
    EXPECT_GT(full_c[0], full_c[1]);
    EXPECT_LT(std::abs(half_c[0] - 100), std::abs(full_c[0] - 100));
    EXPECT_GE(full_c[1], 70);
    EXPECT_LE(full_c[0], 175);
}

TEST(AiExchangeTest, UpgradeMultipliersProtectUnmodeledTopicsAndRankBreakpoints) {
    const std::vector<AiForceEntry> own{{TankStats(), 6.0f}, {MakeStats(RADAR, 0, 0, 0, 6, 30, 0, 14, 12, true), 2.0f}};
    const std::vector<AiForceEntry> enemy{{TankStats(), 6.0f}};

    const std::vector<AiUpgradeCandidate> cands{
        {TANK, RESEARCH_TOPIC_SHOTS, 1, 10},
        {TANK, RESEARCH_TOPIC_ATTACK, 1, 10},
        {TANK, RESEARCH_TOPIC_SPEED, 1, 10},
        {RADAR, RESEARCH_TOPIC_SCAN, 1, 10},
        {BOMBER, RESEARCH_TOPIC_ATTACK, 1, 10},  // unfielded
    };

    const std::vector<int32_t> mults = AiExchange_ComputeUpgradeMultipliers(own, enemy, cands, 1.0f);
    ASSERT_EQ(mults.size(), 5u);
    EXPECT_GT(mults[0], mults[1]);  // shots > attack
    EXPECT_EQ(mults[2], 100);       // speed unmodeled
    EXPECT_EQ(mults[3], 100);       // radar scan >= range
    EXPECT_EQ(mults[4], 100);       // unfielded unit type
}

TEST(AiExchangeTest, ResearchMultipliersLeaveSpeedAndCostNeutral) {
    const std::vector<AiForceEntry> own{{TankStats(), 5.0f}, {ArtilleryStats(), 4.0f}};
    const std::vector<AiForceEntry> enemy{{GunTurretStats(), 6.0f}};

    const auto mults = AiExchange_ComputeResearchMultipliers(own, enemy, 1.0f);
    EXPECT_EQ(mults[RESEARCH_TOPIC_SPEED], 100);
    EXPECT_EQ(mults[RESEARCH_TOPIC_COST], 100);
    EXPECT_GE(mults[RESEARCH_TOPIC_SHOTS], 100);
    EXPECT_LE(mults[RESEARCH_TOPIC_SHOTS], 175);
}

TEST(AiExchangeTest, RequiredCommitExchangeGrowsWithStaleIntel) {
    EXPECT_FLOAT_EQ(AiExchange_RequiredCommitExchange(1.2f, 1.0f), 1.2f);
    EXPECT_FLOAT_EQ(AiExchange_RequiredCommitExchange(1.2f, 0.5f), 1.5f);
    EXPECT_FLOAT_EQ(AiExchange_RequiredCommitExchange(1.2f, 0.0f), 1.8f);
}

TEST(AiExchangeTest, ScaledShareBisectsAndGuardsDomainMismatch) {
    const std::vector<AiForceEntry> own_tanks{{TankStats(), 30.0f}};  // 1080 mat
    const std::vector<AiForceEntry> def_turrets{{GunTurretStats(), 10.0f}};  // 240 mat

    const int32_t share = AiExchange_ComputeScaledShare(own_tanks, def_turrets, 1.2f, 600, 1200);
    EXPECT_GE(share, 600);
    EXPECT_LE(share, 1200);

    // Stronger defense requests a larger share than weaker defense
    const std::vector<AiForceEntry> big_def{{GunTurretStats(), 25.0f}};
    const int32_t big_share = AiExchange_ComputeScaledShare(own_tanks, big_def, 1.2f, 600, 2000);
    EXPECT_GT(big_share, share);

    // Domain mismatch (tanks vs bombers only) returns min_share instead of max_share
    const std::vector<AiForceEntry> air_only{{BomberStats(), 5.0f}};
    EXPECT_EQ(AiExchange_ComputeScaledShare(own_tanks, air_only, 1.2f, 600, 2000), 600);
    EXPECT_EQ(AiExchange_ComputeScaledShare({}, def_turrets, 1.2f, 600, 2000), 600);
}

TEST(AiExchangeTest, RepairByTripValueBalancesThreatDistanceAndHardFloor) {
    // Hard floor: 20% HP on a completely safe square still repairs
    EXPECT_TRUE(AiExchange_ShouldRepairByTripValue(5, 24, 36, 0, 10, false, true));

    // 50% HP on safe square: repairs when depot is 1 turn away, stays fighting when 5 turns away
    EXPECT_TRUE(AiExchange_ShouldRepairByTripValue(12, 24, 36, 0, 1, false, true));
    EXPECT_FALSE(AiExchange_ShouldRepairByTripValue(12, 24, 36, 0, 5, false, true));

    // 50% HP under lethal threat repairs even 5 turns away
    EXPECT_TRUE(AiExchange_ShouldRepairByTripValue(12, 24, 36, 20, 5, false, true));

    // No reachable site falls back to 25% / 50% rule
    EXPECT_FALSE(AiExchange_ShouldRepairByTripValue(10, 24, 36, 20, -1, false, false));
    EXPECT_TRUE(AiExchange_ShouldRepairByTripValue(5, 24, 36, 0, -1, false, false));
}

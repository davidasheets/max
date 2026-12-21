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

#include "aienemymodel.hpp"

#include <gtest/gtest.h>

#include <algorithm>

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

AiEnemyObservation MakeObs(uint32_t id, uint16_t team, const AiUnitCombatStats& stats, int16_t x, int16_t y,
                           int32_t turn, bool visible = true) {
    AiEnemyObservation obs;
    obs.unit_id = id;
    obs.enemy_team = team;
    obs.stats = stats;
    obs.x = x;
    obs.y = y;
    obs.last_seen_turn = turn;
    obs.visible = visible;
    return obs;
}

AiUnitCombatStats TankStats() { return MakeStats(TANK, 16, 1, 4, 12, 24, 6, 4, 12); }
AiUnitCombatStats ScoutStats() { return MakeStats(SCOUT, 6, 1, 4, 4, 12, 12, 9, 9); }
AiUnitCombatStats ArtilleryStats() { return MakeStats(ARTILLRY, 17, 1, 6, 4, 24, 6, 4, 12); }
AiUnitCombatStats MissllchStats() { return MakeStats(MISSLLCH, 18, 1, 10, 4, 16, 6, 4, 18); }
AiUnitCombatStats BomberStats() { return MakeStats(BOMBER, 20, 1, 3, 6, 20, 12, 6, 24); }
AiUnitCombatStats FighterStats() { return MakeStats(FIGHTER, 14, 1, 4, 4, 16, 14, 6, 18); }
AiUnitCombatStats SpFlakStats() { return MakeStats(SP_FLAK, 14, 2, 6, 6, 16, 6, 6, 15); }
AiUnitCombatStats CorvetteStats() { return MakeStats(CORVETTE, 14, 1, 4, 8, 28, 8, 6, 16); }
AiUnitCombatStats SubmarineStats() { return MakeStats(SUBMARNE, 16, 1, 4, 6, 24, 6, 4, 18); }
AiUnitCombatStats CommandoStats() { return MakeStats(COMMANDO, 8, 1, 3, 2, 8, 6, 4, 12); }
AiUnitCombatStats InfantryStats() { return MakeStats(INFANTRY, 6, 1, 3, 2, 8, 4, 5, 9); }
AiUnitCombatStats GunTurretStats() { return MakeStats(GUNTURRT, 14, 1, 4, 12, 28, 0, 4, 12, true); }
AiUnitCombatStats AntiMsslStats() { return MakeStats(ANTIMSSL, 22, 1, 9, 10, 32, 0, 4, 18, true); }
AiUnitCombatStats AntiAirStats() { return MakeStats(ANTIAIR, 16, 2, 6, 8, 24, 0, 4, 12, true); }

}  // namespace

TEST(AiEnemyModelTest, ClassifiesAllUnitClasses) {
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(TANK), AI_ENEMY_CLASS_LAND_HEAVY);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(SCOUT), AI_ENEMY_CLASS_LAND_LIGHT);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(INFANTRY), AI_ENEMY_CLASS_LAND_LIGHT);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(ARTILLRY), AI_ENEMY_CLASS_ARTILLERY);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(MISSLLCH), AI_ENEMY_CLASS_ARTILLERY);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(BOMBER), AI_ENEMY_CLASS_AIR);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(FIGHTER), AI_ENEMY_CLASS_AIR);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(BATTLSHP), AI_ENEMY_CLASS_SEA);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(CORVETTE), AI_ENEMY_CLASS_SEA);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(GUNTURRT), AI_ENEMY_CLASS_TURRET_GUN);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(ARTYTRRT), AI_ENEMY_CLASS_TURRET_GUN);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(ANTIAIR), AI_ENEMY_CLASS_TURRET_AA);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(SP_FLAK), AI_ENEMY_CLASS_TURRET_AA);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(ANTIMSSL), AI_ENEMY_CLASS_TURRET_MISSILE);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(COMMANDO), AI_ENEMY_CLASS_STEALTH);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(SUBMARNE), AI_ENEMY_CLASS_STEALTH);
    EXPECT_EQ(AiEnemyModel_ClassifyUnit(MININGST), AI_ENEMY_CLASS_ECONOMY);
}

TEST(AiEnemyModelTest, TracksDecayPruningTurretsAndSeenDestroyed) {
    AiEnemyModel model;
    std::vector<AiEnemyObservation> spotted;
    spotted.push_back(MakeObs(1, 1, TankStats(), 10, 10, 5, true));
    spotted.push_back(MakeObs(2, 1, GunTurretStats(), 20, 20, 5, true));
    spotted.push_back(MakeObs(3, 2, AntiAirStats(), 22, 20, 5, true));

    model.SyncFromSpotted(spotted, 5);
    EXPECT_EQ(model.GetObservationCount(), 3u);
    EXPECT_FLOAT_EQ(model.GetAllEnemies().total_combat_cost, 36.0f);
    EXPECT_EQ(model.GetKnownTurrets().size(), 2u);
    EXPECT_EQ(model.CountTurretsNear(21, 20, 3, false), 2);
    EXPECT_EQ(model.CountTurretsNear(21, 20, 3, true), 1);
    EXPECT_TRUE(model.IsCoveredByKnownTurret(23, 20, false));
    EXPECT_TRUE(model.IsCoveredByKnownTurret(27, 20, true));
    EXPECT_FALSE(model.IsCoveredByKnownTurret(27, 20, false));
    EXPECT_EQ(model.GetAllEnemies().max_turret_range, 4);

    // Per-enemy summaries stay separate
    ASSERT_NE(model.GetEnemy(1), nullptr);
    ASSERT_NE(model.GetEnemy(2), nullptr);
    EXPECT_FLOAT_EQ(model.GetEnemy(1)->total_combat_cost, 24.0f);
    EXPECT_FLOAT_EQ(model.GetEnemy(2)->total_combat_cost, 12.0f);

    // Material: mobile units 3 a build turn, stationary 2
    EXPECT_FLOAT_EQ(model.GetAllEnemies().total_combat_material, 12.0f * 3 + 12.0f * 2 + 12.0f * 2);
    EXPECT_EQ(model.GetEnemyMilitaryAndDefenseCost(1), 12 * 3 + 12 * 2);
    EXPECT_EQ(model.GetEnemyMilitaryAndDefenseCost(PLAYER_TEAM_MAX), 12 * 3 + 12 * 2);  // the strongest team

    // Mobile unit out of sight but still spotted (remembered by the team) decays
    std::vector<AiEnemyObservation> later_spotted{MakeObs(1, 1, TankStats(), 10, 10, 5, false), spotted[1]};
    model.SyncFromSpotted(later_spotted, 15);
    EXPECT_EQ(model.GetObservationCount(), 2u);  // AA turret dropped when absent from spotted
    EXPECT_LT(model.GetEnemy(1)->class_cost[AI_ENEMY_CLASS_LAND_HEAVY], 12.0f);
    EXPECT_GT(model.GetEnemy(1)->class_cost[AI_ENEMY_CLASS_LAND_HEAVY], 0.0f);

    // Forgotten by the team (gone from the spotted list): gone from the model
    later_spotted.erase(later_spotted.begin());
    model.SyncFromSpotted(later_spotted, 31);
    EXPECT_EQ(model.GetObservationCount(), 1u);

    // Seen destroyed removes immediately
    model.RemoveSeenDestroyed(2);
    EXPECT_EQ(model.GetObservationCount(), 0u);
    EXPECT_TRUE(model.GetKnownTurrets().empty());
}

TEST(AiEnemyModelTest, TracksStatDeficitShares) {
    AiEnemyModel model;
    AiEnemyObservation obs = MakeObs(1, 1, TankStats(), 10, 10, 5, true);
    obs.stats.range = 6;
    obs.stats.attack = 20;
    obs.stats.armor = 14;
    obs.stats.scan = 6;
    obs.own_reference = TankStats();
    obs.has_own_reference = true;

    model.SyncFromSpotted({obs}, 5);
    const auto& s = model.GetAllEnemies();
    EXPECT_FLOAT_EQ(s.better_range_share, 1.0f);
    EXPECT_FLOAT_EQ(s.better_attack_share, 1.0f);
    EXPECT_FLOAT_EQ(s.better_armor_share, 1.0f);
    EXPECT_FLOAT_EQ(s.better_scan_share, 1.0f);
}

TEST(AiEnemyModelTest, CounterMultipliersFavorAirDefenseVsAirAndCapVsGround) {
    AiEnemyModel air_enemy;
    air_enemy.SyncFromSpotted({MakeObs(1, 1, BomberStats(), 10, 10, 10), MakeObs(2, 1, FighterStats(), 12, 10, 10)},
                              10);

    const std::vector<AiUnitCombatStats> candidates = {TankStats(), FighterStats(), SpFlakStats()};
    const auto air_mults = air_enemy.ComputeCounterMultipliers(candidates);
    ASSERT_EQ(air_mults.size(), 3u);
    EXPECT_GT(air_mults[1], air_mults[0]);
    EXPECT_GT(air_mults[2], air_mults[0]);

    const auto air_seeds = air_enemy.GetSeedCounterUnits(true);
    EXPECT_NE(std::find(air_seeds.begin(), air_seeds.end(), FIGHTER), air_seeds.end());
    EXPECT_NE(std::find(air_seeds.begin(), air_seeds.end(), SP_FLAK), air_seeds.end());

    // Zero-air enemy caps pure AA at 60%
    AiEnemyModel ground_enemy;
    ground_enemy.SyncFromSpotted({MakeObs(1, 1, TankStats(), 10, 10, 10), MakeObs(2, 1, TankStats(), 11, 10, 10)}, 10);
    const auto ground_mults = ground_enemy.ComputeCounterMultipliers(candidates);
    EXPECT_EQ(ground_mults[1], 60);
    EXPECT_EQ(ground_mults[2], 60);
}

TEST(AiEnemyModelTest, CounterMultipliersHandleTurretsAaAndStealth) {
    AiEnemyModel turtle;
    turtle.SyncFromSpotted({MakeObs(1, 1, GunTurretStats(), 10, 10, 10), MakeObs(2, 1, AntiMsslStats(), 11, 10, 10)},
                           10);
    const std::vector<AiUnitCombatStats> candidates = {ScoutStats(), MissllchStats(), BomberStats(), ArtilleryStats()};
    const auto mults_no_aa = turtle.ComputeCounterMultipliers(candidates);
    EXPECT_GT(mults_no_aa[1], mults_no_aa[0]);  // MISSLLCH outscores SCOUT vs turrets
    EXPECT_GT(mults_no_aa[2], mults_no_aa[0]);  // BOMBER shines without AA

    // Adding heavy AA suppresses BOMBER
    turtle.SyncFromSpotted({MakeObs(1, 1, GunTurretStats(), 10, 10, 10), MakeObs(2, 1, AntiMsslStats(), 11, 10, 10),
                            MakeObs(3, 1, AntiAirStats(), 12, 10, 10), MakeObs(4, 1, AntiAirStats(), 13, 10, 10)},
                           10);
    const auto mults_with_aa = turtle.ComputeCounterMultipliers(candidates);
    EXPECT_LT(mults_with_aa[2], mults_no_aa[2]);

    // Stealth seeds
    AiEnemyModel stealth;
    stealth.SyncFromSpotted({MakeObs(1, 1, SubmarineStats(), 5, 5, 10), MakeObs(2, 1, CommandoStats(), 8, 8, 10)}, 10);
    const auto seeds = stealth.GetSeedCounterUnits(true);
    EXPECT_NE(std::find(seeds.begin(), seeds.end(), CORVETTE), seeds.end());
    EXPECT_NE(std::find(seeds.begin(), seeds.end(), INFANTRY), seeds.end());
}

TEST(AiEnemyModelTest, RecommendStrategyRespectsMapEnemyAndHysteresis) {
    // Low intel -> no switch
    AiEnemyModel small;
    small.SyncFromSpotted({MakeObs(1, 1, TankStats(), 10, 10, 5)}, 5);
    EXPECT_EQ(small.RecommendStrategy(AI_STRATEGY_COMBINED_ARMS, AI_MAP_KIND_CONTINENT, true),
              AI_STRATEGY_COMBINED_ARMS);

    // Ground/turrets with no AA (>= 36 cost) -> recommends AIR
    AiEnemyModel no_aa;
    no_aa.SyncFromSpotted({MakeObs(1, 1, GunTurretStats(), 10, 10, 20), MakeObs(2, 1, AntiMsslStats(), 11, 10, 20),
                           MakeObs(3, 1, TankStats(), 12, 10, 20)},
                          20);
    EXPECT_EQ(no_aa.RecommendStrategy(AI_STRATEGY_DEFENSIVE, AI_MAP_KIND_ISLANDS, true), AI_STRATEGY_AIR);

    // Heavy AA + turrets -> avoids AIR, picks MISSILES
    AiEnemyModel aa_turtle;
    aa_turtle.SyncFromSpotted(
        {MakeObs(1, 1, GunTurretStats(), 10, 10, 25), MakeObs(2, 1, AntiMsslStats(), 11, 10, 25),
         MakeObs(3, 1, AntiAirStats(), 12, 10, 25), MakeObs(4, 1, AntiAirStats(), 13, 10, 25),
         MakeObs(5, 1, AntiMsslStats(), 14, 10, 25)},
        25);
    EXPECT_EQ(aa_turtle.RecommendStrategy(AI_STRATEGY_AIR, AI_MAP_KIND_CONTINENT, false), AI_STRATEGY_MISSILES);

    // Fortress / Vanguard on ISLANDS do NOT blindly switch to SEA without a heavy naval enemy
    AiEnemyModel land_on_island;
    land_on_island.SyncFromSpotted(
        {MakeObs(1, 1, TankStats(), 10, 10, 25), MakeObs(2, 1, TankStats(), 11, 10, 25),
         MakeObs(3, 1, TankStats(), 12, 10, 25), MakeObs(4, 1, TankStats(), 13, 10, 25)},
        25);
    EXPECT_NE(land_on_island.RecommendStrategy(AI_STRATEGY_FORTRESS, AI_MAP_KIND_ISLANDS, true), AI_STRATEGY_SEA);
    EXPECT_NE(land_on_island.RecommendStrategy(AI_STRATEGY_VANGUARD, AI_MAP_KIND_ISLANDS, true), AI_STRATEGY_SEA);

    // Heavy Air does NOT trigger a switch into FAST_ATTACK
    AiEnemyModel air_swarm;
    air_swarm.SyncFromSpotted(
        {MakeObs(1, 1, BomberStats(), 10, 10, 25), MakeObs(2, 1, FighterStats(), 11, 10, 25),
         MakeObs(3, 1, GunTurretStats(), 12, 10, 25)},
        25);
    EXPECT_NE(air_swarm.RecommendStrategy(AI_STRATEGY_MISSILES, AI_MAP_KIND_CONTINENT, false), AI_STRATEGY_FAST_ATTACK);

    // Sea map with naval enemy -> picks SEA; landlocked map -> never SEA
    AiEnemyModel naval;
    naval.SyncFromSpotted({MakeObs(1, 1, MakeStats(BATTLSHP, 20, 1, 8, 14, 40, 6, 6, 24), 5, 5, 25),
                           MakeObs(2, 1, CorvetteStats(), 6, 5, 25)},
                          25);
    EXPECT_EQ(naval.RecommendStrategy(AI_STRATEGY_COMBINED_ARMS, AI_MAP_KIND_ISLANDS, true), AI_STRATEGY_SEA);
    EXPECT_NE(naval.RecommendStrategy(AI_STRATEGY_COMBINED_ARMS, AI_MAP_KIND_CONTINENT, false), AI_STRATEGY_SEA);
}

TEST(AiEnemyModelTest, ResearchAndUpgradeBreakpointsAndGoldReserve) {
    AiEnemyModel model;
    AiEnemyObservation turret = MakeObs(1, 1, AntiMsslStats(), 10, 10, 30);
    turret.own_reference = MakeStats(ANTIMSSL, 18, 1, 7, 10, 32, 0, 4, 18, true);
    turret.has_own_reference = true;
    AiEnemyObservation commando = MakeObs(2, 1, CommandoStats(), 12, 10, 30);
    model.SyncFromSpotted({turret, commando}, 30);

    // Research weights respond to deficits & stealth with bounded multipliers (<= 170)
    EXPECT_EQ(model.GetResearchWeightPercent(RESEARCH_TOPIC_RANGE, 8, 14, 8, 30), 165);
    EXPECT_EQ(model.GetResearchWeightPercent(RESEARCH_TOPIC_SCAN, 8, 14, 8, 30), 155);
    EXPECT_EQ(model.GetResearchWeightPercent(RESEARCH_TOPIC_ATTACK, 8, 9, 8, 30), 165);
    EXPECT_EQ(model.GetResearchWeightPercent(RESEARCH_TOPIC_ARMOR, 8, 14, 8, 30), 160);  // better_attack_share = 1.0 (clamped)
    EXPECT_EQ(model.GetResearchWeightPercent(RESEARCH_TOPIC_SHOTS, 8, 14, 8, 30), 100);
    EXPECT_EQ(model.GetResearchWeightPercent(RESEARCH_TOPIC_SHOTS, 8, 14, 8, 45), 125);

    // ARMOR does NOT lock high when enemy has no attack advantage over own reference
    AiEnemyModel equal_attack;
    AiEnemyObservation eq_tank = MakeObs(10, 1, TankStats(), 10, 10, 30);
    eq_tank.own_reference = TankStats();
    eq_tank.has_own_reference = true;
    equal_attack.SyncFromSpotted({eq_tank}, 30);
    EXPECT_EQ(equal_attack.GetResearchWeightPercent(RESEARCH_TOPIC_ARMOR, 8, 14, 4, 30), 100);

    // Shots 1 -> 2 gets 260%
    EXPECT_EQ(model.GetUpgradeBreakpointPercent(TankStats(), RESEARCH_TOPIC_SHOTS, 1), 260);
    // Range crossing max_turret_range (9 -> 10) gets 250%
    AiUnitCombatStats missl = MissllchStats();
    missl.range = 9;
    EXPECT_EQ(model.GetUpgradeBreakpointPercent(missl, RESEARCH_TOPIC_RANGE, 1), 250);
    // Armor crossing common_enemy_attack (22) - 1 gets 210%; >= 22 drops to 50%
    AiUnitCombatStats high_armor = TankStats();
    high_armor.armor = 16;
    EXPECT_EQ(model.GetUpgradeBreakpointPercent(high_armor, RESEARCH_TOPIC_ARMOR, 2), 210);
    EXPECT_EQ(model.GetUpgradeBreakpointPercent(MakeStats(TANK, 16, 1, 4, 24, 24, 6, 4, 12), RESEARCH_TOPIC_ARMOR, 2),
              50);
    // Speed crossing 6 gets 150%
    AiUnitCombatStats slow = TankStats();
    slow.speed = 5;
    EXPECT_EQ(model.GetUpgradeBreakpointPercent(slow, RESEARCH_TOPIC_SPEED, 1), 150);

    // Gold reserve by resource richness (Plan 14 fix: only hold a small reserve on poor maps)
    EXPECT_EQ(AiEnemyModel_GetGoldReserve(0), 10);
    EXPECT_EQ(AiEnemyModel_GetGoldReserve(1), 0);
    EXPECT_EQ(AiEnemyModel_GetGoldReserve(2), 0);
}

TEST(AiEnemyModelTest, AnalyzeTurretClusterFindsAaAndOuterTurret) {
    AiEnemyModel model;
    model.SyncFromSpotted(
        {MakeObs(1, 1, GunTurretStats(), 20, 20, 10), MakeObs(2, 1, AntiMsslStats(), 24, 20, 10),
         MakeObs(3, 1, AntiAirStats(), 22, 22, 10), MakeObs(4, 1, GunTurretStats(), 60, 60, 10)},
        10);

    const AiTurretCluster c = model.AnalyzeTurretCluster(22, 20, 8, 10, 20);
    EXPECT_EQ(c.turret_count, 3);
    EXPECT_EQ(c.aa_turret_count, 1);
    EXPECT_EQ(c.ground_turret_count, 2);
    EXPECT_EQ(c.max_ground_range, 9);
    EXPECT_EQ(c.max_air_range, 6);
    EXPECT_EQ(c.total_cost, 12 + 18 + 12);
    EXPECT_EQ(c.nearest_outer_turret_id, 1u);
    EXPECT_EQ(c.nearest_aa_turret_id, 3u);
    EXPECT_EQ(c.center_x, 22);
    EXPECT_EQ(c.center_y, 20);
}

TEST(AiEnemyModelTest, FindBaseThreateningTurretsDetectsCreepingRangeWithBuffer) {
    AiEnemyModel model;
    model.SyncFromSpotted(
        {MakeObs(1, 1, AntiMsslStats(), 20, 10, 10),  // range 9 -> reaches x=10 with buffer 2 (dist 10 <= 11)
         MakeObs(2, 1, AntiAirStats(), 12, 10, 10),   // AA only -> ignored
         MakeObs(3, 1, GunTurretStats(), 30, 30, 10)},  // far away -> ignored
        10);

    const std::vector<AiGridPoint> buildings = {{10, 10}};
    const auto threats = model.FindBaseThreateningTurrets(buildings, 2);
    ASSERT_EQ(threats.size(), 1u);
    EXPECT_EQ(threats[0], 1u);
}

TEST(AiEnemyModelTest, EvaluateLocalDefenseAndScaledAttackShare) {
    AiEnemyModel model;
    model.SyncFromSpotted(
        {MakeObs(1, 1, GunTurretStats(), 20, 20, 10), MakeObs(2, 1, AntiMsslStats(), 32, 20, 10),  // outside r=10, covers (23,20) by range 9
         MakeObs(3, 1, TankStats(), 22, 21, 10), MakeObs(4, 1, TankStats(), 80, 80, 10),
         MakeObs(5, 2, TankStats(), 25, 20, 10)},
        10);

    const AiLocalDefense def = model.EvaluateLocalDefense(23, 20, 10);
    EXPECT_EQ(def.turret_count, 2);
    EXPECT_EQ(def.mobile_count, 2);
    EXPECT_EQ(def.turret_cost, 12 + 18);
    EXPECT_EQ(def.mobile_cost, 12 + 12);
    EXPECT_EQ(def.total_cost, 54);
    EXPECT_EQ(def.material_cost, (12 + 18) * 2 + (12 + 12) * 3);
    EXPECT_EQ(def.max_ground_range, 9);

    EXPECT_EQ(model.GetEnemyMilitaryAndDefenseCost(1), (12 + 18) * 2 + (12 + 12) * 3);
    // Floor is 600; large local defense scales above 600 when own_military_value allows
    EXPECT_EQ(model.ComputeScaledAttackShare(1000, 1, 50), 600);
    EXPECT_EQ(model.ComputeScaledAttackShare(2000, 1, 600), 900);
    // Clamped to 65% ceiling of own military value
    EXPECT_EQ(model.ComputeScaledAttackShare(1000, 1, 1000), 650);
}

TEST(AiEnemyModelTest, AirDefenseBoostPercentRespondsToHeavyAir) {
    AiEnemyModel ground;
    ground.SyncFromSpotted({MakeObs(1, 1, TankStats(), 10, 10, 10), MakeObs(2, 1, TankStats(), 11, 10, 10)}, 10);
    EXPECT_EQ(ground.GetAirDefenseBoostPercent(), 100);

    AiEnemyModel air_heavy;
    air_heavy.SyncFromSpotted({MakeObs(1, 1, BomberStats(), 10, 10, 10), MakeObs(2, 1, FighterStats(), 11, 10, 10),
                               MakeObs(3, 1, TankStats(), 12, 10, 10)},
                              10);
    EXPECT_GT(air_heavy.GetAirDefenseBoostPercent(), 150);
    EXPECT_LE(air_heavy.GetAirDefenseBoostPercent(), 200);
}

TEST(AiEnemyModelTest, MaterialCostMatchesFactoryRates) {
    EXPECT_EQ(AiEnemyModel_MaterialCost(TankStats()), 12 * 3);
    EXPECT_EQ(AiEnemyModel_MaterialCost(GunTurretStats()), 12 * 2);
    EXPECT_EQ(AiEnemyModel_MaterialCost(InfantryStats()), 9 * 1);
    EXPECT_EQ(AiEnemyModel_MaterialCost(CommandoStats()), 12 * 1);
}

TEST(AiEnemyModelTest, EnemyMixGroupsAndAppliesDecay) {
    AiEnemyModel model;
    model.SyncFromSpotted({MakeObs(1, 1, TankStats(), 10, 10, 20, true), MakeObs(2, 1, TankStats(), 11, 10, 10, false),
                           MakeObs(3, 2, BomberStats(), 30, 30, 20, true),
                           MakeObs(4, 1, MakeStats(MININGST, 0, 0, 0, 8, 40, 0, 3, 20, true), 5, 5, 20, true)},
                          20);

    const std::vector<AiForceEntry> team1 = model.GetEnemyMix(1);
    ASSERT_EQ(team1.size(), 1u);
    EXPECT_EQ(team1[0].stats.unit_type, TANK);
    // Visible tank (1.0) + 10-turn-old tank (1 / (1 + 1.2))
    EXPECT_GT(team1[0].count, 1.4f);
    EXPECT_LT(team1[0].count, 1.5f);

    const std::vector<AiForceEntry> all = model.GetEnemyMix(PLAYER_TEAM_MAX);
    EXPECT_EQ(all.size(), 2u);
}

TEST(AiEnemyModelTest, DefenseNearCollectsCoveringTurretsAndNearbyMobiles) {
    AiEnemyModel model;
    model.SyncFromSpotted({MakeObs(1, 1, AntiMsslStats(), 10, 20, 20, true),  // range 9 reaches (18, 20)
                           MakeObs(2, 1, GunTurretStats(), 50, 50, 20, true), // out of range
                           MakeObs(3, 1, TankStats(), 21, 20, 20, true),      // within radius 5 of (18, 20)
                           MakeObs(4, 1, TankStats(), 40, 40, 20, true)},     // outside radius 5
                          20);

    const std::vector<AiForceEntry> def = model.GetDefenseNear(18, 20, 5);
    ASSERT_EQ(def.size(), 2u);
    float turrets = 0.0f;
    float tanks = 0.0f;
    for (const AiForceEntry& e : def) {
        if (e.stats.unit_type == ANTIMSSL) {
            turrets += e.count;
        } else if (e.stats.unit_type == TANK) {
            tanks += e.count;
        }
    }
    EXPECT_FLOAT_EQ(turrets, 1.0f);
    EXPECT_FLOAT_EQ(tanks, 1.0f);
}

TEST(AiEnemyModelTest, IntelConfidenceTracksCoverageAndLocalRecency) {
    AiEnemyModel model;
    EXPECT_FLOAT_EQ(model.GetIntelConfidence(1), 0.0f);
    EXPECT_FLOAT_EQ(model.GetLocalIntelConfidence(20, 20, 10), 0.0f);

    // At turn 20, ref_material = 200 (floor); 1 visible tank (36) + 1 stale turret (24) gives coverage 0.30
    model.SyncFromSpotted({MakeObs(1, 1, TankStats(), 20, 20, 20, true),
                           MakeObs(2, 1, GunTurretStats(), 60, 60, 5, false)},
                          20);

    const float global_c = model.GetIntelConfidence(1);
    EXPECT_GT(global_c, 0.15f);
    EXPECT_LT(global_c, 0.35f);

    // Live unit at (20, 20) gives full local confidence regardless of low map-wide coverage
    EXPECT_FLOAT_EQ(model.GetLocalIntelConfidence(20, 20, 5), 1.0f);
    // Turret-only cluster last seen 15 turns ago drops sharply even though turrets do not decay
    const float stale_turret_c = model.GetLocalIntelConfidence(60, 60, 5);
    EXPECT_GT(stale_turret_c, 0.0f);
    EXPECT_LT(stale_turret_c, 0.4f);
    // Unscouted empty area
    EXPECT_FLOAT_EQ(model.GetLocalIntelConfidence(90, 90, 5), 0.0f);

    // At turn 100, ref_material = 800; a realistic mid-game visible force lifts confidence above 0.5
    std::vector<AiEnemyObservation> mid_obs;
    for (uint32_t i = 1; i <= 15; ++i) {
        mid_obs.push_back(MakeObs(i, 1, TankStats(), static_cast<int16_t>(i), 20, 100, true));
    }
    model.SyncFromSpotted(mid_obs, 100);
    EXPECT_GT(model.GetIntelConfidence(1), 0.5f);
}

TEST(AiEnemyModelTest, RankBaseThreateningTurretsOrdersByThreatenedMaterial) {
    AiEnemyModel model;
    model.SyncFromSpotted({MakeObs(1, 1, AntiMsslStats(), 20, 20, 10, true),   // range 9
                           MakeObs(2, 1, AntiMsslStats(), 60, 60, 10, true),   // range 9
                           MakeObs(3, 1, AntiMsslStats(), 100, 100, 10, true)},// far away
                          10);

    const std::vector<AiBuildingFootprint> buildings{
        {22, 20, 40},   // near turret 1
        {62, 60, 100},  // near turret 2
        {63, 60, 80},   // near turret 2
    };

    const std::vector<AiBaseThreatTurret> ranked = model.RankBaseThreateningTurrets(buildings, 2);
    ASSERT_EQ(ranked.size(), 2u);
    EXPECT_EQ(ranked[0].unit_id, 2u);
    EXPECT_EQ(ranked[0].threatened_material, 180);
    EXPECT_EQ(ranked[1].unit_id, 1u);
    EXPECT_EQ(ranked[1].threatened_material, 40);
}

TEST(AiEnemyModelTest, RecommendStrategyFittedRespectsPlan8ResourcesFactoriesAndConfidence) {
    AiEnemyModel model;
    model.SyncFromSpotted({MakeObs(1, 1, TankStats(), 10, 10, 10, true),
                           MakeObs(2, 1, GunTurretStats(), 12, 10, 10, true),
                           MakeObs(3, 1, GunTurretStats(), 14, 10, 10, true)},
                          10);

    // Low confidence holds current strategy
    EXPECT_EQ(model.RecommendStrategyFitted(AI_STRATEGY_COMBINED_ARMS, AI_MAP_KIND_CONTINENT, 2, true,
                                              AI_FACTORY_LAND, 0.1f),
              AI_STRATEGY_COMBINED_ARMS);

    // Rich continent favors Missiles (Plan 8: 75 vs 55)
    EXPECT_EQ(model.RecommendStrategyFitted(AI_STRATEGY_COMBINED_ARMS, AI_MAP_KIND_CONTINENT, 2, true,
                                              AI_FACTORY_LAND, 0.9f),
              AI_STRATEGY_MISSILES);

    // Poor continent favors Fast Attack (Plan 8: 68 vs 42)
    EXPECT_EQ(model.RecommendStrategyFitted(AI_STRATEGY_COMBINED_ARMS, AI_MAP_KIND_CONTINENT, 0, true,
                                              AI_FACTORY_LAND, 0.9f),
              AI_STRATEGY_FAST_ATTACK);

    // Never picks Fortress on continent even when currently on weaker Defensive
    EXPECT_NE(model.RecommendStrategyFitted(AI_STRATEGY_DEFENSIVE, AI_MAP_KIND_CONTINENT, 2, true,
                                              AI_FACTORY_LAND, 0.9f),
              AI_STRATEGY_FORTRESS);

    // Missing Air factory blocks premature Air switch on islands vs ground-only enemy
    EXPECT_NE(model.RecommendStrategyFitted(AI_STRATEGY_COMBINED_ARMS, AI_MAP_KIND_ISLANDS, 1, true,
                                              AI_FACTORY_LAND, 0.9f),
              AI_STRATEGY_AIR);
}

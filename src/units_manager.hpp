/* Copyright (c) 2021 M.A.X. Port Team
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

#ifndef UNITS_MANAGER_HPP
#define UNITS_MANAGER_HPP

#include "ctinfo.hpp"
#include "order_gate.hpp"
#include "teammissionsupplies.hpp"
#include "teamunits.hpp"
#include "unitinfo.hpp"
#include "unitmenulayout.hpp"

struct PopupFunctions {
    void (*init)(UnitInfo* unit, struct PopupButtons* buttons);
    bool (*test)(UnitInfo* unit);
};

extern uint16_t UnitsManager_DelayedReactionsTeam;

extern uint32_t UnitsManager_DelayedReactionsSyncCounter;

extern uint32_t UnitsManager_UnitIdCounter;

extern SmartList<UnitInfo> UnitsManager_GroundCoverUnits;
extern SmartList<UnitInfo> UnitsManager_MobileLandSeaUnits;
extern SmartList<UnitInfo> UnitsManager_ParticleUnits;
extern SmartList<UnitInfo> UnitsManager_StationaryUnits;
extern SmartList<UnitInfo> UnitsManager_MobileAirUnits;
extern SmartList<UnitInfo> UnitsManager_PendingAttacks;

extern const char* const UnitsManager_Orders[];

extern SmartPointer<UnitInfo> UnitsManager_PendingAirGroupLeader;

extern SmartList<UnitInfo> UnitsManager_DelayedAttackTargets[PLAYER_TEAM_MAX];

extern bool UnitsManager_OrdersPending;
extern bool UnitsManager_CombatEffectsActive;
extern bool UnitsManager_DelayedReactionsPending;

extern int8_t UnitsManager_BobEffectQuota;
extern bool UnitsManager_ResetBobState;

extern CTInfo UnitsManager_TeamInfo[PLAYER_TEAM_MAX];

extern struct PopupFunctions UnitsManager_PopupCallbacks[];

extern TeamMissionSupplies UnitsManager_TeamMissionSupplies[PLAYER_TEAM_MAX];

void UnitsManager_PerformAction(UnitInfo* unit);

/* What the Auto buttons of the popup menu do, without the menu: switch the Auto mode of the unit on or off and start or
 * remove its task. The popup handlers call them, so do the helpers that autoplay (test games) starts for its human
 * team. The caller checks that the rule is on and the unit is of the right kind.
 */
void UnitsManager_SetAutoSurvey(UnitInfo* unit, bool on);
void UnitsManager_SetAutoBulldozer(UnitInfo* unit, bool on);
void UnitsManager_SetAutoRepair(UnitInfo* unit, bool on);
void UnitsManager_SetAutoUpgrade(UnitInfo* unit, bool on);
void UnitsManager_SetAutoSupply(UnitInfo* unit, bool on);
void UnitsManager_SetAutoScout(UnitInfo* unit, bool on);
bool UnitsManager_ResumePath(UnitInfo* unit);
UnitValues* UnitsManager_GetCurrentUnitValues(CTInfo* team_info, ResourceID unit_type);
bool UnitsManager_IsMasterBuilderPlaceable(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
void UnitsManager_InitPopupMenus();
bool UnitsManager_Popup_ShowHint(UnitInfo* unit, const struct PopupButtons* buttons, int32_t button_index);
bool UnitsManager_IsPopupShortcutKey(int32_t key);

/* the group of the button \p index of the menu of \p unit and how it fits into a sub-menu */
[[nodiscard]] UnitMenuEntry UnitsManager_GetPopupEntry(UnitInfo* unit, const struct PopupButtons* buttons,
                                                       int32_t index);

/* What is written on the button \p index. The styles with groups have a name of their own for some buttons; the keys go
 * by the caption of the button in all of them.
 */
[[nodiscard]] const char* UnitsManager_GetPopupCaption(UnitInfo* unit, const struct PopupButtons* buttons,
                                                       int32_t index, UnitMenuStyle style);

/* Fills the popup with the buttons of what the unit takes: a held unit takes only its self destruct.
 */
void UnitsManager_InitPopup(UnitInfo* unit, struct PopupButtons* buttons);

/* Takes the unit off sentry, false if it is on sentry and does not take the order now.
 */
bool UnitsManager_LeaveSentry(UnitInfo* unit);

void UnitsManager_InitDelayedReactionsTeam();
int32_t UnitsManager_GetStealthChancePercentage(UnitInfo* unit1, UnitInfo* unit2, int32_t order);
/* The square \p attacker aims at to hit \p target: its own square, except for a unit on a 2x2 site (a bulldozer
 * clearing large debris or a constructor building or waiting in a large building/block) while the rule
 * "target_clearing_bulldozers" is on, where it is the square of the 2x2 footprint nearest to \p attacker. The range
 * checks of the units that decide whether they can hit the target use it.
 */
Point UnitsManager_GetTargetPosition(UnitInfo* attacker, UnitInfo* target);

/* The square of \p target that \p unit aims at: the square of a building nearest to the unit, the square of a unit. */
Point UnitsManager_GetAttackPosition(UnitInfo* unit1, UnitInfo* unit2);
int32_t UnitsManager_GetStealthChancePercentage(UnitInfo* unit1, UnitValues* values, int32_t order);
bool UnitsManager_IsValidStealthTarget(UnitInfo* unit, UnitInfo* target, int32_t order);
bool UnitsManager_IsOfferedPartner(UnitInfo* unit, UnitInfo* partner, int32_t order);
bool UnitsManager_IsValidPartner(UnitInfo* unit, UnitInfo* partner, int32_t order);
/* whether the unit or a building of its complex touches the partner or a building of the partner's complex */
[[nodiscard]] bool UnitsManager_IsWithinReach(const UnitInfo* unit, const UnitInfo* partner);
bool UnitsManager_IsEngaged(UnitInfo* unit);
bool UnitsManager_IsWaitingPassenger(const UnitInfo* loader, const UnitInfo* passenger);
bool UnitsManager_CanLiftPassenger(const UnitInfo* transporter, const UnitInfo* passenger);
bool UnitsManager_IsLoweringUnit(UnitInfo* unit);

/* Item 195: infiltrators (COMMANDO) with a parent, the only units that can hold another unit, are kept in a short list
 * for UnitsManager_IsEngaged. Called by UnitInfo whenever a unit's parent or type is set and when it is deleted.
 */
void UnitsManager_NoteInfiltrator(UnitInfo* unit);
void UnitsManager_ForgetInfiltrator(UnitInfo* unit);
void UnitsManager_EndAttack(UnitInfo* unit);
SmartPointer<UnitInfo> UnitsManager_SpawnUnit(ResourceID unit_type, uint16_t team, int32_t grid_x, int32_t grid_y,
                                              UnitInfo* parent);
void UnitsManager_ProcessOrders();
/* A turret of a human player whose attack is over goes back on sentry when the "auto_sentry_turrets" preference is on
 * (item 143); the order is the one of the Sentry button. Not in network games. A unit that the end of the turn pass of
 * sentryfire.hpp ordered to shoot goes back on sentry whatever the preference says.
 */
void UnitsManager_ReturnTurretToSentry(UnitInfo* unit);
void UnitsManager_ProcessEconomyOrders(uint16_t team);

/* A hit that the unit survives shows its effect at once, and the unit's orders go on.
 */
void UnitsManager_StartHitEffect(UnitInfo* unit);

/* A unit that the player puts on sentry stays where it is: every Auto mode and the following end. */
void UnitsManager_StopAutoModes(UnitInfo* unit);

/* Asks the unit for an order with its partners and cells, as a request of its kind, and gives whether the unit takes
 * it. A request that the order gate refuses changes nothing. The unit decides from its current order whether the new
 * order goes on top, takes the current one's place or waits for the end of the step that the unit is taking.
 */
bool UnitsManager_SetNewOrderInt(UnitInfo* unit, const OrderRequest request, const UnitOrderType order,
                                 const UnitOrderStateType state, const UnitInfo::OrderContext& context = {});

/* Asks the unit for an order as UnitsManager_SetNewOrderInt() does, and reports a taken order to the network peers.
 */
bool UnitsManager_SetNewOrder(UnitInfo* unit, const OrderRequest request, const UnitOrderType order,
                              const UnitOrderStateType state, const UnitInfo::OrderContext& context = {});

/* Whether the order works on the unit's parent: the container or the site that the unit waits in, its finished unit,
 * or the partner of a sequence that tests the parent when it resolves.
 */
bool UnitsManager_IsParentOrder(UnitOrderType order);

void UnitsManager_MoveUnit(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
uint32_t UnitsManager_MoveUnitAndParent(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
void UnitsManager_SetInitialMining(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
[[nodiscard]] inline bool UnitsManager_IsMiningStation(ResourceID unit_type) noexcept {
    return unit_type == MININGST || unit_type == SMLMINE;
}
[[nodiscard]] inline int32_t UnitsManager_GetMiningRadius(ResourceID unit_type) noexcept {
    return unit_type == SMLMINE ? 0 : 1;
}
void UnitsManager_StartBuild(UnitInfo* unit);
void UnitsManager_FinishBuildStop(UnitInfo* unit);
bool UnitsManager_IsUnitUnderWater(UnitInfo* unit);
bool UnitsManager_IsUnitUnderWater(ResourceID unit_type, Point position);

/* The mine type that a unit of the type lays and picks up, INVALID_ID for a unit type that lays no mines.
 */
ResourceID UnitsManager_GetMineType(ResourceID unit_type);

/* The first unit type that lays and picks up mines of the type, INVALID_ID for a type that no unit type lays.
 */
ResourceID UnitsManager_GetMineLayerType(ResourceID mine_type);

void UnitsManager_UpdateConnectors(UnitInfo* unit);
void UnitsManager_RecountBuiltStatistics();
bool UnitsManager_IsLiving(const UnitInfo* unit);
void UnitsManager_LetGo(UnitInfo* unit);
void UnitsManager_LandMissile(UnitInfo* missile);
void UnitsManager_DestroyUnit(UnitInfo* unit, bool count_casualty = false);
SmartPointer<UnitInfo> UnitsManager_DeployUnit(ResourceID unit_type, uint16_t team, Complex* complex, int32_t grid_x,
                                               int32_t grid_y, uint8_t unit_angle, bool is_existing_unit = false,
                                               bool skip_map_status_update = false);
void UnitsManager_RemoveConnections(UnitInfo* unit);
/// After a load: gives every unit that shares its id with another unit of the game a new id; \return their number.
int32_t UnitsManager_RenumberDuplicateIds();
/// After a load: puts the units waiting to fire back into the queue of attacks (not part of the save) and drops fire
/// orders nothing can continue; \return the number of units changed.
int32_t UnitsManager_RestorePendingAttacks();
int32_t UnitsManager_GetTargetAngle(int32_t distance_x, int32_t distance_y);
int32_t UnitsManager_GetFiringAngle(int32_t distance_x, int32_t distance_y);
void UnitsManager_AddToDelayedReactionList(UnitInfo* unit);
void UnitsManager_ScaleUnit(UnitInfo* unit, const OrderRequest request, const UnitOrderStateType state);
void UnitsManager_RemoveUnitFromUnitLists(UnitInfo* unit);
int32_t UnitsManager_GetAttackDamage(UnitInfo* attacker, UnitInfo* target, int32_t attack_potential);
int32_t UnitsManager_GetAttackDamage(UnitInfo* attacker, ResourceID target_type, UnitValues* target_values,
                                     int32_t attack_potential);

/* The damage of an attacker of the type and values to a target of the type and values.
 */
int32_t UnitsManager_GetAttackDamage(ResourceID attacker_type, UnitValues* attacker_values, ResourceID target_type,
                                     UnitValues* target_values, int32_t attack_potential);

bool UnitsManager_IsWithinAttackRange(UnitInfo* unit, UnitInfo* target);
int32_t UnitsManager_GetReactionDamage(UnitInfo* reactor, UnitInfo* target);
bool UnitsManager_IsAccessible(uint16_t team, ResourceID unit_type, int32_t grid_x, int32_t grid_y, uint32_t flags);
/* the 2x2 block with the upper left square \p grid_x, \p grid_y is free for \p unit_type (same class blocks), whatever
 * the size of the type: the check of the 2x2 road, bridge and platform blocks of constructors and of building series
 * (the accessibility check of max-updates before the klei1984/max merge, which judged every type as 2x2)
 */
bool UnitsManager_IsBlockAccessible(uint16_t team, ResourceID unit_type, int32_t grid_x, int32_t grid_y);
bool UnitsManager_IsAircraftReadyToLeave(const UnitInfo* unit);
bool UnitsManager_IsReadyToLeave(const UnitInfo* unit);
bool UnitsManager_IsBuildSiteAccessible(UnitInfo* builder, ResourceID unit_type, int32_t grid_x, int32_t grid_y,
                                        uint32_t flags);
bool UnitsManager_IssueBuildOrder(UnitInfo* unit, int16_t* grid_x, int16_t* grid_y, ResourceID unit_type);
bool UnitsManager_LoadUnit(UnitInfo* unit);

#endif /* UNITS_MANAGER_HPP */

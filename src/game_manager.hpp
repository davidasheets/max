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

#ifndef GAME_MANAGER_HPP
#define GAME_MANAGER_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "button.hpp"
#include "displaymemory.hpp"
#include "flicsmgr.hpp"
#include "footprint.hpp"
#include "smartstring.hpp"
#include "unitinfo.hpp"

void GameManager_GameLoop(int32_t game_state);
void GameManager_AddDrawBounds(Rect* bounds);
void GameManager_UpdateDrawBounds();
/* a raised (or pressed) plate made from the picture of the End Turn button, for buttons over the map */
void GameManager_DrawTopBarImage(std::vector<uint8_t>& image, int32_t width, int32_t height, bool down);
void GameManager_DeployUnit(uint16_t team, ResourceID unit_type, int32_t grid_x, int32_t grid_y);
void GameManager_DrawUnitSelector(uint8_t* buffer, int32_t pitch, int32_t offsetx, int32_t height, int32_t offsety,
                                  int32_t bottom, int32_t item_height, int32_t top, int32_t scaling_factor,
                                  int32_t is_big_sprite, bool double_marker = false);
bool GameManager_RefreshOrders(uint16_t team, bool check_production);
void GameManager_HandleTurnTimer();
void GameManager_DebugEndTurn();
/* the end of turn wait that runs now and for how long ("" when none), for bug reports */
[[nodiscard]] std::string GameManager_DescribeEndTurnWait();
/* The order a click on an enemy makes: the unit attacks the unit or building on the square (items 145 and 146). */
void GameManager_OrderAttack(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
void GameManager_ProcessState(bool process_tick, bool clear_mouse_events = true);
bool GameManager_ProcessTick(bool render_screen);
void GameManager_GuiSwitchTeam(uint16_t team);

/* the display buttons and the zoom as they are now, for the save file (item 132) */
[[nodiscard]] DisplayMemoryState GameManager_GetDisplayState();
bool GameManager_LoadGame(int32_t save_slot, Color* palette_buffer);
uint16_t GameManager_GetUnitsChecksum();
void GameManager_NotifyEvent(UnitInfo* unit, int32_t event);

/* records that \p target was hit by \p attacker for the "under attack" marks of the minimap of its team, \p destroyed
 * when it was destroyed (item 114); does nothing while the switch minimap_attack_markers is off
 */
void GameManager_RecordAttackMarkers(UnitInfo* target, UnitInfo* attacker, bool destroyed);

/* draws the marks of the team of the player into the minimap image of one byte per map square (while they blink on) */
void GameManager_RenderMinimapAttackMarkers();
void GameManager_SelectBuildSite(UnitInfo* unit);

/* The trapped builder warnings (setting "warn_trapped_builder") before \p unit of the player builds \p unit_type at
 * \p grid_x, \p grid_y (\p square: the other squares of a 2x2 square build, built on by then): the builder itself, or a
 * builder at work next to the site, would have no free square to leave to. \return false if the player cancelled.
 */
bool GameManager_ConfirmTrappedBuilders(UnitInfo* unit, int32_t grid_x, int32_t grid_y, ResourceID unit_type,
                                        const Rect* square);

/* The site selection of an engineer picks a 2x2 square that includes the engineer's square (the Square button of the
 * build menu) instead of a single square.
 */
void GameManager_SetSquareBuild(bool square_build);
void GameManager_ManagePlayerAction();
void GameManager_EnableMainMenu(UnitInfo* unit);
void GameManager_DisableMainMenu();
void GameManager_MenuDeleteFlic();
void GameManager_GetScaledMessageBoxBounds(Rect* bounds);
void GameManager_MenuUnitSelect(UnitInfo* unit);
/* Whether the range and scan circles of the unit are drawn while it is selected, not when it moves or clears */
[[nodiscard]] bool GameManager_HasRangeIndicators(UnitInfo* unit);
void GameManager_MarkRangeIndicatorsDirty(UnitInfo* unit);
void GameManager_FillOrRestoreWindow(uint8_t id, int32_t color, bool redraw);
void GameManager_UpdateInfoDisplay(UnitInfo* unit);
bool GameManager_IsInsideMapView(UnitInfo* unit);
bool GameManager_IsActiveTurn(uint16_t team);
bool GameManager_OptimizeProduction(uint16_t team, Complex* complex, bool is_player_team, bool mode);
void GameManager_SelectNextUnit(int32_t seek_direction);
bool GameManager_UpdateMapDrawBounds(int32_t ulx, int32_t uly);
void GameManager_UpdateMainMapView(int32_t mode, int32_t ulx, int32_t uly, bool flag = true);
void GameManager_AutoSelectNext(UnitInfo* unit);
void GameManager_DrawTurnTimer(int32_t turn_time, bool mode = false);
Color* GameManager_MenuFadeOut(int32_t time_limit = 100);
int32_t GameManager_CheckLandingZones(uint16_t team1, uint16_t team2);
void GameManager_MenuInitButtons(bool mode);
void GameManager_MenuDeinitButtons();
void GameManager_InitLandingSequenceMenu(bool enable_controls);
void GameManager_DeinitPopupButtons(bool clear_mouse_events);
/* item 173: opens a popup sub-menu of mode buttons for \p unit using the native unit popup UI. It replaces the menu of
 * the unit; in the style with sub-menus it opens beside the button with the function \p opener, a second click on that
 * button closes it.
 */
void GameManager_OpenPopupSubMenu(UnitInfo* unit, void (*populate)(UnitInfo* unit, struct PopupButtons* buttons),
                                  ButtonFunc opener);
bool GameManager_CanFillEmpty(UnitInfo* unit);
void GameManager_FillEmpty(UnitInfo* unit, bool fill);
/* item 150: the site selection of a constructor picks a series (0 none, 1 a line, 2 a square) */
void GameManager_SetSeriesMode(int32_t mode);
/* the storage building of the complex next to \p unit to fill it from (or empty it into) and how much the unit can take
 * (or give) there, nullptr when no complex is next to the unit
 */
/* the storage of a complex next to \p unit for the Fill / Empty keys and the auto transfer of builders; with \p area, a
 * complex next to that area (or reaching into it through connectors) counts too: the 2x2 site a constructor is about
 * to build on while it stands on one square of it (item 230)
 */
UnitInfo* GameManager_GetFillEmptyStorage(UnitInfo* unit, bool fill, int32_t& amount, const Footprint* area = nullptr);
/* the same for the Fill and Empty of the player: when nothing next to the unit can give or take, a storage that units
 * in between connect to it, see transferproxy.hpp */
UnitInfo* GameManager_GetFillEmptyPartner(UnitInfo* unit, bool fill, int32_t& amount);
/* the transfer of the X-fer dialog: \p unit gives \p cargo_transferred to its parent (takes it when negative) */
void GameManager_StartTransfer(UnitInfo* unit, UnitInfo* partner, int32_t cargo_transferred);

/* the unit that a transfer from \p unit to \p chosen_unit goes to, the storage of the complex for a building without
 * cargo of its own; nullptr when there is none
 */
[[nodiscard]] UnitInfo* GameManager_GetTransferPartner(UnitInfo* unit, UnitInfo* chosen_unit);
bool GameManager_IsQuickKeyAvailable(int32_t key);
/* the unit may start a build by a key (repeat, clone and the build hotkeys): a builder of the player at rest, also one
 * that ran out of movement on its way
 */
[[nodiscard]] bool GameManager_CanStartBuildByKey(UnitInfo* unit);
SmartString GameManager_GetUnitStatusMessage(UnitInfo* unit);
uint8_t GameManager_GetDialogWindowCenterMode();

extern uint32_t GameManager_LastZoomLevel;
extern uint16_t GameManager_MultiChatTargets[PLAYER_TEAM_MAX - 1];
extern Rect GameManager_MapView;
extern Rect GameManager_MapWindowDrawBounds;
extern SmartPointer<UnitInfo> GameManager_SelectedUnit;
extern SmartPointer<UnitInfo> GameManager_TempTape;
extern SmartList<UnitInfo> GameManager_LockedUnits;
extern int32_t GameManager_TurnCounter;
extern int32_t GameManager_TurnTimerValue;
extern bool GameManager_MaxSpy;
extern int32_t GameManager_HumanPlayerCount;
extern bool GameManager_AllVisible;
extern bool GameManager_RealTime;
extern bool GameManager_RequestMenuExit;
/* a menu covers the whole screen: the questions and messages over it neither run the game nor draw the map */
extern bool GameManager_IsMapCovered;
extern bool GameManager_IsCheater;
extern uint8_t GameManager_CheaterTeam;
extern bool GameManager_DisplayControlsInitialized;
extern bool GameManager_RenderMinimapDisplay;
extern bool GameManager_PlayFlic;
extern bool GameManager_MaxSurvey;
extern bool GameManager_IsMainMenuEnabled;
extern bool GameManager_WrapUpGame;
extern Button* Gamemanager_FlicButton;
extern uint8_t GameManager_PlayMode;
extern bool GameManager_FastMovement;
extern uint8_t GameManager_ActiveTurnTeam;
extern uint8_t GameManager_PlayerTeam;
extern uint8_t GameManager_GameState;

extern bool GameManager_DisplayButtonLock;
extern bool GameManager_DisplayButtonScan;
extern bool GameManager_DisplayButtonRange;
extern bool GameManager_DisplayButtonGrid;
extern bool GameManager_DisplayButtonSurvey;
extern bool GameManager_DisplayButtonStatus;
extern bool GameManager_DisplayButtonColors;
extern bool GameManager_DisplayButtonHits;
extern bool GameManager_DisplayButtonAmmo;
extern bool GameManager_DisplayButtonPaths;
extern bool GameManager_DisplayButtonMinimap2x;
extern bool GameManager_DisplayButtonMinimapTnt;

extern Point GameManager_MousePosition;

extern int32_t ini_setting_victory_type;
extern int32_t ini_setting_victory_limit;

#endif /* GAME_MANAGER_HPP */

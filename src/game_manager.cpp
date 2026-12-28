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

#include "game_manager.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <ctime>
#include <format>
#include <memory>
#include <vector>

#include "access.hpp"
#include "ai.hpp"
#include "ailog.hpp"
#include "attackmarkers.hpp"
#include "combatcycle.hpp"
#include "ignoredunits.hpp"
#include "leadalerts.hpp"
#include "lineunits.hpp"
#include "autohistory.hpp"
#include "autoplay.hpp"
#include "autoreason.hpp"
#include "autounits.hpp"
#include "behaviordefaults.hpp"
#include "bugreport.hpp"
#include "builderpickup.hpp"
#include "buttonpicture.hpp"
#include "buildingsets.hpp"
#include "aiplayer.hpp"
#include "buildmenu.hpp"
#include "buildwait.hpp"
#include "cargomenu.hpp"
#include "chatmenu.hpp"
#include "colorpalette.hpp"
#include "buildhotkeys.hpp"
#include "constructorblocks.hpp"
#include "constructorseries.hpp"
#include "controlgroups.hpp"
#include "cursor.hpp"
#include "custommaps.hpp"
#include "cyclebuttons.hpp"
#include "debugcommands.hpp"
#include "debuginspect.hpp"
#include "displaymemory.hpp"
#include "drawmap.hpp"
#include "economyreport.hpp"
#include "eventspanel.hpp"
#include "elimination.hpp"
#include "factoryrally.hpp"
#include "fogmemory.hpp"
#include "factorystate.hpp"
#include "fillarrival.hpp"
#include "flicsmgr.hpp"
#include "gamerecord.hpp"
#include "gfx.hpp"
#include "groundpath.hpp"
#include "hash.hpp"
#include "helpmenu.hpp"
#include "hotkeys.hpp"
#include "idlecost.hpp"
#include "keylistmenu.hpp"
#include "menu.hpp"
#include "menulandingsequence.hpp"
#include "message_manager.hpp"
#include "missionmanager.hpp"
#include "mouseevent.hpp"
#include "mousewheel.hpp"
#include "movie.hpp"
#include "networkrules.hpp"
#include "order_gate.hpp"
#include "order_log.hpp"
#include "pathchain.hpp"
#include "pathlines.hpp"
#include "paths.hpp"
#include "paths_manager.hpp"
#include "production_manager.hpp"
#include "quickbuild.hpp"
#include "randomizer.hpp"
#include "rangeoutline.hpp"
#include "recordchoicemenu.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "reportmenu.hpp"
#include "reportstats.hpp"
#include "researchmenu.hpp"
#include "resource_allocator.hpp"
#include "resource_manager.hpp"
#include "saveloadmenu.hpp"
#include "savequeue.hpp"
#include "sentryfire.hpp"
#include "seriescont.hpp"
#include "settings.hpp"
#include "sound_manager.hpp"
#include "stopdanger.hpp"
#include "survey.hpp"
#include "tacticaloverlay.hpp"
#include "task_manager.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "taskdebugger.hpp"
#include "taskfollow.hpp"
#include "taskorder.hpp"
#include "teamvoices.hpp"
#include "text.hpp"
#include "ticktimer.hpp"
#include "topbar.hpp"
#include "transfermenu.hpp"
#include "transferproxy.hpp"
#include "turnevents.hpp"
#include "turnsummary.hpp"
#include "unitaudit.hpp"
#include "unitmenulayout.hpp"
#include "units_manager.hpp"
#include "unitstats.hpp"
#include "waypoints.hpp"
#include "whynot.hpp"
#include "window_manager.hpp"
#include "world.hpp"

#define MENU_GUI_ITEM_DEF(id, gfx, label, button, state, sfx) \
    { (id), (gfx), (label), (button), (state), (sfx) }

#define MENU_DISPLAY_CONTROL_DEF(wid, rid, u1, button, u2, u3, image) \
    { (wid), (rid), (u1), (button), (u2), (u3), (image) }

#define COLOR_CYCLE_DATA(arg1, arg2, arg3, arg4, arg5) \
    { (arg1), (arg2), (arg3), (arg4), (arg5) }

#define MENU_GUI_ITEM_FILES_BUTTON 0
#define MENU_GUI_ITEM_PREFS_BUTTON 1
#define MENU_GUI_ITEM_PLAY_BUTTON 2
#define MENU_GUI_ITEM_PAUSE_BUTTON 3
#define MENU_GUI_ITEM_CENTER_BUTTON 4
#define MENU_GUI_ITEM_PREV_BUTTON 5
#define MENU_GUI_ITEM_DONE_BUTTON 6
#define MENU_GUI_ITEM_NEXT_BUTTON 7
#define MENU_GUI_ITEM_HELP_BUTTON 8
#define MENU_GUI_ITEM_REPORTS_BUTTON 9
#define MENU_GUI_ITEM_CHAT_BUTTON 10
#define MENU_GUI_ITEM_SURVEY_BUTTON 11
#define MENU_GUI_ITEM_STATUS_BUTTON 12
#define MENU_GUI_ITEM_COLORS_BUTTON 13
#define MENU_GUI_ITEM_HITS_BUTTON 14
#define MENU_GUI_ITEM_AMMO_BUTTON 15
#define MENU_GUI_ITEM_RANGE_BUTTON 16
#define MENU_GUI_ITEM_SCAN_BUTTON 17
#define MENU_GUI_ITEM_GRID_BUTTON 18
#define MENU_GUI_ITEM_PATHS_BUTTON 19
#define MENU_GUI_ITEM_LOCK_BUTTON 20
#define MENU_GUI_ITEM_2X_MINIMAP_BUTTON 21
#define MENU_GUI_ITEM_TNT_MINIMAP_BUTTON 22
#define MENU_GUI_ITEM_ENDTURN_BUTTON 23
/* the unit cycle buttons, drawn here and not from pictures of the resource file, see GameManager_CreateCycleButton() */
#define MENU_GUI_ITEM_CYCLE_CATEGORY_BUTTON 24
#define MENU_GUI_ITEM_CYCLE_PREVIOUS_BUTTON 25
#define MENU_GUI_ITEM_CYCLE_NEXT_BUTTON 26
/* the end of turn checklist button, drawn here, see the checklist section */
#define MENU_GUI_ITEM_CHECKLIST_BUTTON 27
/* the Move Units button left of the checklist button, drawn here, see the move units section */
#define MENU_GUI_ITEM_MOVE_UNITS_BUTTON 28
/* the Watch and Fast buttons of the computer turns left of Move Units, see the AI turn buttons section */
#define MENU_GUI_ITEM_WATCH_AI_BUTTON 29
#define MENU_GUI_ITEM_FAST_AI_BUTTON 30
/* the Behavior button right of Tasks (item 229), see the behavior section */
#define MENU_GUI_ITEM_BEHAVIOR_BUTTON 31
/* the "i" button above the cycle buttons (item 262), a cycle button of its own kind */
#define MENU_GUI_ITEM_CYCLE_IGNORE_BUTTON 32
/* the Events button left of End Turn, down while the events panel is open, see eventspanel.hpp */
#define MENU_GUI_ITEM_EVENTS_BUTTON 33

#define MENU_DISPLAY_CONTROL_COORDINATES 0
#define MENU_DISPLAY_CONTROL_UNIT_DESCRIPTION 1
#define MENU_DISPLAY_CONTROL_TURN_COUNTER 2
#define MENU_DISPLAY_CONTROL_TURN_TIMER 3
#define MENU_DISPLAY_CONTROL_CORNER_FLIC 4
#define MENU_DISPLAY_CONTROL_STAT_WINDOW 5

struct MenuGuiItem {
    uint8_t wid;
    ResourceID gfx;
    const char* label;
    Button* button;
    bool disabled;
    ResourceID sfx;
};

struct MenuDisplayControl {
    uint8_t window_id;
    ResourceID resource_id;
    void* unknown_1;
    Button* button;
    char unknown_2;
    ResourceID unknown_3;
    Image* image;
};

const char* const GameManager_CheatCodes[CHEAT_CODE_COUNT] = {"[MAXSPY]", "[MAXSURVEY]", "[MAXSTORAGE]", "[MAXAMMO]",
                                                              "[MAXSUPER]"};

const ResourceID GameManager_AlienBuildings[] = {SHIELDGN, SUPRTPLT, RECCENTR};

const ResourceID GameManager_AlienUnits[] = {ALNTANK, ALNASGUN, ALNPLANE};

int32_t ini_setting_victory_type;
int32_t ini_setting_victory_limit;

uint8_t GameManager_MouseButtons;
uint8_t GameManager_ActiveWindow;
int32_t GameManager_MouseX;
int32_t GameManager_MouseY;
Point GameManager_MousePosition;
Point GameManager_LastMousePosition;
Point GameManager_LastMinimapPosition;
bool GameManager_IsActiveMapPositionDisplay;
Point GameManager_MousePosition2;
Point GameManager_ScaledMousePosition;
Rect GameManager_MultiSelectBounds;
UnitInfo* GameManager_Unit;

Rect GameManager_MapView;
Rect GameManager_MapWindowDrawBounds;
SmartPointer<UnitInfo> GameManager_SelectedUnit;
SmartPointer<UnitInfo> GameManager_TempTape;
static bool GameManager_SquareBuild;
/* item 150: the sites a constructor picks for a series of buildings, 0 none, 1 a line, 2 a square (BuildMode of the
 * build menu), and the sites the mouse is on now
 */
static int32_t GameManager_SeriesMode;
static std::vector<SeriesSite> GameManager_SeriesSites;
static bool GameManager_SeriesSitesFree;

/* item 205: the ends of the lines of a chain of Path builds the player has picked with Shift so far */
static std::vector<Point> GameManager_PathChainEnds;

/* item 205b: the sites of the lines of a chained constructor series the player has picked with Shift so far */
static std::vector<SeriesSite> GameManager_SeriesChainSites;
static std::vector<size_t> GameManager_SeriesChainCounts;

/* item 205b: lines of a constructor series can be chained like the Path of an engineer (switch "chained_paths") */
static bool GameManager_IsSeriesChainAvailable(const UnitInfo* unit) {
    return unit && unit->GetUnitType() == CONSTRCT && !Remote_IsNetworkGame &&
           ResourceManager_GetSettings()->GetNumericValue("chained_paths", 1) != 0 &&
           UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER;
}
SmartPointer<UnitInfo> GameManager_UnknownUnit3;
SmartPointer<UnitInfo> GameManager_UnitUnderMouseCursor;
static int32_t GameManager_UnitsUnderMouseCursor{0};
Image* GameManager_TurnTimerImageNormal;
Image* GameManager_TurnTimerImageScaled;
Point GameManager_MapViewCenter;
Point GameManager_GridCenterOffset;
Point GameManager_SpottedEnemyPosition;
SmartList<UnitInfo> GameManager_LockedUnits;
int32_t GameManager_TurnCounter;
uint32_t GameManager_ArrowKeyFlags;
int32_t GameManager_TurnTimerValue;
uint64_t GameManager_FlicFrameTimeStamp;
bool GameManager_MaxSpy;
int32_t GameManager_HumanPlayerCount;
bool GameManager_RequestMenuExit;
bool GameManager_IsMapCovered;
bool GameManager_IsMapInitialized;
bool GameManager_DemoMode;
bool GameManager_IsCheater;
bool GameManager_AllVisible;
bool GameManager_RealTime;
bool GameManager_PlayScenarioIntro = true;

bool GameManager_DisableMapRendering;

bool GameManager_DisplayButtonLock;
bool GameManager_DisplayButtonScan;
bool GameManager_DisplayButtonRange;
bool GameManager_DisplayButtonGrid;
bool GameManager_DisplayButtonSurvey;
bool GameManager_DisplayButtonStatus;
bool GameManager_DisplayButtonColors;
bool GameManager_DisplayButtonHits;
bool GameManager_DisplayButtonAmmo;
bool GameManager_DisplayButtonPaths;
bool GameManager_DisplayButtonMinimap2x;
bool GameManager_DisplayButtonMinimapTnt;

bool GameManager_SiteSelectReleaseEvent;
bool GameManager_WrapUpGame;
bool GameManager_IsTurnTimerActive;
uint8_t GameManager_RenderState;
bool GameManager_RenderEnable;
bool GameManager_PlayFlic;
bool GameManager_Progress1;
bool GameManager_Progress2;
bool GameManager_MaxSurvey;
bool GameManager_IsMainMenuEnabled;
bool GameManager_IsCtrlKeyPressed;
bool GameManager_IsShiftKeyPressed;
bool GameManager_DisplayControlsInitialized;
bool GameManager_RenderFlag1;
bool GameManager_RenderMinimapDisplay;
bool GameManager_RenderFlag2;

/* the running game wrote the auto-save, the file a desync restart loads */
static bool GameManager_AutoSaveWritten;

Button* Gamemanager_FlicButton;

uint8_t GameManager_CheaterTeam;
SmartString GameManager_TextInput;

uint8_t GameManager_PlayerTeam;
uint8_t GameManager_GameState;
uint8_t GameManager_ActiveTurnTeam;
uint8_t GameManager_MarkerColor = 0xFF;
uint8_t GameManager_PlayMode;
bool GameManager_FastMovement;
uint16_t GameManager_MultiChatTargets[PLAYER_TEAM_MAX - 1];

#if !defined(NDEBUG)
static bool GameManager_TimerMode{true};
static uint64_t GameManager_TimerModeRenderTimeStamp;
#endif /* !defined(NDEBUG) */

uint32_t GameManager_LastZoomLevel;

static Point GameManager_GridOffset;
static int32_t GameManager_QuickScroll;
static float GameManager_GridStepLevel;
static int32_t GameManager_GridStepOffset;

MenuLandingSequence GameManager_LandingSequence;

struct MenuFlic {
    WindowInfo sw;
    WindowInfo dw;
    Flic* flc;
    /* rows at the top that the animation leaves to the status text, and how many the unit type needs at least */
    int32_t text_height;
    int32_t base_text_height;
};

static struct MenuGuiItem GameManager_MenuItems[] = {
    MENU_GUI_ITEM_DEF(WINDOW_FILES_BUTTON, FILES_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_PREFS_BUTTON, PREF_OFF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_PLAY_BUTTON, PLAY_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_PAUSE_BUTTON, PAUSE_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_CENTER_BUTTON, FIND_OFF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_PRE_BUTTON, PREV_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_DONE_BUTTON, UDONE_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_NXT_BUTTON, NEXT_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_HELP_BUTTON, HELP_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_REPORTS_BUTTON, REPT_OFF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_CHAT_BUTTON, CHAT_OFF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_SURVEY_BUTTON, SURV_OFF, nullptr, nullptr, false, ISURV0),
    MENU_GUI_ITEM_DEF(WINDOW_STATUS_BUTTON, STAT_OFF, nullptr, nullptr, false, ISTAT0),
    MENU_GUI_ITEM_DEF(WINDOW_COLORS_BUTTON, COLOR_OF, nullptr, nullptr, false, ICOLO0),
    MENU_GUI_ITEM_DEF(WINDOW_HITS_BUTTON, HITS_OF, nullptr, nullptr, false, IHITS0),
    MENU_GUI_ITEM_DEF(WINDOW_AMMO_BUTTON, AMMO_OF, nullptr, nullptr, false, IAMMO0),
    MENU_GUI_ITEM_DEF(WINDOW_RANGE_BUTTON, RANG_OFF, nullptr, nullptr, false, IRANG0),
    MENU_GUI_ITEM_DEF(WINDOW_SCAN_BUTTON, VISN_OFF, nullptr, nullptr, false, IVISI0),
    MENU_GUI_ITEM_DEF(WINDOW_GRID_BUTTON, GRID_OFF, nullptr, nullptr, false, IGRID0),
    MENU_GUI_ITEM_DEF(WINDOW_NAME_BUTTON, NAMES_UP, nullptr, nullptr, false, INAME0),
    MENU_GUI_ITEM_DEF(WINDOW_LOCK_BUTTON, LOCK_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_2X_MINIMAP, MIN2X_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_TNT_MINIMAP, MINFL_OF, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_ENDTURN_BUTTON, ENDTRN_U, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_CYCLE_CATEGORY_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_CYCLE_PREVIOUS_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_CYCLE_NEXT_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_CHECKLIST_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_MOVE_UNITS_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_WATCH_AI_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_FAST_AI_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_BEHAVIOR_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_CYCLE_IGNORE_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
    MENU_GUI_ITEM_DEF(WINDOW_EVENTS_BUTTON, INVALID_ID, nullptr, nullptr, false, MENUOP),
};

static Point GameManager_MenuItemLabelOffsets[] = {
    {0, 2}, {0, 2}, {0, 0}, {0, 0}, {0, 0}, {-10, 2}, {0, 3}, {10, 2}, {0, 0}, {0, 3}, {0, 3},
    {2, 2}, {2, 2}, {2, 4}, {2, 2}, {2, 2}, {2, 4},   {2, 2}, {2, 2},  {2, 4}, {0, 0}, {0, 0},
    {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0},   {0, 0}, {0, 0},  {0, 0}, {0, 0}, {0, 0},
};

static struct MenuDisplayControl GameManager_MenuDisplayControls[] = {
    MENU_DISPLAY_CONTROL_DEF(WINDOW_COORDINATES_DISPLAY, XYPOS, 0, 0, 0, INVALID_ID, nullptr),
    MENU_DISPLAY_CONTROL_DEF(WINDOW_UNIT_DESCRIPTION_DISPLAY, UNITNAME, 0, 0, 0, INVALID_ID, nullptr),
    MENU_DISPLAY_CONTROL_DEF(WINDOW_TURN_COUNTER_DISPLAY, TURNS, 0, 0, 0, INVALID_ID, nullptr),
    MENU_DISPLAY_CONTROL_DEF(WINDOW_TURN_TIMER_DISPLAY, TIMER, 0, 0, 0, INVALID_ID, nullptr),
    MENU_DISPLAY_CONTROL_DEF(WINDOW_CORNER_FLIC, INVALID_ID, 0, 0, 0, INVALID_ID, nullptr),
    MENU_DISPLAY_CONTROL_DEF(WINDOW_STAT_WINDOW, INVALID_ID, 0, 0, 0, INVALID_ID, nullptr),
};

/* the buttons of the open menu that the keys go to: the menu of the unit or the sub-menu of Auto and Sentry */
struct PopupButtons GameManager_PopupButtons;

/* a button on the screen: the button \p index of \p menu, -1 for one that opens the sub-menu of a group */
struct PopupMenuButton {
    std::unique_ptr<Button> button;
    const struct PopupButtons* menu;
    int32_t index;
};

static std::vector<PopupMenuButton> GameManager_PopupMenuButtons;
/* the one or two columns of the open menu */
static std::vector<Rect> GameManager_PopupColumns;
/* the menu of the unit while the sub-menu of the button with the function GameManager_PopupOpener is open beside it */
static struct PopupButtons GameManager_PopupMainMenu;
static ButtonFunc GameManager_PopupOpener;
/* the group whose sub-menu is open, UNITMENU_GROUP_COUNT for none */
static UnitMenuGroup GameManager_PopupOpenGroup{UNITMENU_GROUP_COUNT};

static uint64_t GameManager_NotifyTimeout;
static struct MenuFlic GameManager_Flic;
static TextEdit* GameManager_TextEditUnitName;
static char GameManager_UnitName[30];
static bool GameManager_UpdateFlag;
static uint64_t GameManager_MarkerColorUpdateTimestamp = 0;
static bool GameManager_IsSurveyorSelected;

/* the zones of the landing site that a player chooses, drawn as two rings around its cell */
static Point GameManager_SiteCell;
static int32_t GameManager_SiteExclusionRadius;
static int32_t GameManager_SiteProximityRadius;

static uint64_t GameManager_ScrollTimeStamp;
static float GameManager_ScrollRateLimit = 1.0f;
static float GameManager_ScrollRate;

static bool GameManager_PlayerMissionSetup(uint16_t team);
static void GameManager_DrawSelectSiteMessage(uint16_t team);
static bool GameManager_SelectSite(uint16_t team);

enum GameManager_ComputerSiteChoice { COMPUTER_SITE_PICKED, COMPUTER_SITE_AUTOMATIC, COMPUTER_SITE_ABORT };

static GameManager_ComputerSiteChoice GameManager_SelectComputerSite(uint16_t team);

/* True while the player picks the landing site of a computer team, see GameManager_SelectComputerSite(). */
static bool GameManager_ComputerSiteSelection{false};
static void GameManager_InitMap();
static void GameManager_GameSetup(int32_t game_state);
static void GameManager_LogGameStart();
static void GameManager_GameLoopCleanup();
static uint16_t GameManager_EvaluateWinner();
static void GameManager_AnnounceWinner(uint16_t team);
static void GameManager_DrawTurnCounter(int32_t turn_count);
static void GameManager_DrawTimer(char* text, int32_t color);
static bool GameManager_ProcessTextInput(int32_t key);
static bool GameManager_DebugDelayedEndTurn(SmartList<UnitInfo>& units);
static void GameManager_ProcessKey();
static int32_t GameManager_GetBuilderUnitCursor(UnitInfo* unit1, int32_t grid_x, int32_t grid_y, UnitInfo* unit2);
static int32_t GameManager_GetAirUnitCursor(UnitInfo* unit1, int32_t grid_x, int32_t grid_y, UnitInfo* unit2);
static bool GameManager_IsActivationAdmitted(UnitInfo* unit);
static UnitInfo* GameManager_GetUnitWithCargoType(Complex* complex, int32_t cargo_type);
static UnitInfo* GameManager_GetTransferSource(UnitInfo* unit, UnitInfo* target);
static int32_t GameManager_GetUnitActionCursor(UnitInfo* unit1, int32_t grid_x, int32_t grid_y, UnitInfo* unit2);
static bool GameManager_IsValidTransferTarget(UnitInfo* unit1, UnitInfo* unit2);
static void GameManager_SetUnitOrder(const UnitOrderType, const UnitOrderStateType state, UnitInfo* unit,
                                     int32_t grid_x, int32_t grid_y, const UnitInfo::OrderContext& context = {});
static bool GameManager_IsValidStealTarget(UnitInfo* unit1, UnitInfo* unit2);
static bool GameManager_IsValidDisableTarget(UnitInfo* unit1, UnitInfo* unit2);
static int32_t GameManager_GetMilitaryCursor(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
static void GameManager_UnitSelectOther(UnitInfo* unit1, UnitInfo* unit2, int32_t grid_x, int32_t grid_y);
static void GameManager_UnitSelect(UnitInfo* unit);
static void GameManager_SelectCellUnit(UnitInfo* selected, int32_t grid_x, int32_t grid_y);
static void GameManager_ClickUnit(UnitInfo* unit1, UnitInfo* unit2, int32_t grid_x, int32_t grid_y);
static bool GameManager_UpdateSelection(UnitInfo* unit1, UnitInfo* unit2, int32_t grid_x, int32_t grid_y);
static void GameManager_SetGridOffset(int32_t grid_x_offset, int32_t grid_y_offset);
static void GameManager_ProcessInput();
static void GameManager_UpdatePopupHint();
static void GameManager_RepeatLastBuild();
static bool GameManager_CargoSelection(uint16_t team);
static void GameManager_UpdateTurnTimer(bool mode, int32_t turn_time);
static void GameManager_DrawDisplayPanel(int32_t control_id, const char* text, int32_t color, int32_t ulx = 0);
static void GameManager_ProgressBuildState(uint16_t team);
static void GameManager_UpdateGuiControl(uint16_t team);
static uint16_t GameManager_GetCrc16(uint16_t data, uint16_t crc_checksum);
static uint16_t GameManager_GetUnitListChecksum(SmartList<UnitInfo>* units, uint16_t team, uint16_t crc_checksum);
static bool GameManager_CheckDesync();
static void GameManager_UpdateGui(uint16_t team, int32_t game_state, bool enable_autosave,
                                  bool begin_computer_turns = false);
static void GameManager_SaveAtTurnStart(uint16_t team, int32_t game_state, bool enable_autosave);
static bool GameManager_AreTeamsFinishedTurn();
static void GameManager_ProgressTurn();
static void GameManager_ResetRenderState();
static bool GameManager_ProcessPopupMenuInput(int32_t key);
static void GameManager_PunishCheater();
static void GameManager_ProcessCheatCodes();
static void GameManager_AnnounceWinner(uint16_t team);
static void GameManager_UpdateScoreGraph();
static void GameManager_InitUnitsAndGameState();
static bool GameManager_InitGame();
static void GameManager_UpdateHumanPlayerCount();
static void GameManager_MenuAnimateDisplayControls();
static bool GameManager_InitPopupButtons(UnitInfo* unit);
static bool GameManager_IsPlayerTurn();
static bool GameManager_IsPlayerOrderAdmitted(UnitInfo* unit);
static bool GameManager_IsPopupAdmitted(UnitInfo* unit);
static bool GameManager_CanEndTurn(uint16_t team);
static void GameManager_UpdateGridCenterOffset(bool minimap_zoom_state);
static void GameManager_UpdatePanelButtons(uint16_t team);
static void GameManager_ApplyDisplayButtons(int32_t buttons);
static void GameManager_ArmDisplayMemory();
static void GameManager_FlushDisplayMemory();
static void GameManager_UpdateDisplayMemory();
static bool GameManager_IsDisplayMemoryOn();
static DisplayMemoryState GameManager_GetRememberedDisplayState();

/* item 132: the display states the settings were last given, and whether the changes are written to them */
static DisplayMemoryState GameManager_LastDisplayState;
static bool GameManager_IsDisplayMemoryArmed;
static bool GameManager_IsDisplayMemoryDirty;
static uint64_t GameManager_DisplayMemoryChanged;
static int32_t GameManager_GetMapViewStartLimit(int32_t map_pixels, int32_t window_pixels, int32_t view_pixels);
static int32_t GameManager_GetMapViewEnd(int32_t start, int32_t map_pixels, int32_t window_pixels, int32_t view_pixels);
static bool GameManager_MoveMainMapView(int32_t ulx, int32_t uly);
static bool GameManager_ScrollMainMapView(int32_t& offset_x, int32_t& offset_y);
static bool GameManager_CenterMainMapView(int32_t ulx, int32_t uly);
static void GameManager_UpdateZoomSlider();
static void GameManager_MenuClickLockButton(bool rest_state);
static void GameManager_MenuClickReportButton();
static void GameManager_MenuClickStatusButton(bool rest_state);
static void GameManager_MenuClickRangeButton(bool rest_state);
static void GameManager_MenuClickColorsButton(bool rest_state);
static void GameManager_MenuClickHitsButton(bool rest_state);
static void GameManager_MenuClickPathsButton(bool rest_state);
static void GameManager_MenuClickAmmoButton(bool rest_state);
static void GameManager_MenuClickMinimap2xButton(bool rest_state);
static void GameManager_MenuClickMinimapTntButton(bool rest_state);
static void GameManager_MenuClickHelpButton();
static void GameManager_MenuClickPlayFlicButton();
static void GameManager_MenuClickPauseFlicButton();
static void GameManager_MenuClickCycleCategory(int32_t direction);
static void GameManager_MenuClickCycleUnit(int32_t direction);
static void GameManager_CreateCycleButton(int32_t index);
static void GameManager_UpdateCycleButtons();
static void Checklist_Toggle();
static void Checklist_ClosePanel();
static void Checklist_CreateButton(int32_t index);
static void Checklist_UpdateButton();
static void Checklist_RefreshCounts();
static bool Checklist_IsPanelOpen();
static bool Checklist_IsMouseOverPanel(int32_t x, int32_t y);
static void Checklist_UpdateDisplay(bool force);
static void GameManager_RedrawTopBarButtons();
static void Checklist_SelectRow(int32_t row);
/* the key values of the lines of the open checklist panel, handled in GameManager_ProcessKey (item 50) */
static constexpr int32_t Checklist_KeyRow{0x2100};
static void CycleFilter_ClosePanel();
static bool CycleFilter_IsPanelOpen();
static bool CycleFilter_IsMouseOverPanel(int32_t x, int32_t y);
static void CycleFilter_SelectRow(int32_t row);
static constexpr int32_t CycleFilter_KeyRow{0x2200};
static void GameManager_MenuClickChecklistButton();
/* item 229: the Behavior button and panel, see the behavior section; the key values of its lines and modes */
static constexpr int32_t Behavior_KeyRow{0x2300};
static constexpr int32_t Behavior_KeyMode{0x2340};
static void Behavior_ClosePanel();
static bool Behavior_IsPanelOpen();
static bool Behavior_IsMouseOverPanel(int32_t x, int32_t y);
static bool Behavior_IsMouseOverModes(int32_t x, int32_t y);
static bool Behavior_IsMouseOverButton(int32_t x, int32_t y);
static bool Behavior_IsJustOpened();
static void Behavior_SelectKind(int32_t kind);
static void Behavior_SelectMode(int32_t index);
static void Behavior_UpdateButton();
static void Behavior_CreateButton(int32_t index);
static void Behavior_Toggle();
static void Behavior_RedrawPanel();
static bool Behavior_IsOn();
static void MoveUnits_CreateButton(int32_t index);
static void MoveUnits_UpdateButton();
static void AiButtons_CreateButton(int32_t index);
static void AiButtons_UpdateButtons();
static void AiButtons_Toggle(int32_t index);
static bool AiButtons_IsOn();
static void EventsButton_Update();
static void EventsButton_ShowState();
static void EventsButton_Toggle();
static bool AiButtons_IsWatchOn();
static bool MoveUnits_IsOn();
static void GameManager_MenuClickMoveUnitsButton();
static void GameManager_TryEndTurn();
static void MoveUnits_ProcessStartOfTurn();

/* item 79: the turn of the team began, its queued moves may go on at the start of the turn */
static bool MoveUnits_StartOfTurnPending[PLAYER_TEAM_MAX];
static void GameManager_MenuClickFindButton();
static void GameManager_MenuClickScanButton(bool rest_state);
static void GameManager_MenuClickChatGoalButton();
static void GameManager_MenuClickPreferencesButton();
static void GameManager_MenuClickFileButton(bool is_saving_allowed);
static void GameManager_MenuClickGridButton(bool rest_state);
static void GameManager_MenuClickEndTurnButton(bool rest_state);
static void GameManager_MenuClickSurveyButton(bool rest_state);

static void GameManager_SaveLoadGame(bool save_load_mode);
static void GameManager_MenuInitDisplayControls();
static void GameManager_DrawMouseCoordinates(int32_t x, int32_t y);
static bool GameManager_HandleProximityOverlaps();
static bool GameManager_IsValidStartingPosition(int32_t grid_x, int32_t grid_y);
static int32_t GameManager_GetSiteParity();
static bool GameManager_IsPickableStartingPosition(int32_t grid_x, int32_t grid_y);
static uint8_t GameManager_GetWindowCursor(int32_t grid_x, int32_t grid_y);
static void GameManager_PathBuild(UnitInfo* unit, bool finish_chain = false);
static bool GameManager_IsSquareBuild(UnitInfo* unit);
static bool GameManager_IsSquareBuildAccessible(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
static bool GameManager_IsBuilderTrapped(UnitInfo* unit, int32_t grid_x, int32_t grid_y, ResourceID unit_type,
                                         const Rect* blocked = nullptr);
static UnitInfo* GameManager_FindBuilderTrappedBy(UnitInfo* unit, int32_t grid_x, int32_t grid_y, ResourceID unit_type,
                                                  ResourceID* built_type_out);
static void GameManager_ReloadUnit(UnitInfo* unit1, UnitInfo* unit2);
static void GameManager_RepairUnit(UnitInfo* unit1, UnitInfo* unit2);
static void GameManager_TransferCargo(UnitInfo* unit1, UnitInfo* unit2);
void GameManager_StartTransfer(UnitInfo* unit, UnitInfo* partner, int32_t cargo_transferred);
static bool GameManager_IsPopupMenuAvailable();
static bool GameManager_IsFillEmptyUnit(UnitInfo* unit);
static bool GameManager_ProcessFillEmptyKey(int32_t key);
static bool GameManager_ProcessRepeatBuildKey(int32_t key);
static bool GameManager_ProcessBuildHotkey(int32_t key);
static bool GameManager_ProcessCloneKey(int32_t key);
static bool GameManager_IsCycleAllowed();
static bool GameManager_ProcessGroupKey(int32_t key);
static void GameManager_StealUnit(UnitInfo* unit1, UnitInfo* unit2);
static void GameManager_DisableUnit(UnitInfo* unit1, UnitInfo* unit2);
static void GameManager_FindValidStartingPosition(Point* position);
static void GameManager_PopulateMapWithResources();
static void GameManager_FindSpot(Point* point);
static void GameManager_SpawnAlienDerelicts(Point point, int32_t alien_unit_value);
static void GameManager_PopulateMapWithAlienUnits(int32_t alien_seperation, int32_t alien_unit_value);
static void GameManager_ProcessTeamMissionSupplyUnits(uint16_t team);
static void GameManager_FlicButtonRFunction(ButtonID bid, intptr_t value);
static void GameManager_DrawBuilderUnitStatusMessage(UnitInfo* unit);
static void GameManager_DrawDisabledUnitStatusMessage(UnitInfo* unit);
static void GameManager_PlayUnitStatusVoice(UnitInfo* unit);
static void GameManager_DrawUnitStatusMessage(UnitInfo* unit);
static void GameManager_MenuDeinitDisplayControls();
static void GameManager_SpawnNewUnits(uint16_t team, SmartList<UnitInfo>* units, uint32_t* counts);
static char* GameManager_PrependMessageChunk(const char* chunk, char* message);
static void GameManager_ReportNewUnitsMessage(uint32_t* counts, const std::string& lead_text);
static void GameManager_DrawCycleCount(bool force);
static void GameManager_TickCycleCount();
static void GameManager_DrawProximityZones(int32_t grid_x, int32_t grid_y);
static int32_t GameManager_UpdateProximityState(uint16_t team);
static UnitInfo* GameManager_GetFirstRelevantUnit(uint16_t team);
static bool GameManager_IsUnitNextToPosition(UnitInfo* unit, int32_t grid_x, int32_t grid_y);
static bool GameManager_IsInteractable(UnitInfo* unit);
static void GameManager_DrawInfoDisplayRowIcons(uint8_t* buffer, int32_t full_width, int32_t width, int32_t height,
                                                ResourceID icon, int32_t current_value, int32_t base_value);
static void GameManager_DrawInfoDisplayRow(const char* label, int32_t window_id, ResourceID icon, int32_t current_value,
                                           int32_t base_value, int32_t factor);
static void GameManager_DrawInfoDisplayType2(UnitInfo* unit);
static void GameManager_DrawInfoDisplayType1(UnitInfo* unit);
static void GameManager_DrawInfoDisplayType3(UnitInfo* unit);
static bool GameManager_SyncTurnTimer();
static bool GameManager_IsTickDue();
static bool GameManager_IsTickRenderDue();
#if !defined(NDEBUG)
static void GameManager_ToggleTimerMode();
static void GameManager_LogTurnTimeout();
#endif /* !defined(NDEBUG) */
static void GameManager_MenuCreateFlic(ResourceID unit_type, int32_t ulx, int32_t uly);
static void GameManager_DrawFlic(Rect* bounds);
static void GameManager_AdvanceFlic();
static void GameManager_DrawCircle(UnitInfo* unit, WindowInfo* window, int32_t radius, int32_t color,
                                   bool is_scan = false);
static bool GameManager_GetRangeIndicatorBounds(UnitInfo* unit, Rect* bounds);
static void GameManager_DrawRing(WindowInfo* window, int32_t center_x, int32_t center_y, int32_t radius, int32_t color,
                                 bool is_wider = false);
static void GameManager_RenderMap();
static void GameManager_UpdateProductions(uint16_t team, SmartList<UnitInfo>* units);
static void GameManager_ResupplyUnits(uint16_t team, SmartList<UnitInfo>* units);
static bool GameManager_IsEconomyOrderPending(uint16_t team);
static void GameManager_ManageEconomy(uint16_t team);
static Point GameManager_GetStartPositionMiningStation(uint16_t team);
static Point GameManager_GetStartingPositionPowerGenerator(Point point, uint16_t team);
static float GameManager_GetScrollRateLimit();
static float GameManager_UpdateScrollRateLimit();
static Point GameManager_GetMinimapPosition();
static void GameManager_TeamTurnTurnBased(int32_t& game_state);
static void GameManager_TeamTurnConcurrent(int32_t& game_state);
static bool GameManager_TeamTurnFinish(uint32_t turn_counter_session_start, uint16_t team_winner);
static void GameManager_RenderScanRangeIndicators();
static bool GameManager_IsRangeOnGridLines();
static void GameManager_DrawRangeOutline(WindowInfo* window, Point cell, int32_t range, int32_t color, bool is_wider);
static void GameManager_RenderAutoAreaIndicator();
static void GameManager_RenderPathLines();
static bool GameManager_IsSeriesBuild(UnitInfo* unit);
static void GameManager_RenderSeriesPreview();
static void GameManager_RenderOtherBuildLines();
static void GameManager_RenderSiteZones();
static void GameManager_RenderSurveyIndicator(DrawMapBuffer* drawmap);
static void GameManager_RenderMultiSelectIndicator();
static void GameManager_DrawTurnOverview();
static void GameManager_TurnOverviewClearButton();
bool GameManager_IsTurnOverviewActive();
void GameManager_TurnOverviewButtonPFunc(ButtonID bid, intptr_t value);
void GameManager_MenuCreateFlic(ResourceID unit_type, int32_t ulx, int32_t uly);
static void GameManager_RenderMinimap();

/* The waits for the units at the end of a turn (bug report 013: a turn based turn that never passed to the next team):
 * after 20 seconds the units that keep the wait are logged, then every minute; the bug report shows them too.
 */
static const char* GameManager_EndTurnWaitName{nullptr};
static uint64_t GameManager_EndTurnWaitSince{0};
static uint64_t GameManager_EndTurnWaitNextLog{0};

static void GameManager_BeginEndTurnWait(const char* name) {
    GameManager_EndTurnWaitName = name;
    GameManager_EndTurnWaitSince = SDL_GetTicks();
    GameManager_EndTurnWaitNextLog = GameManager_EndTurnWaitSince + 20000;
}

static void GameManager_EndEndTurnWait() { GameManager_EndTurnWaitName = nullptr; }

static void GameManager_WatchEndTurnWait() {
    const uint64_t now = SDL_GetTicks();

    if (GameManager_EndTurnWaitName && now >= GameManager_EndTurnWaitNextLog) {
        GameManager_EndTurnWaitNextLog = now + 60000;

        SDL_Log("End of turn %i: %s for %i s: %s", GameManager_TurnCounter, GameManager_EndTurnWaitName,
                static_cast<int32_t>((now - GameManager_EndTurnWaitSince) / 1000),
                Access_DescribeTaskEvents(8).c_str());
    }
}

std::string GameManager_DescribeEndTurnWait() {
    if (!GameManager_EndTurnWaitName) {
        return {};
    }

    return std::format("{} for {} s", GameManager_EndTurnWaitName,
                       (SDL_GetTicks() - GameManager_EndTurnWaitSince) / 1000);
}

void GameManager_TeamTurnTurnBased(int32_t& game_state) {
    bool enable_autosave;

    AILOG(log, "Turn based team turn.");

    enable_autosave = true;

    for (uint8_t team = (game_state == GAME_STATE_10_LOAD_GAME) ? GameManager_ActiveTurnTeam : PLAYER_TEAM_RED;
         team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE &&
            UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_ELIMINATED) {
            if (game_state != GAME_STATE_10_LOAD_GAME) {
                GameManager_ManageEconomy(team);
            }

            if (GameManager_DemoMode) {
                Access_UpdateMinimapFogOfWar(team, GameManager_AllVisible);

                GameManager_PlayerTeam = team;
            }

            UnitsManager_TeamInfo[team].finished_turn = false;
            MoveUnits_StartOfTurnPending[team] = (game_state != GAME_STATE_10_LOAD_GAME);

            GameManager_UpdateGui(team, game_state, enable_autosave);

            if (GameManager_GameState == GAME_STATE_10_LOAD_GAME) {
                game_state = GAME_STATE_10_LOAD_GAME;
                GameManager_GameState = GAME_STATE_8_IN_GAME;
                break;
            }

            if (GameManager_GameState != GAME_STATE_9_END_TURN) {
                break;
            }

            GameManager_ResetRenderState();

            GameManager_BeginEndTurnWait("turn based, waiting for the units of the team to stop");

            while (GameManager_GameState == GAME_STATE_9_END_TURN && Access_AreTaskEventsPending()) {
                GameManager_ProgressTurn();
                GameManager_WatchEndTurnWait();
            }

            GameManager_EndEndTurnWait();

            if (GameManager_GameState == GAME_STATE_10_LOAD_GAME) {
                game_state = GAME_STATE_10_LOAD_GAME;
                GameManager_GameState = GAME_STATE_8_IN_GAME;
                break;
            }

            if (GameManager_GameState != GAME_STATE_9_END_TURN) {
                break;
            }

            GameManager_GuiSwitchTeam(GameManager_PlayerTeam);

            game_state = GAME_STATE_8_IN_GAME;
            enable_autosave = false;
        }
    }
}

void GameManager_TeamTurnConcurrent(int32_t& game_state) {
    AILOG(log, "Concurrent team turn.");

    if (Remote_IsNetworkGame) {
        Remote_WaitBeginTurnAcknowledge();
    }

    for (uint8_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (game_state != GAME_STATE_10_LOAD_GAME && UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE &&
            UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_ELIMINATED) {
            GameManager_ManageEconomy(team);
        }
    }

    for (uint8_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (game_state != GAME_STATE_10_LOAD_GAME && GameManager_PlayerTeam != team &&
            (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER ||
             UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_REMOTE)) {
            GameManager_ActiveTurnTeam = team;

            GameManager_ProgressBuildState(GameManager_ActiveTurnTeam);
        }
    }

    /* single player and hot seat: the computer players begin their turn after the turn start save in
     * GameManager_UpdateGui(), so that a load of the save starts the turn the same way; network games keep the order of
     * the original game
     */
    const bool begin_computer_turns_later = !Remote_IsNetworkGame;

    if (!begin_computer_turns_later) {
        for (uint8_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (team != GameManager_PlayerTeam && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
                Ai_BeginTurn(team);
            }
        }
    }

    GameManager_UpdateGui(GameManager_PlayerTeam, game_state, true, begin_computer_turns_later);

    AILOG_LOG(log, "Waiting for all teams to end turn.");

    GameManager_EnableMainMenu(nullptr);

    if (GameManager_GameState == GAME_STATE_9_END_TURN && !GameManager_AreTeamsFinishedTurn()) {
        if (Remote_IsNetworkGame) {
            MessageManager_DrawMessage(_(758a), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        } else {
            MessageManager_DrawMessage(_(c977), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
        }

        while (GameManager_GameState == GAME_STATE_9_END_TURN && !GameManager_AreTeamsFinishedTurn()) {
            GameManager_ProgressTurn();
        }
    }

    if (GameManager_GameState == GAME_STATE_9_END_TURN) {
        GameManager_PlayMode = PLAY_MODE_UNKNOWN;

        GameManager_ResetRenderState();

        AILOG_LOG(log, "Waiting for units to finish moving.  Game status = {}.", GameManager_GameState);

        GameManager_BeginEndTurnWait("waiting for the units to stop");

        while (GameManager_GameState == GAME_STATE_9_END_TURN && Access_AreTaskEventsPending()) {
            GameManager_ProgressTurn();
            GameManager_WatchEndTurnWait();
        }

        GameManager_EndEndTurnWait();

        if (Remote_IsNetworkGame) {
            if (ResourceManager_GetSettings()->GetNumericValue("log_file_debug")) {
                MessageManager_DrawMessage(_(0d6b), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
                Remote_AnalyzeDesync();
            }
        }
    }

    AILOG_LOG(log, "Getting ready for next turn.  Game status = {}.", GameManager_GameState);

    GameManager_PlayMode = PLAY_MODE_SIMULTANEOUS_MOVES;

    GameManager_GuiSwitchTeam(GameManager_PlayerTeam);

    if (GameManager_GameState == GAME_STATE_10_LOAD_GAME) {
        game_state = GAME_STATE_10_LOAD_GAME;
        GameManager_GameState = GAME_STATE_8_IN_GAME;

    } else if (GameManager_GameState == GAME_STATE_9_END_TURN) {
        game_state = GAME_STATE_8_IN_GAME;
    }
}

bool GameManager_TeamTurnFinish(uint32_t turn_counter_session_start, uint16_t team_winner) {
    bool result{false};

    if (GameManager_GameState == GAME_STATE_9_END_TURN) {
        AILOG(log, "End turn {}.", GameManager_TurnCounter);

        GameManager_GameState = GAME_STATE_8_IN_GAME;

        AILOG_LOG(log, "Checking victory conditions.");

        Elimination_EndTurn();

        if (menu_check_end_game_conditions(GameManager_TurnCounter, turn_counter_session_start, GameManager_DemoMode)) {
            result = true;

        } else {
            for (uint8_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
                UnitsManager_TeamInfo[team].finished_turn = false;
                MoveUnits_StartOfTurnPending[team] = true;
            }

            GameManager_UpdateScoreGraph();

            ++GameManager_TurnCounter;

            /* the scouts look at what the team has not seen for the longest time (item 76) */
            AutoScout_UpdateAllSeen();

            GameManager_AnnounceWinner(team_winner);
        }
    }

    return result;
}

void GameManager_GameLoop(int32_t game_state) {
    uint32_t turn_counter_session_start;
    uint16_t team_winner;

    {
        GameManager_MenuItems[0].label = _(abc7);
        GameManager_MenuItems[1].label = _(6696);
        GameManager_MenuItems[5].label = _(7391);
        GameManager_MenuItems[6].label = _(e2e9);
        GameManager_MenuItems[7].label = _(1ff5);
        GameManager_MenuItems[9].label = _(dacc);
        GameManager_MenuItems[10].label = _(460b);
        GameManager_MenuItems[11].label = _(211b);
        GameManager_MenuItems[12].label = _(920e);
        GameManager_MenuItems[13].label = _(88c4);
        GameManager_MenuItems[14].label = _(5995);
        GameManager_MenuItems[15].label = _(7429);
        GameManager_MenuItems[16].label = _(5de7);
        GameManager_MenuItems[17].label = _(ea1c);
        GameManager_MenuItems[18].label = _(0d7d);
        GameManager_MenuItems[19].label = _(e2b1);
        GameManager_MenuItems[23].label = _(6af6);
    }

    const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

    if (game_state == GAME_STATE_10_LOAD_GAME && mission_category == MISSION_CATEGORY_DEMO) {
        GameManager_DemoMode = true;

    } else {
        GameManager_DemoMode = false;
    }

    AILOG(log, "Main game loop start.");

    GameManager_AutoSaveWritten = false;

    GameManager_GameSetup(game_state);

    turn_counter_session_start = GameManager_TurnCounter;

    while (GameManager_GameState == GAME_STATE_8_IN_GAME) {
        if (Autoplay_IsOn()) {
            Autoplay_TurnStart(GameManager_TurnCounter);
        }

        team_winner = GameManager_EvaluateWinner();
        GameManager_DrawTurnCounter(GameManager_TurnCounter);

        if (GameManager_PlayMode == PLAY_MODE_SIMULTANEOUS_MOVES) {
            GameManager_TeamTurnConcurrent(game_state);

        } else {
            GameManager_TeamTurnTurnBased(game_state);
        }

        if (GameManager_TeamTurnFinish(turn_counter_session_start, team_winner)) {
            break;
        }
    }

    AILOG_LOG(log, "Main game loop end.");

    GameManager_GameLoopCleanup();

    if (GameManager_GameState == GAME_STATE_15_FATAL_ERROR) {
        ResourceManager_ExitGame(EXIT_CODE_THANKS);
    }

    ResourceManager_GetSoundManager().PlayMusic(MAIN_MSC, false);
}

void GameManager_UpdateDrawBounds() {
    Rect bounds;

    DrawMap_ClearDirtyZones();

    rect_init(&bounds, GameManager_MapWindowDrawBounds.ulx, GameManager_MapWindowDrawBounds.uly,
              GameManager_MapWindowDrawBounds.lrx + 1, GameManager_MapWindowDrawBounds.lry + 1);

    GameManager_RenderFlag2 = true;
    GameManager_RenderMinimapDisplay = true;
    GameManager_RenderFlag1 = true;

    Drawmap_UpdateDirtyZones(&bounds);
}

void GameManager_AddDrawBounds(Rect* bounds) {
    if (Autoplay_IsOn()) {
        return;
    }

    Rect new_bounds;

    rect_init(&new_bounds, bounds->ulx, bounds->uly, bounds->lrx + 1, bounds->lry + 1);

    Drawmap_UpdateDirtyZones(&new_bounds);

    GameManager_RenderFlag1 = true;
}

void GameManager_DeployUnit(uint16_t team, ResourceID unit_type, int32_t grid_x, int32_t grid_y) {
    SmartPointer<UnitInfo> unit;
    uint32_t flags;
    ResourceID slab_type;

    unit = UnitsManager_DeployUnit(unit_type, team, nullptr, grid_x, grid_y, 0);

    flags = unit->flags;

    QuickBuild_UpdateAmphibiousUnitImageBase(&*unit, Point(grid_x, grid_y));

    if ((flags & REQUIRES_SLAB) && Access_IsAnyLandPresent(grid_x, grid_y, flags)) {
        if (flags & BUILDING) {
            slab_type = LRGSLAB;

        } else {
            slab_type = SMLSLAB;
        }

        UnitsManager_DeployUnit(slab_type, team, nullptr, grid_x, grid_y,
                                Randomizer_Generate(ResourceManager_GetUnit(slab_type).GetFrameInfo().image_count));
    }

    if (UnitsManager_IsMiningStation(unit_type)) {
        UnitsManager_SetInitialMining(&*unit, grid_x, grid_y);
    }

    if (unit->IsComplexMember()) {
        UnitsManager_UpdateConnectors(&*unit);
    }

    // Check for enemy mines at the deployment location
    Access_TriggerEnemyMine(team, grid_x, grid_y);

    // Update minimap fog of war if this is the player's team
    if (team == GameManager_PlayerTeam) {
        Access_UpdateMinimapFogOfWar(team, GameManager_AllVisible);
        GameManager_RenderMinimapDisplay = true;
    }
}

void GameManager_DrawUnitSelector(uint8_t* buffer, int32_t pitch, int32_t offsetx, int32_t height, int32_t offsety,
                                  int32_t bottom, int32_t item_height, int32_t top, int32_t scaling_factor,
                                  int32_t is_big_sprite, bool double_marker) {
    uint8_t color;
    int32_t loop_count;
    int32_t scaled_size2;
    int32_t size2;
    int32_t scaled_size1;
    int32_t size1;

    if (is_big_sprite) {
        size1 = 32;
    } else {
        size1 = 16;
    }

    scaled_size1 = (size1 * GFX_SCALE_DENOMINATOR) / scaling_factor;

    if (is_big_sprite) {
        size2 = 128;
    } else {
        size2 = 64;
    }

    scaled_size2 = (size2 * GFX_SCALE_DENOMINATOR) / scaling_factor - 2;

    if (double_marker) {
        loop_count = 3;
    } else {
        loop_count = 1;
    }

    if (double_marker) {
        color = GameManager_MarkerColor;
    } else {
        color = 0xFF;
    }

    for (int32_t i = 0; i < loop_count; ++i) {
        if (height >= bottom && height <= top && scaled_size1 + offsetx >= offsety && offsetx <= item_height) {
            draw_line(buffer, pitch, std::max(offsetx, offsety), height, std::min(scaled_size1 + offsetx, item_height),
                      height, color);
        }

        if (offsetx >= offsety && offsetx <= item_height && scaled_size1 + height >= bottom && height <= top) {
            draw_line(buffer, pitch, offsetx, std::max(height, bottom), offsetx, std::min(scaled_size1 + height, top),
                      color);
        }

        offsetx += scaled_size2;

        if (height >= bottom && height <= top && offsetx >= offsety && offsetx - scaled_size1 <= item_height) {
            draw_line(buffer, pitch, std::max(offsetx - scaled_size1, offsety), height, std::min(offsetx, item_height),
                      height, color);
        }

        if (offsetx >= offsety && offsetx <= item_height && scaled_size1 + height >= bottom && height <= top) {
            draw_line(buffer, pitch, offsetx, std::max(height, bottom), offsetx, std::min(scaled_size1 + height, top),
                      color);
        }

        height += scaled_size2;

        if (height >= bottom && height <= top && offsetx >= offsety && offsetx - scaled_size1 <= item_height) {
            draw_line(buffer, pitch, std::max(offsetx - scaled_size1, offsety), height, std::min(offsetx, item_height),
                      height, color);
        }

        if (offsetx >= offsety && offsetx <= item_height && height >= bottom && height - scaled_size1 <= top) {
            draw_line(buffer, pitch, offsetx, std::min(height, top), offsetx, std::max(height - scaled_size1, bottom),
                      color);
        }

        offsetx -= scaled_size2;

        if (height >= bottom && height <= top && scaled_size1 + offsetx >= offsety && offsetx <= item_height) {
            draw_line(buffer, pitch, std::max(offsetx, offsety), height, std::min(scaled_size1 + offsetx, item_height),
                      height, color);
        }

        if (offsetx >= offsety && offsetx <= item_height && height >= bottom && height - scaled_size1 <= top) {
            draw_line(buffer, pitch, offsetx, std::min(height, top), offsetx, std::max(height - scaled_size1, bottom),
                      color);
        }

        height -= scaled_size2;
        scaled_size2 -= 2;
        ++offsetx;
        ++height;
        --scaled_size1;
        color ^= 0xFF;
    }
}

/* The player ends the turn while picking lines for a builder: the lines picked so far count, as with a right click. The
 * line the mouse is on does not.
 */
static void GameManager_FinishPickedLines() {
    if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->GetOrderState() == ORDER_STATE_SELECT_SITE &&
        GameManager_TempTape != nullptr &&
        (!GameManager_PathChainEnds.empty() || !GameManager_SeriesChainSites.empty())) {
        GameManager_PathBuild(&*GameManager_SelectedUnit, true);
    }

    SeriesCont_EndTurn(GameManager_SelectedUnit.Get());
}

/* Ends the human player's turn exactly like a click on the End Turn button, for the [ENDTURN] test command and the
 * human team of a test game (autoplay); the production is optimized in one go like the final pass of the repeated
 * button handler calls.
 */
void GameManager_DebugEndTurn() {
    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
    GameManager_FinishPickedLines();
    GameManager_ResetRenderState();

    if (!GameManager_RefreshOrders(GameManager_PlayerTeam, true)) {
        GameManager_MenuClickEndTurnButton(true);
    }
}

bool GameManager_RefreshOrders(uint16_t team, bool check_production) {
    CTInfo* team_info;
    bool is_player;
    char message[200];

    team_info = &UnitsManager_TeamInfo[team];

    is_player = team_info->team_type == TEAM_TYPE_PLAYER;

    SDL_assert(team_info->team_type != TEAM_TYPE_REMOTE);

    const auto& complexes = team_info->team_units->GetComplexes();

    for (auto it = complexes.Begin(), it_end = complexes.End(); it != it_end; ++it) {
        Access_UpdateResourcesTotal(it->Get());

        if (!GameManager_OptimizeProduction(team, it->Get(), is_player, true) && !check_production) {
            return false;
        }

        if (ProductionManager_UpdateIndustryOrders(team, it->Get()) && is_player) {
            sprintf(message, _(a9fd), (*it).GetId());

            MessageManager_DrawMessage(message, MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS, false, true);
        }
    }

    /* what happens from now on is new for the player at the start of the next turn */
    if (is_player) {
        TurnEvents_EndTurn(team);
    }

    /* auto units that move at the end of the turn pick their jobs and order their moves now, so that the end of the
     * turn waits for them (item 78)
     */
    if (is_player && !Remote_IsNetworkGame) {
        AutoUnits_RunEndTurnPass(team);

        /* the turrets and units on sentry that shoot at the end of the turn (items 145 and 146) */
        SentryFire_RunEndTurnPass(team);
    }

    Access_RenewAttackOrders(UnitsManager_MobileLandSeaUnits, team);
    Access_RenewAttackOrders(UnitsManager_MobileAirUnits, team);

    UnitsManager_TeamInfo[team].finished_turn = true;

    // Exit QuickBuild menu when player's turn ends
    if (team == GameManager_PlayerTeam && QuickBuild_MenuActive) {
        QuickBuild_MenuActive = false;
        GameManager_MenuUnitSelect(nullptr);
    }

    GameManager_ProcessTick(false);

    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_Signal(REMOTE_PACKET_06, team, 0);
    }

    GameManager_HandleTurnTimer();

    if (GameManager_PlayerTeam == team || !GameManager_PlayMode) {
        GameManager_GameState = GAME_STATE_9_END_TURN;

        GameManager_MenuClickEndTurnButton(false);
    }

    return true;
}

void GameManager_HandleTurnTimer() {
    if (GameManager_PlayMode != PLAY_MODE_TURN_BASED) {
        int32_t timer_setting = ResourceManager_GetSettings()->GetNumericValue("endturn");
        bool flag = false;

        if (timer_setting < 15) {
            for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
                if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER &&
                    !UnitsManager_TeamInfo[team].finished_turn) {
                    timer_setting = 15;
                    flag = true;
                }
            }
        }

        if (timer_setting > 0 && !GameManager_RequestMenuExit) {
            if (GameManager_TurnTimerValue && !flag) {
                timer_setting = std::min(timer_setting, GameManager_TurnTimerValue);
            }

            GameManager_UpdateTurnTimer(true, timer_setting);
        }
    }
}

/* The box at the lower left of the map that shows, while a landing site is picked, the square the upper left corner of
 * the mining station takes: the site under the mouse itself (the resources are placed after every team has landed,
 * with enough of them at each site, see GameManager_PopulateMapWithResources). \p window_bounds gets it in pixels of
 * the map window, \p map_bounds in map pixels for GameManager_AddDrawBounds.
 */
static constexpr int32_t GameManager_SiteLabelWidth{180};
static constexpr int32_t GameManager_SiteLabelHeight{14};
static constexpr int32_t GameManager_SiteLabelMargin{6};

/* The "site_info" preference (item 130): under the label two more lines, the size of the map and how many squares lie
 * between the mining station (its two squares) and each edge of the map: Left is the number of squares left of its left
 * column, Right the number right of its right column, the same for Top and Bottom, so that a station against the edge
 * has 0 there and the four numbers and the 2 squares of the station add up to the map size.
 */
static constexpr int32_t GameManager_SiteInfoLines{2};

static bool GameManager_IsSiteInfoOn() { return ResourceManager_GetSettings()->GetNumericValue("site_info", 1) != 0; }

/* the width of the box: the label, or with the info lines the widest of them as they are with the widest numbers */
static int32_t GameManager_GetSiteLabelWidth() {
    int32_t width = GameManager_SiteLabelWidth;

    if (GameManager_IsSiteInfoOn()) {
        char text[100];

        Text_SetFont(GNW_TEXT_FONT_5);

        snprintf(text, sizeof(text), _(de9a), 999, 999, 999, 999);
        width = std::max(width, Text_GetWidth(text) + 8);

        snprintf(text, sizeof(text), _(de99), 999, 999);
        width = std::max(width, Text_GetWidth(text) + 8);
    }

    return width;
}

static void GameManager_GetSiteLabelBounds(Rect* window_bounds, Rect* map_bounds) {
    WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    Rect bounds;
    const int32_t lines = GameManager_IsSiteInfoOn() ? 1 + GameManager_SiteInfoLines : 1;

    bounds.ulx = GameManager_SiteLabelMargin;
    bounds.lry = (window->window.lry - window->window.uly) - GameManager_SiteLabelMargin;
    bounds.uly = bounds.lry - lines * GameManager_SiteLabelHeight;
    bounds.lrx = bounds.ulx + GameManager_GetSiteLabelWidth();

    if (window_bounds) {
        *window_bounds = bounds;
    }

    if (map_bounds) {
        map_bounds->ulx =
            ((bounds.ulx * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) + GameManager_MapWindowDrawBounds.ulx;
        map_bounds->uly =
            ((bounds.uly * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) + GameManager_MapWindowDrawBounds.uly;
        map_bounds->lrx =
            (((bounds.lrx + 1) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) + GameManager_MapWindowDrawBounds.ulx;
        map_bounds->lry =
            (((bounds.lry + 1) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) + GameManager_MapWindowDrawBounds.uly;
    }
}

/* Item 340: the reason for the no-go cursor (whynot.hpp), next to the mouse once it has rested on a square for a
 * moment, so that a sweep over the map shows nothing. The label stays where it appeared until the mouse goes to another
 * square or the answer changes.
 */
static constexpr uint64_t GameManager_WhyNotDelay{400};
static constexpr int32_t GameManager_WhyNotOffset{14};
static constexpr int32_t GameManager_WhyNotMargin{4};
static std::string GameManager_WhyNotText;
static Point GameManager_WhyNotSquare{-1, -1};
static uint64_t GameManager_WhyNotSince{0};
/* the box in pixels of the map window */
static Rect GameManager_WhyNotBounds;
static bool GameManager_WhyNotShown{false};
/* Item 323: the same box tells the damage that known enemies can do to the selected unit where it stops. The answer is
 * worked out once the mouse has rested on the square, so that a sweep over the map searches no ways.
 */
static Point GameManager_DangerSquare{-1, -1};
static const UnitInfo* GameManager_DangerUnit{nullptr};
static uint64_t GameManager_DangerSince{0};
/* the square with a frame: the unit stops there on its way */
static Point GameManager_DangerStop{-1, -1};

static void GameManager_AddWhyNotBounds() {
    Rect bounds;

    bounds.ulx = ((GameManager_WhyNotBounds.ulx * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                 GameManager_MapWindowDrawBounds.ulx;
    bounds.uly = ((GameManager_WhyNotBounds.uly * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                 GameManager_MapWindowDrawBounds.uly;
    bounds.lrx = (((GameManager_WhyNotBounds.lrx + 1) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                 GameManager_MapWindowDrawBounds.ulx;
    bounds.lry = (((GameManager_WhyNotBounds.lry + 1) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                 GameManager_MapWindowDrawBounds.uly;

    GameManager_AddDrawBounds(&bounds);
}

static void GameManager_HideWhyNot() {
    if (GameManager_WhyNotShown) {
        GameManager_WhyNotShown = false;
        GameManager_AddWhyNotBounds();
    }

    GameManager_WhyNotText.clear();
    GameManager_WhyNotSquare = Point(-1, -1);
}

/* the go cursor offers a move of the selected unit, not a square to pick or a transport to enter */
static bool GameManager_IsMoveCursor(uint8_t cursor) {
    UnitInfo* const unit = GameManager_SelectedUnit.Get();

    return cursor == CURSOR_UNIT_GO && unit && unit->team == GameManager_PlayerTeam &&
           (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) && !unit->enter_mode &&
           !unit->area_mode && !unit->follow_pick && !FactoryRally_IsPicking(unit) && !SeriesCont_IsPicking(unit) &&
           unit->GetOrder() != ORDER_BUILD && unit->GetOrder() != ORDER_AWAIT_TAPE_POSITIONING &&
           unit->GetOrder() != ORDER_IDLE;
}

static std::string GameManager_GetDangerText(uint8_t cursor, Point square) {
    const UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!GameManager_IsMoveCursor(cursor) || GameManager_MouseButtons ||
        GameManager_GameState != GAME_STATE_8_IN_GAME || !GameManager_IsPlayerTurn() ||
        !ResourceManager_GetSettings()->GetNumericValue("stop_danger", 0)) {
        GameManager_DangerSquare = Point(-1, -1);

        return {};
    }

    if (square != GameManager_DangerSquare || unit != GameManager_DangerUnit) {
        GameManager_DangerSquare = square;
        GameManager_DangerUnit = unit;
        GameManager_DangerSince = timer_get();
    }

    if (timer_elapsed_time(GameManager_DangerSince) < GameManager_WhyNotDelay) {
        return {};
    }

    const StopDangerInfo info = StopDanger_Get(&*GameManager_SelectedUnit, square);

    if (info.damage > 0 && info.is_on_way) {
        GameManager_DangerStop = info.stop;
    }

    return StopDanger_GetText(unit, info);
}

static void GameManager_UpdateWhyNot(uint8_t cursor, Point square) {
    const bool is_no_go = cursor == CURSOR_UNIT_NO_GO;

    GameManager_DangerStop = Point(-1, -1);

    std::string text = GameManager_GetDangerText(cursor, square);

    if (is_no_go && GameManager_SelectedUnit != nullptr && !GameManager_MouseButtons &&
        GameManager_GameState == GAME_STATE_8_IN_GAME && GameManager_IsPlayerTurn() &&
        ResourceManager_GetSettings()->GetNumericValue("cursor_reasons", 1)) {
        const Point line_start = GameManager_PathChainEnds.empty()
                                     ? Point(GameManager_SelectedUnit->grid_x, GameManager_SelectedUnit->grid_y)
                                     : GameManager_PathChainEnds.back();

        text = WhyNot_GetText(WhyNot_Get(&*GameManager_SelectedUnit, GameManager_PlayerTeam, square, line_start));
    }

    if (text.empty()) {
        GameManager_HideWhyNot();

        return;
    }

    if (text != GameManager_WhyNotText || square != GameManager_WhyNotSquare) {
        GameManager_HideWhyNot();

        GameManager_WhyNotText = text;
        GameManager_WhyNotSquare = square;
        GameManager_WhyNotSince = timer_get();
    }

    /* the danger text comes when the mouse has rested already */
    if (!GameManager_WhyNotShown &&
        (!is_no_go || timer_elapsed_time(GameManager_WhyNotSince) >= GameManager_WhyNotDelay)) {
        const WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
        const int32_t window_width = window->window.lrx - window->window.ulx;
        const int32_t window_height = window->window.lry - window->window.uly;
        const int32_t mouse_x = GameManager_MouseX - window->window.ulx;
        const int32_t mouse_y = GameManager_MouseY - window->window.uly;

        Text_SetFont(GNW_TEXT_FONT_5);

        const int32_t width = Text_GetWidth(text.c_str()) + 2 * GameManager_WhyNotMargin;
        const int32_t height = Text_GetHeight() + 2;

        /* right below the cursor, on its other side at the right and lower edge of the map */
        int32_t ulx = mouse_x + GameManager_WhyNotOffset;
        int32_t uly = mouse_y + GameManager_WhyNotOffset;

        if (ulx + width >= window_width) {
            ulx = mouse_x - GameManager_WhyNotOffset - width;

            /* too long for either side: along the edge, it is above or below the cursor anyway */
            if (ulx < 0) {
                ulx = window_width - width - 1;
            }
        }

        if (uly + height >= window_height) {
            uly = mouse_y - GameManager_WhyNotOffset - height;
        }

        if (ulx >= 0 && uly >= 0) {
            rect_init(&GameManager_WhyNotBounds, ulx, uly, ulx + width, uly + height);

            GameManager_WhyNotShown = true;
            GameManager_AddWhyNotBounds();
        }
    }
}

static void GameManager_RenderWhyNot() {
    if (!GameManager_WhyNotShown) {
        return;
    }

    WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const Rect& bounds = GameManager_WhyNotBounds;

    buf_fill(&window->buffer[bounds.uly * window->width + bounds.ulx], bounds.lrx - bounds.ulx, bounds.lry - bounds.uly,
             window->width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window->buffer, window->width, GameManager_WhyNotText.c_str(), bounds.ulx + GameManager_WhyNotMargin,
                 bounds.uly, bounds.lrx - bounds.ulx - 2 * GameManager_WhyNotMargin, bounds.lry - bounds.uly,
                 GNW_TEXT_OUTLINE | COLOR_YELLOW, false, true);
}

static void GameManager_RenderSiteLabel() {
    if (GameManager_GameState != GAME_STATE_7_SITE_SELECT || GameManager_MousePosition.x >= ResourceManager_MapSize.x ||
        GameManager_MousePosition.y >= ResourceManager_MapSize.y ||
        !GameManager_IsPickableStartingPosition(GameManager_MousePosition.x, GameManager_MousePosition.y)) {
        return;
    }

    WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    Rect bounds;
    char text[100];

    GameManager_GetSiteLabelBounds(&bounds, nullptr);

    buf_fill(&window->buffer[bounds.uly * window->width + bounds.ulx], bounds.lrx - bounds.ulx, bounds.lry - bounds.uly,
             window->width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t lines = GameManager_IsSiteInfoOn() ? 1 + GameManager_SiteInfoLines : 1;
    const int32_t x = GameManager_MousePosition.x;
    const int32_t y = GameManager_MousePosition.y;

    for (int32_t line = 0; line < lines; ++line) {
        if (line == 0) {
            snprintf(text, sizeof(text), _(d899), x + 1, y + 1);

        } else if (line == 1) {
            snprintf(text, sizeof(text), _(de99), ResourceManager_MapSize.x, ResourceManager_MapSize.y);

        } else {
            snprintf(text, sizeof(text), _(de9a), x, ResourceManager_MapSize.x - (x + 2), y,
                     ResourceManager_MapSize.y - (y + 2));
        }

        Text_TextBox(window->buffer, window->width, text, bounds.ulx + 4,
                     bounds.uly + line * GameManager_SiteLabelHeight, bounds.lrx - bounds.ulx - 8,
                     GameManager_SiteLabelHeight, GNW_TEXT_OUTLINE | COLOR_YELLOW, false, true);
    }
}

void GameManager_GetScaledMessageBoxBounds(Rect* bounds) {
    WindowInfo* window_message_box;

    window_message_box = WindowManager_GetWindow(WINDOW_MESSAGE_BOX);

    bounds->ulx = GameManager_MapWindowDrawBounds.ulx;
    bounds->uly = ((Gfx_MapScalingFactor * 10) / GFX_SCALE_DENOMINATOR) + GameManager_MapWindowDrawBounds.uly;
    bounds->lrx = (((window_message_box->window.lrx - window_message_box->window.ulx + 1) * Gfx_MapScalingFactor) /
                   GFX_SCALE_DENOMINATOR) +
                  bounds->ulx;
    bounds->lry = (((window_message_box->window.lry - window_message_box->window.uly + 1) * Gfx_MapScalingFactor) /
                   GFX_SCALE_DENOMINATOR) +
                  bounds->uly;
}

/* Circles for many units at once while the key the player assigned to them is held or on (see hotkeys.hpp): the weapon
 * ranges against ground and against air targets and the scan ranges of the player's units and of the enemy units the
 * player can see. By default Shift shows the weapon ranges of the player's units, Ctrl those and Alt the scan ranges of
 * the enemy units.
 */
enum : uint8_t {
    GAMEMANAGER_HELD_CIRCLES_OWN_GROUND = 0x1,
    GAMEMANAGER_HELD_CIRCLES_OWN_AIR = 0x2,
    GAMEMANAGER_HELD_CIRCLES_OWN_SCAN = 0x4,
    GAMEMANAGER_HELD_CIRCLES_ENEMY_GROUND = 0x8,
    GAMEMANAGER_HELD_CIRCLES_ENEMY_AIR = 0x10,
    GAMEMANAGER_HELD_CIRCLES_ENEMY_SCAN = 0x20,
    /* not a circle: inverts whether the survey display is shown, Tab by default */
    GAMEMANAGER_HELD_SURVEY_TOGGLE = 0x40,
};

static uint8_t GameManager_HeldCircles;

static uint8_t GameManager_GetHeldCircles() {
    static const struct {
        int32_t action;
        uint8_t bit;
    } actions[] = {
        {HOTKEY_OWN_GROUND_RANGE, GAMEMANAGER_HELD_CIRCLES_OWN_GROUND},
        {HOTKEY_OWN_AIR_RANGE, GAMEMANAGER_HELD_CIRCLES_OWN_AIR},
        {HOTKEY_OWN_SCAN_RANGE, GAMEMANAGER_HELD_CIRCLES_OWN_SCAN},
        {HOTKEY_ENEMY_GROUND_RANGE, GAMEMANAGER_HELD_CIRCLES_ENEMY_GROUND},
        {HOTKEY_ENEMY_AIR_RANGE, GAMEMANAGER_HELD_CIRCLES_ENEMY_AIR},
        {HOTKEY_ENEMY_SCAN_RANGE, GAMEMANAGER_HELD_CIRCLES_ENEMY_SCAN},
        {HOTKEY_SURVEY_TOGGLE, GAMEMANAGER_HELD_SURVEY_TOGGLE},
    };

    uint8_t circles{0};

    for (const auto& entry : actions) {
        if (Hotkeys_IsActive(entry.action)) {
            circles |= entry.bit;
        }
    }

    return circles;
}

/* The Survey button shows that the survey toggle key is on: hash marks at both ends of its pictures, up and down. */
static void GameManager_UpdateSurveyButtonMarks() {
    Button* const button = GameManager_MenuItems[MENU_GUI_ITEM_SURVEY_BUTTON].button;

    if (button == nullptr) {
        return;
    }

    const bool is_toggle_on = (GameManager_HeldCircles & GAMEMANAGER_HELD_SURVEY_TOGGLE) != 0;

    for (int32_t i = 0; i < 2; ++i) {
        auto image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(
            static_cast<ResourceID>(GameManager_MenuItems[MENU_GUI_ITEM_SURVEY_BUTTON].gfx + i)));

        if (image == nullptr) {
            return;
        }

        const int32_t width = image->width;
        const int32_t height = image->height;
        std::vector<uint8_t> data(&image->transparent_color, &image->transparent_color + width * height);

        if (is_toggle_on) {
            /* "////" over the 8 columns of pixels at each end, away from the caption in the middle */
            constexpr int32_t mark_width{8};
            constexpr int32_t margin{2};

            for (int32_t y = margin; y < height - margin; ++y) {
                for (int32_t x = margin; x < width - margin; ++x) {
                    if ((x < margin + mark_width || x >= width - margin - mark_width) && (x + y) % 4 == 0) {
                        data[y * width + x] = COLOR_YELLOW;
                    }
                }
            }
        }

        if (i == 0) {
            button->CopyUp(data.data());

        } else {
            button->CopyDown(data.data());
        }
    }

    /* the caption is drawn into the pictures, as GameManager_MenuInitButtons does */
    if (GameManager_MenuItems[MENU_GUI_ITEM_SURVEY_BUTTON].label) {
        Text_SetFont(GNW_TEXT_FONT_2);

        button->SetCaption(GameManager_MenuItems[MENU_GUI_ITEM_SURVEY_BUTTON].label,
                           GameManager_MenuItemLabelOffsets[MENU_GUI_ITEM_SURVEY_BUTTON].x,
                           GameManager_MenuItemLabelOffsets[MENU_GUI_ITEM_SURVEY_BUTTON].y, FontColor(0xA2, 0xA7, 0xE6),
                           FontColor(0xA2, 0xA3, 0x24));

        Text_SetFont(GNW_TEXT_FONT_5);
    }

    /* registers the new pictures with the window system and draws them, the button keeps its state */
    if (button->IsEnabled()) {
        button->Disable();
        button->Enable();
        button->SetRestState(GameManager_DisplayButtonSurvey);
    }
}

/* Redraws the map when an assigned key is pressed or released, so that its circles appear or disappear. */
static void GameManager_UpdateHeldCircles() {
    const uint8_t circles = GameManager_GetHeldCircles();

    if (circles != GameManager_HeldCircles) {
        const bool toggle_changed = (circles ^ GameManager_HeldCircles) & GAMEMANAGER_HELD_SURVEY_TOGGLE;

        GameManager_HeldCircles = circles;

        if (toggle_changed) {
            GameManager_UpdateSurveyButtonMarks();
        }

        GameManager_UpdateDrawBounds();
    }
}

/* the palette index of an overlay color setting (see colorpalette.hpp) */
static int32_t GameManager_GetOverlayColor(OverlayColorIndex overlay) {
    return std::clamp<int32_t>(
        ResourceManager_GetSettings()->GetNumericValue(ColorPalette_Overlays[overlay].setting_key,
                                                       ColorPalette_Overlays[overlay].default_color),
        0, PALETTE_SIZE - 1);
}

/* the colors of the weapon range circles against ground and sea and against air units, and of the scan circle, of
 * your own units or of enemy units; read once per call, not per unit
 */
struct GameManager_RangeColors {
    int32_t ground;
    int32_t air;
    int32_t scan;
};

static GameManager_RangeColors GameManager_GetRangeColors(bool is_own) {
    return is_own ? GameManager_RangeColors{GameManager_GetOverlayColor(OVERLAY_COLOR_RANGE_OWN_GROUND),
                                            GameManager_GetOverlayColor(OVERLAY_COLOR_RANGE_OWN_AIR),
                                            GameManager_GetOverlayColor(OVERLAY_COLOR_RANGE_OWN_SCAN)}
                  : GameManager_RangeColors{GameManager_GetOverlayColor(OVERLAY_COLOR_RANGE_ENEMY_GROUND),
                                            GameManager_GetOverlayColor(OVERLAY_COLOR_RANGE_ENEMY_AIR),
                                            GameManager_GetOverlayColor(OVERLAY_COLOR_RANGE_ENEMY_SCAN)};
}

static void GameManager_RenderHeldCircles(WindowInfo* window, SmartList<UnitInfo>& units) {
    const GameManager_RangeColors own_colors = GameManager_GetRangeColors(true);
    const GameManager_RangeColors enemy_colors = GameManager_GetRangeColors(false);

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        UnitInfo* unit = it->Get();

        if (unit->hits == 0 || unit->GetOrder() == ORDER_IDLE || unit->GetOrder() == ORDER_EXPLODE ||
            (unit->flags & (EXPLODING | GROUND_COVER))) {
            continue;
        }

        const bool is_own = unit->team == GameManager_PlayerTeam;
        const GameManager_RangeColors& colors = is_own ? own_colors : enemy_colors;

        if (!is_own && !unit->IsVisibleToTeam(GameManager_PlayerTeam) && !GameManager_MaxSpy) {
            continue;
        }

        SmartPointer<UnitValues> unit_values(unit->GetBaseValues());
        const uint32_t target_types =
            unit_values->GetAttribute(ATTRIB_ATTACK) > 0 ? Access_GetValidAttackTargetTypes(unit->GetUnitType()) : 0;
        const bool show_ground = GameManager_HeldCircles &
                                 (is_own ? GAMEMANAGER_HELD_CIRCLES_OWN_GROUND : GAMEMANAGER_HELD_CIRCLES_ENEMY_GROUND);
        const bool show_air =
            GameManager_HeldCircles & (is_own ? GAMEMANAGER_HELD_CIRCLES_OWN_AIR : GAMEMANAGER_HELD_CIRCLES_ENEMY_AIR);
        const bool show_scan = GameManager_HeldCircles &
                               (is_own ? GAMEMANAGER_HELD_CIRCLES_OWN_SCAN : GAMEMANAGER_HELD_CIRCLES_ENEMY_SCAN);

        if (show_ground && (target_types & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | STATIONARY))) {
            GameManager_DrawCircle(unit, window, unit_values->GetAttribute(ATTRIB_RANGE), colors.ground);
        }

        /* drawn after the ground circle, a unit that hits both shows the color of the air one like its own range */
        if (show_air && (target_types & MOBILE_AIR_UNIT)) {
            GameManager_DrawCircle(unit, window, unit_values->GetAttribute(ATTRIB_RANGE), colors.air);
        }

        if (show_scan) {
            GameManager_DrawCircle(unit, window, unit_values->GetAttribute(ATTRIB_SCAN), colors.scan, true);
        }
    }
}

bool GameManager_HasRangeIndicators(UnitInfo* unit) {
    const UnitOrderStateType state = unit->GetOrderState();

    return (state == ORDER_STATE_EXECUTING_ORDER || state == ORDER_STATE_MOVE_GETTING_PATH ||
            state == ORDER_STATE_READY_TO_EXECUTE_ORDER || unit->GetOrder() == ORDER_BUILD) &&
           unit->IsVisibleToTeam(GameManager_PlayerTeam);
}

void GameManager_RenderScanRangeIndicators() {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    if (GameManager_HeldCircles & ~GAMEMANAGER_HELD_SURVEY_TOGGLE) {
        GameManager_RenderHeldCircles(window, UnitsManager_MobileLandSeaUnits);
        GameManager_RenderHeldCircles(window, UnitsManager_MobileAirUnits);
        GameManager_RenderHeldCircles(window, UnitsManager_StationaryUnits);
    }

    if (GameManager_SelectedUnit != nullptr) {
        if (GameManager_HasRangeIndicators(&*GameManager_SelectedUnit)) {
            SmartPointer<UnitValues> unit_values(GameManager_SelectedUnit->GetBaseValues());
            UnitInfo* unit = &*GameManager_SelectedUnit;
            /* the colors of the held circles of the same kind of unit */
            const GameManager_RangeColors colors = GameManager_GetRangeColors(unit->team == GameManager_PlayerTeam);
            if (GameManager_DisplayButtonRange) {
                int32_t color;
                if (Access_GetValidAttackTargetTypes(unit->GetUnitType()) & MOBILE_AIR_UNIT) {
                    color = colors.air;
                } else {
                    color = colors.ground;
                }
                GameManager_DrawCircle(unit, window, unit_values->GetAttribute(ATTRIB_RANGE), color);
            }
            if (GameManager_DisplayButtonScan) {
                GameManager_DrawCircle(unit, window, unit_values->GetAttribute(ATTRIB_SCAN), colors.scan, true);
            }
        }
        if (GameManager_DisplayButtonLock && (GameManager_DisplayButtonRange || GameManager_DisplayButtonScan) &&
            GameManager_LockedUnits.GetCount()) {
            SmartPointer<UnitValues> unit_values;
            /* locked units are enemy units: the colors of the enemy circles */
            const GameManager_RangeColors enemy_colors = GameManager_GetRangeColors(false);
            for (auto it = GameManager_LockedUnits.Begin(), it_end = GameManager_LockedUnits.End(); it != it_end;
                 ++it) {
                if ((*it).team != GameManager_PlayerTeam &&
                    ((*it).GetOrderState() == ORDER_STATE_EXECUTING_ORDER ||
                     (*it).GetOrderState() == ORDER_STATE_READY_TO_EXECUTE_ORDER)) {
                    if ((*it).IsVisibleToTeam(GameManager_PlayerTeam)) {
                        unit_values = (*it).GetBaseValues();
                        if (GameManager_DisplayButtonRange) {
                            int32_t color;
                            if (Access_GetValidAttackTargetTypes((*it).GetUnitType()) & MOBILE_AIR_UNIT) {
                                color = enemy_colors.air;
                            } else {
                                color = enemy_colors.ground;
                            }
                            GameManager_DrawCircle(it->Get(), window, unit_values->GetAttribute(ATTRIB_RANGE), color);
                        }
                        if (GameManager_DisplayButtonScan) {
                            GameManager_DrawCircle(it->Get(), window, unit_values->GetAttribute(ATTRIB_SCAN),
                                                   enemy_colors.scan, true);
                        }
                    }
                }
            }
        }
    }
}

/* The overlays of the selected unit (work area, follow line, rally line) are drawn into the map window buffer after
 * the map tiles. The tiles under the drawing of the previous frame have to be rendered again when the shape changes
 * or ends, else the old lines stay: every overlay remembers the map bounds (pixels of the map) it drew last and
 * GameManager_UpdateOverlayBounds makes the union of old and new bounds dirty before the tiles are rendered.
 */
struct GameManager_OverlayBounds {
    bool valid{false};
    Rect bounds{0, 0, 0, 0};
};

static GameManager_OverlayBounds GameManager_RangeBounds;
static GameManager_OverlayBounds GameManager_AutoAreaBounds;
static GameManager_OverlayBounds GameManager_SeriesBounds;
static GameManager_OverlayBounds GameManager_OtherBuildBounds;
static GameManager_OverlayBounds GameManager_PathChainBounds;
static GameManager_OverlayBounds GameManager_FogRangeBounds;
static GameManager_OverlayBounds GameManager_DangerStopBounds;

static void GameManager_UpdateOverlayBounds(GameManager_OverlayBounds* last, bool is_valid, const Rect& bounds) {
    if (!last->valid && !is_valid) {
        return;
    }

    /* unchanged: the overlay is drawn again over the same pixels, no tiles to render again */
    if (last->valid && is_valid && last->bounds.ulx == bounds.ulx && last->bounds.uly == bounds.uly &&
        last->bounds.lrx == bounds.lrx && last->bounds.lry == bounds.lry) {
        return;
    }

    Rect dirty = is_valid ? bounds : last->bounds;

    if (last->valid && is_valid) {
        dirty.ulx = std::min(dirty.ulx, last->bounds.ulx);
        dirty.uly = std::min(dirty.uly, last->bounds.uly);
        dirty.lrx = std::max(dirty.lrx, last->bounds.lrx);
        dirty.lry = std::max(dirty.lry, last->bounds.lry);

    } else if (last->valid) {
        dirty = last->bounds;
    }

    GameManager_AddDrawBounds(&dirty);

    last->valid = is_valid;
    last->bounds = bounds;
}

/* The square corners of the work area that is drawn, if any. The stored area is drawn only while the unit is in an
 * auto mode (it is what the auto work is restricted to) or while its corners are picked (item 159). */
static bool GameManager_GetAutoAreaSquares(int32_t* x0, int32_t* y0, int32_t* x1, int32_t* y1) {
    if (!ResourceManager_GetSettings()->GetNumericValue("auto_area_draw") || GameManager_SelectedUnit == nullptr) {
        return false;
    }

    UnitInfo* const unit = &*GameManager_SelectedUnit;

    if (unit->area_mode && AutoUnits_AreaCornerPicked()) {
        const Point corner = AutoUnits_GetAreaCorner();

        *x0 = std::min<int32_t>(corner.x, GameManager_MousePosition.x);
        *y0 = std::min<int32_t>(corner.y, GameManager_MousePosition.y);
        *x1 = std::max<int32_t>(corner.x, GameManager_MousePosition.x);
        *y1 = std::max<int32_t>(corner.y, GameManager_MousePosition.y);

    } else if (unit->area_set && AutoUnits_IsAuto(unit)) {
        *x0 = unit->area_x0;
        *y0 = unit->area_y0;
        *x1 = unit->area_x1;
        *y1 = unit->area_y1;

    } else {
        return false;
    }

    return *x0 >= 0 && *y0 >= 0 && *x1 < ResourceManager_MapSize.x && *y1 < ResourceManager_MapSize.y;
}

static bool GameManager_GetAutoAreaBounds(Rect* bounds) {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;

    if (!GameManager_GetAutoAreaSquares(&x0, &y0, &x1, &y1)) {
        return false;
    }

    rect_init(bounds, x0 * GFX_MAP_TILE_SIZE, y0 * GFX_MAP_TILE_SIZE, (x1 + 1) * GFX_MAP_TILE_SIZE + 1,
              (y1 + 1) * GFX_MAP_TILE_SIZE + 1);

    return true;
}

/* item 54: the work area of the selected auto unit; while its corners are being picked, the area from the stored
 * corner to the map square under the cursor is drawn instead. Drawn like the bounds of a multiple selection, the
 * switch "auto_area_draw" in the Displays dialog turns it off. */
void GameManager_RenderAutoAreaIndicator() {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;

    if (!GameManager_GetAutoAreaSquares(&x0, &y0, &x1, &y1)) {
        return;
    }

    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t color = GameManager_GetOverlayColor(OVERLAY_COLOR_AUTO_AREA);

    const int32_t map_ulx{((x0 * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx};
    const int32_t map_uly{((y0 * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly};
    const int32_t map_lrx{(((x1 + 1) * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor -
                          Gfx_MapWindowUlx};
    const int32_t map_lry{(((y1 + 1) * GFX_MAP_TILE_SIZE) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor -
                          Gfx_MapWindowUly};
    const int32_t map_ulx2{std::max(map_ulx, 0)};
    const int32_t map_uly2{std::max(map_uly, 0)};
    const int32_t map_lrx2{std::min(map_lrx, WindowManager_MapWidth - 1)};
    const int32_t map_lry2{std::min(map_lry, WindowManager_MapHeight - 1)};

    /* draw_line does not clip: a line is drawn only where the area overlaps the window in its direction (item 158) */
    const bool is_x_span{map_ulx2 <= map_lrx2};
    const bool is_y_span{map_uly2 <= map_lry2};

    if (is_x_span && map_uly >= 0 && map_uly < WindowManager_MapHeight) {
        draw_line(window->buffer, window->width, map_ulx2, map_uly, map_lrx2, map_uly, color);
    }
    if (is_x_span && map_lry >= 0 && map_lry < WindowManager_MapHeight) {
        draw_line(window->buffer, window->width, map_ulx2, map_lry, map_lrx2, map_lry, color);
    }
    if (is_y_span && map_ulx >= 0 && map_ulx < WindowManager_MapWidth) {
        draw_line(window->buffer, window->width, map_ulx, map_uly2, map_ulx, map_lry2, color);
    }
    if (is_y_span && map_lrx >= 0 && map_lrx < WindowManager_MapWidth) {
        draw_line(window->buffer, window->width, map_lrx, map_uly2, map_lrx, map_lry2, color);
    }
}

/* A thin line between two points of the map (in the pixel coordinates of the units) in a palette color, cut to the map
 * window, draw_line does not clip. The pixels it covers are drawn again with the next map render.
 */
static void GameManager_RenderMapLine(int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, uint8_t color) {
    const auto to_window_x = [](int32_t x) {
        return static_cast<double>(((x * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx);
    };
    const auto to_window_y = [](int32_t y) {
        return static_cast<double>(((y * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly);
    };

    const double x0 = to_window_x(from_x);
    const double y0 = to_window_y(from_y);
    const double x1 = to_window_x(to_x);
    const double y1 = to_window_y(to_y);

    /* Liang-Barsky clipping to the pixels of the map window */
    const double dx = x1 - x0;
    const double dy = y1 - y0;
    const double p[4] = {-dx, dx, -dy, dy};
    const double q[4] = {x0, (WindowManager_MapWidth - 1) - x0, y0, (WindowManager_MapHeight - 1) - y0};
    double t0 = 0.0;
    double t1 = 1.0;

    for (int32_t i = 0; i < 4; ++i) {
        if (p[i] == 0.0) {
            if (q[i] < 0.0) {
                return;
            }

        } else {
            const double t = q[i] / p[i];

            if (p[i] < 0.0) {
                t0 = std::max(t0, t);

            } else {
                t1 = std::min(t1, t);
            }
        }
    }

    if (t0 > t1) {
        return;
    }

    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    const int32_t line_x0 = static_cast<int32_t>(std::lround(x0 + t0 * dx));
    const int32_t line_y0 = static_cast<int32_t>(std::lround(y0 + t0 * dy));
    const int32_t line_x1 = static_cast<int32_t>(std::lround(x0 + t1 * dx));
    const int32_t line_y1 = static_cast<int32_t>(std::lround(y0 + t1 * dy));

    if (line_x0 < 0 || line_y0 < 0 || line_x1 < 0 || line_y1 < 0 || line_x0 >= WindowManager_MapWidth ||
        line_x1 >= WindowManager_MapWidth || line_y0 >= WindowManager_MapHeight || line_y1 >= WindowManager_MapHeight) {
        return;
    }

    draw_line(window->buffer, window->width, line_x0, line_y0, line_x1, line_y1, color);
}

/* the map bounds of a line between two points, for the dirty zones */
static void GameManager_AddLineBounds(Rect* bounds, bool* is_valid, int32_t from_x, int32_t from_y, int32_t to_x,
                                      int32_t to_y) {
    Rect line;

    rect_init(&line, std::min<int32_t>(from_x, to_x), std::min<int32_t>(from_y, to_y),
              std::max<int32_t>(from_x, to_x) + 1, std::max<int32_t>(from_y, to_y) + 1);

    if (*is_valid) {
        bounds->ulx = std::min(bounds->ulx, line.ulx);
        bounds->uly = std::min(bounds->uly, line.uly);
        bounds->lrx = std::max(bounds->lrx, line.lrx);
        bounds->lry = std::max(bounds->lry, line.lry);

    } else {
        *bounds = line;
        *is_valid = true;
    }
}

/* the sites of the series a constructor is choosing are drawn, none otherwise */
static bool GameManager_IsSeriesPreviewShown() {
    return GameManager_SelectedUnit != nullptr &&
           (!GameManager_SeriesSites.empty() || !GameManager_SeriesChainSites.empty()) &&
           GameManager_SelectedUnit->GetOrderState() == ORDER_STATE_SELECT_SITE &&
           GameManager_IsSeriesBuild(GameManager_SelectedUnit.Get());
}

/* Item 205: the lines of a chain of Path builds that are drawn: the lines picked so far while the player picks, and the
 * lines still to come of the selected engineer.
 */
static std::vector<std::pair<Point, Point>> GameManager_GetPathChainLines() {
    std::vector<std::pair<Point, Point>> lines;

    if (GameManager_SelectedUnit == nullptr || GameManager_SelectedUnit->GetUnitType() != ENGINEER ||
        GameManager_SelectedUnit->team != GameManager_PlayerTeam) {
        return lines;
    }

    UnitInfo* const unit = GameManager_SelectedUnit.Get();
    /* the line the mouse is drawing now (the tape is at its end): its squares are framed as well */
    const bool is_picking = GameManager_TempTape != nullptr && unit->GetOrderState() == ORDER_STATE_SELECT_SITE &&
                            !GameManager_IsSquareBuild(unit);

    if (!GameManager_PathChainEnds.empty() || is_picking) {
        Point from(unit->grid_x, unit->grid_y);

        for (size_t i = 0; i < GameManager_PathChainEnds.size(); ++i) {
            const Point start = i == 0 ? from : PathChain_GetLineStart(from, GameManager_PathChainEnds[i]);

            lines.emplace_back(start, GameManager_PathChainEnds[i]);
            from = GameManager_PathChainEnds[i];
        }

        if (is_picking) {
            const Point end(GameManager_TempTape->grid_x, GameManager_TempTape->grid_y);

            if ((end.x == from.x || end.y == from.y) && end != from) {
                lines.emplace_back(GameManager_PathChainEnds.empty() ? from : PathChain_GetLineStart(from, end), end);

            } else if (GameManager_PathChainEnds.empty() && end == from) {
                lines.emplace_back(from, from);
            }
        }

    } else {
        lines = PathChain_GetRemainingLines(unit);
    }

    return lines;
}

/* a frame round each square of the lines of a chain */
static void GameManager_RenderPathChain() {
    const std::vector<std::pair<Point, Point>> lines = GameManager_GetPathChainLines();

    if (lines.empty()) {
        return;
    }

    const UnitInfo* const unit = GameManager_SelectedUnit.Get();
    const uint8_t color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_BUILD_LINES));

    /* an engineer between jobs has no build list */
    const ResourceID unit_type = unit->GetBuildList().GetCount() > 0 ? unit->GetConstructedUnitType() : INVALID_ID;
    const bool auto_rb = AutoRoadBridge_IsActive(unit);

    for (const auto& [start, end] : lines) {
        /* a line that is not along x or y would never come to its end */
        if (start.x != end.x && start.y != end.y) {
            continue;
        }

        const int32_t dx = (end.x > start.x) - (end.x < start.x);
        const int32_t dy = (end.y > start.y) - (end.y < start.y);
        Point square = start;

        while (true) {
            /* item 244: a square that has the item already is passed over, it gets no frame */
            if (TerrainSkip_IsSkippable(unit->team, unit_type, auto_rb, square.x, square.y)) {
                if (square == end) {
                    break;
                }

                square.x += dx;
                square.y += dy;

                continue;
            }

            const int32_t ulx = square.x * GFX_MAP_TILE_SIZE + 2;
            const int32_t uly = square.y * GFX_MAP_TILE_SIZE + 2;
            const int32_t lrx = (square.x + 1) * GFX_MAP_TILE_SIZE - 2;
            const int32_t lry = (square.y + 1) * GFX_MAP_TILE_SIZE - 2;

            GameManager_RenderMapLine(ulx, uly, lrx, uly, color);
            GameManager_RenderMapLine(lrx, uly, lrx, lry, color);
            GameManager_RenderMapLine(lrx, lry, ulx, lry, color);
            GameManager_RenderMapLine(ulx, lry, ulx, uly, color);

            if (square == end) {
                break;
            }

            square.x += dx;
            square.y += dy;
        }
    }
}

/* item 241: the lines picked for a builder's series (two frames) and the line the mouse is on (one frame) */
static void GameManager_RenderSeriesCont() {
    const uint8_t color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_BUILD_LINES));

    for (const SeriesContFrame& frame : SeriesCont_GetFrames()) {
        for (int32_t inset = 2; inset <= (frame.is_picked ? 3 : 2); ++inset) {
            const int32_t ulx = frame.x * GFX_MAP_TILE_SIZE + inset;
            const int32_t uly = frame.y * GFX_MAP_TILE_SIZE + inset;
            const int32_t lrx = (frame.x + frame.size) * GFX_MAP_TILE_SIZE - inset;
            const int32_t lry = (frame.y + frame.size) * GFX_MAP_TILE_SIZE - inset;

            GameManager_RenderMapLine(ulx, uly, lrx, uly, color);
            GameManager_RenderMapLine(lrx, uly, lrx, lry, color);
            GameManager_RenderMapLine(lrx, lry, ulx, lry, color);
            GameManager_RenderMapLine(ulx, lry, ulx, uly, color);
        }
    }
}

/* item 150: a frame round every site of the series that the mouse picks, in the color of the lines, or in red (the
 * color of the no-go cursor) when the series cannot be built: a site is blocked or the mouse is beside the line
 */
void GameManager_RenderSeriesPreview() {
    if (!GameManager_IsSeriesPreviewShown()) {
        return;
    }

    const uint8_t line_color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_BUILD_LINES));
    const uint8_t color = GameManager_SeriesSitesFree ? line_color : COLOR_RED;

    /* item 205b: the lines of a chain picked so far have the color of the lines */
    for (const auto& site : GameManager_SeriesChainSites) {
        for (int32_t inset = 1; inset <= 2; ++inset) {
            const int32_t ulx = site.x * GFX_MAP_TILE_SIZE + inset;
            const int32_t uly = site.y * GFX_MAP_TILE_SIZE + inset;
            const int32_t lrx = (site.x + 2) * GFX_MAP_TILE_SIZE - inset;
            const int32_t lry = (site.y + 2) * GFX_MAP_TILE_SIZE - inset;

            GameManager_RenderMapLine(ulx, uly, lrx, uly, line_color);
            GameManager_RenderMapLine(lrx, uly, lrx, lry, line_color);
            GameManager_RenderMapLine(lrx, lry, ulx, lry, line_color);
            GameManager_RenderMapLine(ulx, lry, ulx, uly, line_color);
        }
    }

    for (const auto& site : GameManager_SeriesSites) {
        for (int32_t inset = 1; inset <= 2; ++inset) {
            const int32_t ulx = site.x * GFX_MAP_TILE_SIZE + inset;
            const int32_t uly = site.y * GFX_MAP_TILE_SIZE + inset;
            const int32_t lrx = (site.x + 2) * GFX_MAP_TILE_SIZE - inset;
            const int32_t lry = (site.y + 2) * GFX_MAP_TILE_SIZE - inset;

            GameManager_RenderMapLine(ulx, uly, lrx, uly, color);
            GameManager_RenderMapLine(lrx, uly, lrx, lry, color);
            GameManager_RenderMapLine(lrx, lry, ulx, lry, color);
            GameManager_RenderMapLine(ulx, lry, ulx, uly, color);
        }
    }
}

/* A square of 1x1 or 2x2 map squares that another builder of the player has still to build (item 142). */
struct GameManager_OtherBuildSite {
    int32_t x;
    int32_t y;
    int32_t size;
    uint8_t color;

    [[nodiscard]] bool operator==(const GameManager_OtherBuildSite& other) const = default;
};

static std::vector<GameManager_OtherBuildSite> GameManager_OtherBuildSites;

/* item 142: while the player draws a line or a square for an engineer, or the sites of a series for a constructor, the
 * squares and the sites that the other builders of the player still have to build are drawn too
 */
static bool GameManager_IsOtherBuildLinesShown() {
    return GameManager_SelectedUnit != nullptr && GameManager_TempTape != nullptr &&
           GameManager_SelectedUnit->team == GameManager_PlayerTeam &&
           GameManager_SelectedUnit->GetOrderState() == ORDER_STATE_SELECT_SITE &&
           (GameManager_SelectedUnit->GetUnitType() == ENGINEER ||
            GameManager_IsSeriesBuild(GameManager_SelectedUnit.Get())) &&
           ResourceManager_GetSettings()->GetNumericValue("show_other_build_lines") != 0;
}

/* The squares of the path of an engineer that builds along a line or round a square: its own square (it builds there
 * first) and the squares that its path still crosses.
 */
static void GameManager_GetPathBuildSquares(const UnitInfo* unit, uint8_t color,
                                            std::vector<GameManager_OtherBuildSite>* sites) {
    std::vector<Point> squares;

    if (dynamic_cast<const GroundPath*>(unit->path.Get()) == nullptr) {
        return;
    }

    unit->path->GetCells(const_cast<UnitInfo*>(unit), squares);

    for (const Point& square : squares) {
        sites->push_back({square.x, square.y, 1, color});
    }
}

/* the squares of the lines an engineer builds after the one under way, without those that have the item already */
static void GameManager_GetChainBuildSquares(const UnitInfo* unit, uint8_t color,
                                             std::vector<GameManager_OtherBuildSite>* sites) {
    /* an engineer between jobs has no build list */
    const ResourceID unit_type = unit->GetBuildList().GetCount() > 0 ? unit->GetConstructedUnitType() : INVALID_ID;
    const bool auto_rb = AutoRoadBridge_IsActive(unit);

    for (const auto& [start, end] : PathChain_GetRemainingLines(unit)) {
        if (start.x != end.x && start.y != end.y) {
            continue;
        }

        const int32_t dx = (end.x > start.x) - (end.x < start.x);
        const int32_t dy = (end.y > start.y) - (end.y < start.y);
        const int32_t length = std::max(std::abs(end.x - start.x), std::abs(end.y - start.y));

        for (int32_t i = 0; i <= length; ++i) {
            const Point square(start.x + i * dx, start.y + i * dy);

            if (!TerrainSkip_IsSkippable(unit->team, unit_type, auto_rb, square.x, square.y)) {
                sites->push_back({square.x, square.y, 1, color});
            }
        }
    }
}

/* the sites \p unit still has to build: the squares of its Path or Square line, the sites of a constructor's series and
 * the buildings of a building set
 */
static void GameManager_GetRemainingBuildSites(const UnitInfo* unit, uint8_t color, bool with_sets,
                                               std::vector<GameManager_OtherBuildSite>* sites) {
    if (unit->GetOrder() == ORDER_BUILD && unit->path != nullptr) {
        GameManager_GetPathBuildSquares(unit, color, sites);
    }

    if (unit->GetUnitType() == CONSTRCT) {
        for (const auto& site : ConstructorSeries_GetRemainingSites(unit)) {
            sites->push_back({site.x, site.y, 2, color});
        }
    }

    if (with_sets) {
        for (const auto& site : BuildingSets_GetRemainingSites(unit)) {
            sites->push_back({site.x, site.y, site.size, color});
        }
    }
}

static bool GameManager_IsBuilder(const UnitInfo* unit) {
    return unit->GetUnitType() == ENGINEER || unit->GetUnitType() == CONSTRCT;
}

/* item 245: the selected builder's own sites are drawn while it is not choosing sites, those of the others while the
 * player chooses sites (item 142, yellow) or while Paths is on
 */
static void GameManager_UpdateOtherBuildSites() {
    const uint8_t color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_BUILD_LINES));
    const UnitInfo* const selected = GameManager_SelectedUnit.Get();
    const bool is_picking = GameManager_IsOtherBuildLinesShown();

    GameManager_OtherBuildSites.clear();

    if (selected != nullptr && selected->team == GameManager_PlayerTeam && selected->hits > 0 &&
        GameManager_IsBuilder(selected) && selected->GetOrderState() != ORDER_STATE_SELECT_SITE) {
        GameManager_GetRemainingBuildSites(selected, color, true, &GameManager_OtherBuildSites);
    }

    if (!is_picking && !GameManager_DisplayButtonPaths) {
        return;
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), end = UnitsManager_MobileLandSeaUnits.End(); it != end;
         ++it) {
        const UnitInfo* const unit = it->Get();
        const uint8_t site_color = is_picking ? static_cast<uint8_t>(COLOR_YELLOW) : color;

        if (unit == selected || unit->team != GameManager_PlayerTeam || unit->hits <= 0) {
            continue;
        }

        GameManager_GetRemainingBuildSites(unit, site_color, GameManager_DisplayButtonPaths,
                                           &GameManager_OtherBuildSites);

        if (GameManager_DisplayButtonPaths && unit->GetUnitType() == ENGINEER) {
            GameManager_GetChainBuildSquares(unit, site_color, &GameManager_OtherBuildSites);
        }
    }
}

/* A frame of dashes inside the squares, the dashed yellow of the tape without its black, so that it reads as a dimmer
 * variant of the frame the player is drawing. The coordinates are map pixels.
 */
static void GameManager_RenderDashedFrame(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, uint8_t color) {
    constexpr int32_t dash = GFX_MAP_TILE_SIZE / 4;

    for (int32_t offset = 0; offset < lrx - ulx; offset += 2 * dash) {
        const int32_t end_x = std::min(ulx + offset + dash, lrx);

        GameManager_RenderMapLine(ulx + offset, uly, end_x, uly, color);
        GameManager_RenderMapLine(ulx + offset, lry, end_x, lry, color);
    }

    for (int32_t offset = 0; offset < lry - uly; offset += 2 * dash) {
        const int32_t end_y = std::min(uly + offset + dash, lry);

        GameManager_RenderMapLine(ulx, uly + offset, ulx, end_y, color);
        GameManager_RenderMapLine(lrx, uly + offset, lrx, end_y, color);
    }
}

void GameManager_RenderOtherBuildLines() {
    for (const auto& site : GameManager_OtherBuildSites) {
        constexpr int32_t inset = 3;

        GameManager_RenderDashedFrame(site.x * GFX_MAP_TILE_SIZE + inset, site.y * GFX_MAP_TILE_SIZE + inset,
                                      (site.x + site.size) * GFX_MAP_TILE_SIZE - inset,
                                      (site.y + site.size) * GFX_MAP_TILE_SIZE - inset,
                                      site.color);
    }
}

/* The paths of the units, the lines of followers, the rally points, the waypoints, and the numbers at the ends of the
 * lines of the builders: of the selected unit always, of all units of the player while Paths is on (Paths button and
 * key). They are collected as simple marks before the map tiles are rendered, so that only the marks that change make
 * their part of the map dirty.
 */
enum GameManager_PathItemKind : int32_t {
    PATH_ITEM_LINE,
    PATH_ITEM_DASHED_LINE,
    /* a triangle of the original path display at x0, y0; value is its direction */
    PATH_ITEM_TRIANGLE,
    /* the shots left at x0, y0; value is how many */
    PATH_ITEM_SHOTS,
    /* a number in the upper right corner of the site x0, y0 to x1, y1 */
    PATH_ITEM_NUMBER
};

struct GameManager_PathItem {
    GameManager_PathItemKind kind;
    /* map pixels */
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    uint8_t color;
    int32_t value;

    [[nodiscard]] auto operator<=>(const GameManager_PathItem& other) const = default;
};

static std::vector<GameManager_PathItem> GameManager_PathItems;

static int32_t GameManager_GetSquareCenter(int32_t grid) { return grid * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2; }

/* \p size in map pixels, but at least \p pixels on the screen at the zoom level of the map */
static int32_t GameManager_GetMarkSize(int32_t size, int32_t pixels) {
    return std::max<int32_t>(size, (pixels * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR);
}

static void GameManager_AddPathLine(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color,
                                    GameManager_PathItemKind kind = PATH_ITEM_LINE) {
    GameManager_PathItems.push_back({kind, x0, y0, x1, y1, color, 0});
}

static void GameManager_AddPathSquare(int32_t x, int32_t y, int32_t half, uint8_t color) {
    GameManager_AddPathLine(x - half, y - half, x + half, y - half, color);
    GameManager_AddPathLine(x + half, y - half, x + half, y + half, color);
    GameManager_AddPathLine(x + half, y + half, x - half, y + half, color);
    GameManager_AddPathLine(x - half, y + half, x - half, y - half, color);
}

/* The way of a unit in the style of the setting "path_style": blue, with a green triangle where the movement of a
 * turn ends (not on the straight line, which does not go through these places).
 */
static void GameManager_AddUnitPath(UnitInfo* unit, bool is_selected) {
    /* the way of a builder that is not selected is where it builds, which is drawn already */
    if (unit->path == nullptr || (unit->GetOrder() == ORDER_BUILD && !is_selected) ||
        !(GameManager_HasRangeIndicators(unit) ||
          (GameManager_DisplayButtonPaths && unit->GetOrderState() == ORDER_STATE_IN_PROGRESS))) {
        return;
    }

    const int32_t style = ResourceManager_GetSettings()->GetNumericValue("path_style");
    std::vector<PathMark> marks;

    unit->path->GetMarks(unit, marks);

    if (is_selected && style != PATH_STYLE_STRAIGHT) {
        for (const PathMark& mark : marks) {
            if (mark.shots > 0 && GameManager_DisplayButtonStatus) {
                GameManager_PathItems.push_back({PATH_ITEM_SHOTS, mark.x, mark.y, mark.x, mark.y, 0, mark.shots});
            }
        }
    }

    if (style != PATH_STYLE_STRAIGHT && style != PATH_STYLE_LINES) {
        for (const PathMark& mark : marks) {
            GameManager_PathItems.push_back({PATH_ITEM_TRIANGLE, mark.x, mark.y, mark.x, mark.y,
                                             static_cast<uint8_t>(mark.is_turn_end ? COLOR_GREEN : COLOR_BLUE),
                                             mark.angle});
        }

        return;
    }

    std::vector<Point> cells;

    unit->path->GetCells(unit, cells);

    const PathPixel start{GameManager_GetSquareCenter(unit->grid_x), GameManager_GetSquareCenter(unit->grid_y)};
    const PathPixel end = cells.empty() ? start
                                        : PathPixel{GameManager_GetSquareCenter(cells.back().x),
                                                    GameManager_GetSquareCenter(cells.back().y)};
    const int32_t arrow_size = GameManager_GetMarkSize(GFX_MAP_TILE_SIZE / 3, 7);

    for (const PathLeg& leg : PathLines_GetLegs(marks, start, end, style)) {
        GameManager_AddPathLine(leg.from_x, leg.from_y, leg.to_x, leg.to_y, COLOR_BLUE);

        if (leg.has_arrow) {
            const PathArrow arrow = PathLines_GetArrow(leg, arrow_size);

            GameManager_AddPathLine(arrow.left.x, arrow.left.y, leg.to_x, leg.to_y, COLOR_BLUE);
            GameManager_AddPathLine(arrow.right.x, arrow.right.y, leg.to_x, leg.to_y, COLOR_BLUE);
        }
    }

    /* the unit stands on the first place, the arrow is on the last one */
    for (size_t i = 1; style == PATH_STYLE_LINES && i + 1 < marks.size(); ++i) {
        if (marks[i].is_turn_end) {
            GameManager_PathItems.push_back(
                {PATH_ITEM_TRIANGLE, marks[i].x, marks[i].y, marks[i].x, marks[i].y, COLOR_GREEN, marks[i].angle});
        }
    }
}

/* item 42: a thin line from a follower to the unit it follows, switched off with "follow_line" */
static void GameManager_AddFollowLine(const UnitInfo* unit) {
    if (unit->follow_target_id == Follow_NoTarget || !Follow_IsLineOn()) {
        return;
    }

    if (const UnitInfo* const target = Follow_GetTarget(unit)) {
        GameManager_AddPathLine(unit->x, unit->y, target->x, target->y,
                                static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_FOLLOW_LINE)),
                                PATH_ITEM_DASHED_LINE);
    }
}

/* item 118: a thin line from a factory to its rally point, with a flag in a small square on the point; switched off
 * with "rally_line", the color is "color_rally_point"
 */
static void GameManager_AddRallyLine(const UnitInfo* unit) {
    if (unit->team != GameManager_PlayerTeam || !FactoryRally_IsLineOn()) {
        return;
    }

    const auto rally = FactoryRally_GetPoint(unit);

    if (!rally) {
        return;
    }

    const int32_t x = GameManager_GetSquareCenter(rally->x);
    const int32_t y = GameManager_GetSquareCenter(rally->y);
    const uint8_t color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_RALLY_POINT));
    const int32_t half = GameManager_GetMarkSize(GFX_MAP_TILE_SIZE / 4, 4);

    GameManager_AddPathLine(unit->x, unit->y, x, y, color);
    GameManager_AddPathSquare(x, y, half, color);

    /* the flag, where the square has room for it */
    if ((half * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor >= 5) {
        const int32_t pole = x - half / 3;
        const int32_t top = y - (half * 2) / 3;

        GameManager_AddPathLine(pole, top, pole, y + (half * 2) / 3, color);
        GameManager_AddPathLine(pole, top, x + half / 2, y - half / 3, color);
        GameManager_AddPathLine(x + half / 2, y - half / 3, pole, y, color);
    }
}

/* item 176: the chain of movement waypoints with a small square on each */
static void GameManager_AddWaypoints(const UnitInfo* unit) {
    if (unit->team != GameManager_PlayerTeam) {
        return;
    }

    const auto waypoints = Waypoints_Get(unit);
    const uint8_t color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_FOLLOW_LINE));
    const int32_t half = GameManager_GetMarkSize(GFX_MAP_TILE_SIZE / 5, 3);
    int32_t last_x = unit->x;
    int32_t last_y = unit->y;

    if (unit->GetOrder() == ORDER_MOVE) {
        last_x = GameManager_GetSquareCenter(unit->move_to_grid_x);
        last_y = GameManager_GetSquareCenter(unit->move_to_grid_y);
    }

    for (const Point& waypoint : waypoints) {
        const int32_t x = GameManager_GetSquareCenter(waypoint.x);
        const int32_t y = GameManager_GetSquareCenter(waypoint.y);

        GameManager_AddPathLine(last_x, last_y, x, y, color);
        GameManager_AddPathSquare(x, y, half, color);

        last_x = x;
        last_y = y;
    }
}

/* the work area of an auto unit that is not selected, see GameManager_RenderAutoAreaIndicator() for the selected one */
static void GameManager_AddWorkArea(const UnitInfo* unit) {
    if (!unit->area_set || !AutoUnits_IsAuto(unit) ||
        !ResourceManager_GetSettings()->GetNumericValue("auto_area_draw")) {
        return;
    }

    const uint8_t color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_AUTO_AREA));
    const int32_t left = unit->area_x0 * GFX_MAP_TILE_SIZE;
    const int32_t top = unit->area_y0 * GFX_MAP_TILE_SIZE;
    const int32_t right = (unit->area_x1 + 1) * GFX_MAP_TILE_SIZE;
    const int32_t bottom = (unit->area_y1 + 1) * GFX_MAP_TILE_SIZE;

    GameManager_AddPathLine(left, top, right, top, color);
    GameManager_AddPathLine(right, top, right, bottom, color);
    GameManager_AddPathLine(right, bottom, left, bottom, color);
    GameManager_AddPathLine(left, bottom, left, top, color);
}

/* The numbers 1, 2, 3 at the ends of the lines of a builder, in the order they are built, in the color of the lines
 * (setting "build_line_numbers"). While the player picks lines every line has its number, else a single line has none.
 */
static void GameManager_AddLineNumbers(UnitInfo* unit, bool is_selected) {
    if (unit->team != GameManager_PlayerTeam || !GameManager_IsBuilder(unit) ||
        !ResourceManager_GetSettings()->GetNumericValue("build_line_numbers")) {
        return;
    }

    struct LineEnd {
        Point site;
        uint8_t color;
    };

    const uint8_t color = static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_BUILD_LINES));
    const int32_t size = unit->GetUnitType() == ENGINEER ? 1 : 2;
    std::vector<LineEnd> ends;
    bool is_picking = is_selected && unit->GetOrderState() == ORDER_STATE_SELECT_SITE;

    const auto add_sites = [&ends](const std::vector<SeriesSite>& sites, uint8_t sites_color) {
        std::vector<Point> points;

        for (const SeriesSite& site : sites) {
            points.emplace_back(site.x, site.y);
        }

        for (const Point& end : PathLines_GetLineEnds(points)) {
            ends.push_back({end, sites_color});
        }
    };

    if (unit->GetUnitType() == ENGINEER) {
        if (is_selected && is_picking) {
            for (const auto& line : GameManager_GetPathChainLines()) {
                ends.push_back({line.second, color});
            }

        } else {
            if (unit->GetOrder() == ORDER_BUILD && dynamic_cast<const GroundPath*>(unit->path.Get()) != nullptr) {
                std::vector<Point> squares;

                unit->path->GetCells(unit, squares);
                ends.push_back({squares.back(), color});
            }

            for (const auto& line : PathChain_GetRemainingLines(unit)) {
                ends.push_back({line.second, color});
            }
        }

    } else if (is_picking) {
        if (GameManager_IsSeriesPreviewShown()) {
            size_t position = 0;

            for (const size_t count : GameManager_SeriesChainCounts) {
                position += count;

                if (position > 0 && position <= GameManager_SeriesChainSites.size()) {
                    const SeriesSite& site = GameManager_SeriesChainSites[position - 1];

                    ends.push_back({Point(site.x, site.y), color});
                }
            }

            add_sites(GameManager_SeriesSites, GameManager_SeriesSitesFree ? color : static_cast<uint8_t>(COLOR_RED));
        }

    } else {
        add_sites(ConstructorSeries_GetRemainingSites(unit), color);
    }

    /* item 241: the lines picked with Cont go on after them */
    if (is_selected) {
        const std::vector<SeriesContFrame> frames = SeriesCont_GetFrames();

        for (size_t i = 0; i < frames.size(); ++i) {
            if (i + 1 == frames.size() || frames[i].line != frames[i + 1].line) {
                ends.push_back({Point(frames[i].x, frames[i].y), color});
            }
        }

        is_picking = is_picking || !frames.empty();
    }

    if (!is_picking && ends.size() < 2) {
        return;
    }

    for (size_t i = 0; i < ends.size(); ++i) {
        const int32_t left = ends[i].site.x * GFX_MAP_TILE_SIZE;
        const int32_t top = ends[i].site.y * GFX_MAP_TILE_SIZE;

        GameManager_PathItems.push_back({PATH_ITEM_NUMBER, left, top, left + size * GFX_MAP_TILE_SIZE,
                                         top + size * GFX_MAP_TILE_SIZE, ends[i].color, static_cast<int32_t>(i + 1)});
    }
}

/* the bounds of a mark on the map */
static Rect GameManager_GetPathItemBounds(const GameManager_PathItem& item) {
    const int32_t border = item.kind == PATH_ITEM_TRIANGLE || item.kind == PATH_ITEM_SHOTS
                               ? GFX_MAP_TILE_SIZE / 2
                               : GameManager_GetMarkSize(1, 2);
    Rect bounds;

    rect_init(&bounds, std::min(item.x0, item.x1) - border, std::min(item.y0, item.y1) - border,
              std::max(item.x0, item.x1) + border, std::max(item.y0, item.y1) + border);

    return bounds;
}

/* The marks that are drawn with this frame. Those of the units that are not selected are looked up ten times a second:
 * the way of a unit asks for the cost of every square of it.
 */
static void GameManager_UpdatePathLines() {
    static std::vector<GameManager_PathItem> last_items;
    static std::vector<GameManager_PathItem> unit_items;
    static uint64_t unit_items_time = 0;
    static uint16_t unit_items_team = PLAYER_TEAM_MAX;
    static const UnitInfo* unit_items_selected = nullptr;
    UnitInfo* const selected = GameManager_SelectedUnit.Get();

    if (!GameManager_DisplayButtonPaths) {
        unit_items.clear();
        unit_items_team = PLAYER_TEAM_MAX;

    } else if (const uint64_t now = SDL_GetTicks(); unit_items_team != GameManager_PlayerTeam ||
                                                    unit_items_selected != selected || now - unit_items_time >= 100) {
        GameManager_PathItems.clear();

        for (auto* const units :
             {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
            for (auto it = units->Begin(), end = units->End(); it != end; ++it) {
                UnitInfo* const unit = it->Get();

                if (unit == selected || unit->team != GameManager_PlayerTeam || unit->hits <= 0) {
                    continue;
                }

                if (unit->flags & STATIONARY) {
                    GameManager_AddRallyLine(unit);

                } else if (unit->GetOrder() != ORDER_IDLE) {
                    GameManager_AddUnitPath(unit, false);
                    GameManager_AddFollowLine(unit);
                    GameManager_AddWaypoints(unit);
                    GameManager_AddWorkArea(unit);
                    GameManager_AddLineNumbers(unit, false);
                }
            }
        }

        unit_items = GameManager_PathItems;
        unit_items_time = now;
        unit_items_team = GameManager_PlayerTeam;
        unit_items_selected = selected;
    }

    GameManager_PathItems = unit_items;

    if (selected != nullptr) {
        if (selected->team == GameManager_PlayerTeam) {
            GameManager_AddUnitPath(selected, true);
        }

        GameManager_AddFollowLine(selected);
        GameManager_AddRallyLine(selected);
        GameManager_AddWaypoints(selected);
        GameManager_AddLineNumbers(selected, true);
    }

    std::sort(GameManager_PathItems.begin(), GameManager_PathItems.end());

    if (GameManager_PathItems == last_items) {
        return;
    }

    std::vector<GameManager_PathItem> changed;

    std::set_symmetric_difference(GameManager_PathItems.begin(), GameManager_PathItems.end(), last_items.begin(),
                                  last_items.end(), std::back_inserter(changed));

    /* many small zones cost more than the whole that holds them */
    constexpr size_t max_zones = 64;
    Rect all = changed.empty() ? Rect{0, 0, 0, 0} : GameManager_GetPathItemBounds(changed[0]);

    for (const GameManager_PathItem& item : changed) {
        Rect bounds = GameManager_GetPathItemBounds(item);

        if (changed.size() <= max_zones) {
            GameManager_AddDrawBounds(&bounds);

        } else {
            all.ulx = std::min(all.ulx, bounds.ulx);
            all.uly = std::min(all.uly, bounds.uly);
            all.lrx = std::max(all.lrx, bounds.lrx);
            all.lry = std::max(all.lry, bounds.lry);
        }
    }

    if (changed.size() > max_zones) {
        GameManager_AddDrawBounds(&all);
    }

    last_items = GameManager_PathItems;
}

/* a line of dashes that are as long on the screen at every zoom level */
static void GameManager_RenderDashedLine(const GameManager_PathItem& item) {
    const double length = std::hypot(item.x1 - item.x0, item.y1 - item.y0);
    const double dash = GameManager_GetMarkSize(1, 5);

    for (double offset = 0; offset < length; offset += 2 * dash) {
        const double end = std::min(offset + dash, length);

        GameManager_RenderMapLine(item.x0 + static_cast<int32_t>((item.x1 - item.x0) * offset / length),
                                  item.y0 + static_cast<int32_t>((item.y1 - item.y0) * offset / length),
                                  item.x0 + static_cast<int32_t>((item.x1 - item.x0) * end / length),
                                  item.y0 + static_cast<int32_t>((item.y1 - item.y0) * end / length), item.color);
    }
}

void GameManager_RenderPathLines() {
    WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    for (const GameManager_PathItem& item : GameManager_PathItems) {
        const int32_t x = (item.x0 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx;
        const int32_t y = (item.y0 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly;
        const bool is_on_map =
            item.x0 < GameManager_MapWindowDrawBounds.lrx && item.x0 > GameManager_MapWindowDrawBounds.ulx &&
            item.y0 < GameManager_MapWindowDrawBounds.lry && item.y0 > GameManager_MapWindowDrawBounds.uly;

        switch (item.kind) {
            case PATH_ITEM_LINE:
                GameManager_RenderMapLine(item.x0, item.y0, item.x1, item.y1, item.color);
                break;

            case PATH_ITEM_DASHED_LINE:
                GameManager_RenderDashedLine(item);
                break;

            case PATH_ITEM_TRIANGLE:
                if (is_on_map) {
                    Paths_DrawMarker(window, item.value, x, y, item.color);
                }
                break;

            case PATH_ITEM_SHOTS:
                if (is_on_map) {
                    Paths_DrawShots(window, x, y, item.value);
                }
                break;

            case PATH_ITEM_NUMBER:
                DrawMap_RenderLineNumber(
                    window, item.value,
                    (item.x1 * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx, y, item.color);
                break;
        }
    }
}

/* item 165: the debug display [AUTOHIS] draws the areas of the attack history of the player's team, the places the auto
 * units keep away from, as the outline of the squares of each entry in purple (a debug display, no color setting); the
 * key square of an entry whose attacker was seen has an X
 */
static GameManager_OverlayBounds GameManager_AttackHistoryBounds;
/* purple, a color that no terrain has */
static constexpr uint8_t GameManager_AttackHistoryColor{45};

static bool GameManager_GetAttackHistoryBounds(Rect* bounds) {
    if (!AutoHistory_IsDisplayOn() || GameManager_PlayerTeam >= PLAYER_TEAM_MAX) {
        return false;
    }

    int32_t x0 = INT32_MAX;
    int32_t y0 = INT32_MAX;
    int32_t x1 = -1;
    int32_t y1 = -1;

    for (const auto& entry : AutoHistory_Get(GameManager_PlayerTeam).GetEntries()) {
        const int32_t reach = AttackHistory_GetReach(entry);

        x0 = std::min<int32_t>(x0, std::max<int32_t>(entry.key_x - reach, 0));
        y0 = std::min<int32_t>(y0, std::max<int32_t>(entry.key_y - reach, 0));
        x1 = std::max<int32_t>(x1, std::min<int32_t>(entry.key_x + reach, ResourceManager_MapSize.x - 1));
        y1 = std::max<int32_t>(y1, std::min<int32_t>(entry.key_y + reach, ResourceManager_MapSize.y - 1));
    }

    if (x1 < x0 || y1 < y0) {
        return false;
    }

    rect_init(bounds, x0 * GFX_MAP_TILE_SIZE, y0 * GFX_MAP_TILE_SIZE, (x1 + 1) * GFX_MAP_TILE_SIZE + 1,
              (y1 + 1) * GFX_MAP_TILE_SIZE + 1);

    return true;
}

static void GameManager_RenderAttackHistory() {
    Rect bounds;

    if (!GameManager_GetAttackHistoryBounds(&bounds)) {
        return;
    }

    const uint8_t color = GameManager_AttackHistoryColor;

    /* the squares in the map window, a square more to each side */
    const auto to_square = [](int64_t window_pixel) {
        return static_cast<int32_t>(window_pixel * Gfx_MapScalingFactor / GFX_SCALE_DENOMINATOR / GFX_MAP_TILE_SIZE);
    };
    const int32_t view_x0 = std::max(to_square(Gfx_MapWindowUlx) - 1, 0);
    const int32_t view_y0 = std::max(to_square(Gfx_MapWindowUly) - 1, 0);
    const int32_t view_x1 = to_square(static_cast<int64_t>(Gfx_MapWindowUlx) + WindowManager_MapWidth) + 1;
    const int32_t view_y1 = to_square(static_cast<int64_t>(Gfx_MapWindowUly) + WindowManager_MapHeight) + 1;

    /* a window pixel in map pixels, the outline is two lines so that it is two pixels wide at every zoom */
    const int32_t step = std::max(1, (Gfx_MapScalingFactor + GFX_SCALE_DENOMINATOR - 1) / GFX_SCALE_DENOMINATOR);

    for (const auto& entry : AutoHistory_Get(GameManager_PlayerTeam).GetEntries()) {
        const int32_t reach = AttackHistory_GetReach(entry);
        const int32_t x_first = std::max({entry.key_x - reach, view_x0, 0});
        const int32_t y_first = std::max({entry.key_y - reach, view_y0, 0});
        const int32_t x_last = std::min({entry.key_x + reach, view_x1, ResourceManager_MapSize.x - 1});
        const int32_t y_last = std::min({entry.key_y + reach, view_y1, ResourceManager_MapSize.y - 1});

        for (int32_t x = x_first; x <= x_last; ++x) {
            for (int32_t y = y_first; y <= y_last; ++y) {
                if (!AttackHistory_Contains(entry, x, y)) {
                    continue;
                }

                for (int32_t line = 1; line <= 2; ++line) {
                    const int32_t inset = line * step;
                    /* the lines run along the whole edge of the square, so that the edges of squares side by side join
                     * and the corners close, and lie inside the square by the inset
                     */
                    const int32_t left = x * GFX_MAP_TILE_SIZE;
                    const int32_t top = y * GFX_MAP_TILE_SIZE;
                    const int32_t right = (x + 1) * GFX_MAP_TILE_SIZE;
                    const int32_t bottom = (y + 1) * GFX_MAP_TILE_SIZE;

                    if (!AttackHistory_Contains(entry, x, y - 1)) {
                        GameManager_RenderMapLine(left, top + inset, right, top + inset, color);
                    }

                    if (!AttackHistory_Contains(entry, x, y + 1)) {
                        GameManager_RenderMapLine(left, bottom - inset, right, bottom - inset, color);
                    }

                    if (!AttackHistory_Contains(entry, x - 1, y)) {
                        GameManager_RenderMapLine(left + inset, top, left + inset, bottom, color);
                    }

                    if (!AttackHistory_Contains(entry, x + 1, y)) {
                        GameManager_RenderMapLine(right - inset, top, right - inset, bottom, color);
                    }
                }
            }
        }

        /* the square of the attacker that was seen */
        if (entry.known && entry.key_x >= x_first && entry.key_x <= x_last && entry.key_y >= y_first &&
            entry.key_y <= y_last) {
            for (int32_t line = 0; line < 2; ++line) {
                const int32_t ulx = entry.key_x * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 4 + line * step;
                const int32_t uly = entry.key_y * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 4;
                const int32_t lrx = (entry.key_x + 1) * GFX_MAP_TILE_SIZE - GFX_MAP_TILE_SIZE / 4 + line * step;
                const int32_t lry = (entry.key_y + 1) * GFX_MAP_TILE_SIZE - GFX_MAP_TILE_SIZE / 4;

                GameManager_RenderMapLine(ulx, uly, lrx, lry, color);
                GameManager_RenderMapLine(ulx, lry, lrx, uly, color);
            }
        }
    }
}

#if !defined(NDEBUG)
/* items 285, 287, 293: the map drawing of [CLAIMS ON], [LANES ON] and [TRACE], lines between square centres and square
 * outlines; the tiles under it are rendered again when the shapes change
 */
static GameManager_OverlayBounds GameManager_DebugOverlayBounds;

static size_t GameManager_HashDebugShapes(const std::vector<DebugOverlay_Shape>& shapes) {
    size_t hash = shapes.size();

    for (const auto& shape : shapes) {
        hash = hash * 1000003u ^ static_cast<size_t>((shape.from.x << 24) ^ (shape.from.y << 16) ^ (shape.to.x << 8) ^
                                                     shape.to.y ^ (shape.color << 4) ^ shape.outline);
    }

    return hash;
}

static bool GameManager_GetDebugOverlayBounds(const std::vector<DebugOverlay_Shape>& shapes, Rect* bounds) {
    if (shapes.empty()) {
        return false;
    }

    int32_t x0 = INT32_MAX;
    int32_t y0 = INT32_MAX;
    int32_t x1 = -1;
    int32_t y1 = -1;

    for (const auto& shape : shapes) {
        x0 = std::min<int32_t>({x0, shape.from.x, shape.to.x});
        y0 = std::min<int32_t>({y0, shape.from.y, shape.to.y});
        x1 = std::max<int32_t>({x1, shape.from.x, shape.to.x});
        y1 = std::max<int32_t>({y1, shape.from.y, shape.to.y});
    }

    rect_init(bounds, x0 * GFX_MAP_TILE_SIZE, y0 * GFX_MAP_TILE_SIZE, (x1 + 1) * GFX_MAP_TILE_SIZE + 1,
              (y1 + 1) * GFX_MAP_TILE_SIZE + 1);

    return true;
}

static void GameManager_UpdateDebugOverlayZone() {
    static size_t last_hash = 0;
    const auto shapes = DebugOverlay_GetShapes();
    Rect bounds{0, 0, 0, 0};
    const bool is_valid = GameManager_GetDebugOverlayBounds(shapes, &bounds);
    const size_t hash = GameManager_HashDebugShapes(shapes);

    if (is_valid && GameManager_DebugOverlayBounds.valid && hash != last_hash) {
        GameManager_AddDrawBounds(&bounds);
        GameManager_AddDrawBounds(&GameManager_DebugOverlayBounds.bounds);
    }

    last_hash = hash;

    GameManager_UpdateOverlayBounds(&GameManager_DebugOverlayBounds, is_valid, bounds);
}

static void GameManager_RenderDebugOverlay() {
    const int32_t step = std::max(1, (Gfx_MapScalingFactor + GFX_SCALE_DENOMINATOR - 1) / GFX_SCALE_DENOMINATOR);

    for (const auto& shape : DebugOverlay_GetShapes()) {
        if (shape.outline) {
            const int32_t left = std::min(shape.from.x, shape.to.x) * GFX_MAP_TILE_SIZE + step;
            const int32_t top = std::min(shape.from.y, shape.to.y) * GFX_MAP_TILE_SIZE + step;
            const int32_t right = (std::max(shape.from.x, shape.to.x) + 1) * GFX_MAP_TILE_SIZE - step;
            const int32_t bottom = (std::max(shape.from.y, shape.to.y) + 1) * GFX_MAP_TILE_SIZE - step;

            GameManager_RenderMapLine(left, top, right, top, shape.color);
            GameManager_RenderMapLine(left, bottom, right, bottom, shape.color);
            GameManager_RenderMapLine(left, top, left, bottom, shape.color);
            GameManager_RenderMapLine(right, top, right, bottom, shape.color);

        } else {
            const int32_t half = GFX_MAP_TILE_SIZE / 2;

            for (int32_t line = 0; line < 2; ++line) {
                GameManager_RenderMapLine(shape.from.x * GFX_MAP_TILE_SIZE + half + line * step,
                                          shape.from.y * GFX_MAP_TILE_SIZE + half,
                                          shape.to.x * GFX_MAP_TILE_SIZE + half + line * step,
                                          shape.to.y * GFX_MAP_TILE_SIZE + half, shape.color);
            }
        }
    }
}
#endif /* !defined(NDEBUG) */

/* Item 322: with the range display on, the last known range of the remembered turret under the mouse. */
static const FogMark* GameManager_GetFogRangeMark() {
    const FogMark* const mark =
        GameManager_DisplayButtonRange
            ? DrawMap_FindFogMark(Point(GameManager_MousePosition.x, GameManager_MousePosition.y))
            : nullptr;

    return mark && mark->attack > 0 && mark->range > 0 ? mark : nullptr;
}

static void GameManager_RenderFogRange() {
    const FogMark* const mark = GameManager_GetFogRangeMark();

    if (!mark) {
        return;
    }

    WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const GameManager_RangeColors colors = GameManager_GetRangeColors(false);
    const int32_t color =
        (Access_GetValidAttackTargetTypes(mark->unit_type) & MOBILE_AIR_UNIT) ? colors.air : colors.ground;

    if (GameManager_IsRangeOnGridLines()) {
        GameManager_DrawRangeOutline(window, Point(mark->grid_x, mark->grid_y), mark->range, color, false);

    } else {
        GameManager_DrawRing(window, (mark->grid_x * 2 + mark->size) * GFX_MAP_TILE_SIZE / 2,
                             (mark->grid_y * 2 + mark->size) * GFX_MAP_TILE_SIZE / 2, mark->range, color);
    }
}

/* item 323: a frame on the square where the unit stops on its way */
static void GameManager_RenderDangerStop() {
    if (GameManager_DangerStop.x < 0) {
        return;
    }

    const int32_t left = GameManager_DangerStop.x * GFX_MAP_TILE_SIZE;
    const int32_t top = GameManager_DangerStop.y * GFX_MAP_TILE_SIZE;
    const int32_t right = left + GFX_MAP_TILE_SIZE - 1;
    const int32_t bottom = top + GFX_MAP_TILE_SIZE - 1;

    GameManager_RenderMapLine(left, top, right, top, COLOR_YELLOW);
    GameManager_RenderMapLine(left, bottom, right, bottom, COLOR_YELLOW);
    GameManager_RenderMapLine(left, top, left, bottom, COLOR_YELLOW);
    GameManager_RenderMapLine(right, top, right, bottom, COLOR_YELLOW);
}

/* The dirty zones of the overlays of the selected unit, before the map tiles are rendered (items 137, 158, 159). */
static void GameManager_UpdateOverlayZones() {
    Rect bounds{0, 0, 0, 0};
    bool is_valid = false;

    if (const FogMark* const mark = GameManager_GetFogRangeMark()) {
        /* a square more on each side for the rounding of the circle */
        bounds.ulx = (mark->grid_x - mark->range - 1) * GFX_MAP_TILE_SIZE;
        bounds.uly = (mark->grid_y - mark->range - 1) * GFX_MAP_TILE_SIZE;
        bounds.lrx = (mark->grid_x + mark->size + mark->range + 1) * GFX_MAP_TILE_SIZE;
        bounds.lry = (mark->grid_y + mark->size + mark->range + 1) * GFX_MAP_TILE_SIZE;
        is_valid = true;
    }

    GameManager_UpdateOverlayBounds(&GameManager_FogRangeBounds, is_valid, bounds);

    is_valid = GameManager_DangerStop.x >= 0;

    if (is_valid) {
        /* the lines have a width of some pixels of the screen */
        const int32_t border = (2 * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR + 1;

        bounds.ulx = GameManager_DangerStop.x * GFX_MAP_TILE_SIZE - border;
        bounds.uly = GameManager_DangerStop.y * GFX_MAP_TILE_SIZE - border;
        bounds.lrx = (GameManager_DangerStop.x + 1) * GFX_MAP_TILE_SIZE + border;
        bounds.lry = (GameManager_DangerStop.y + 1) * GFX_MAP_TILE_SIZE + border;
    }

    GameManager_UpdateOverlayBounds(&GameManager_DangerStopBounds, is_valid, bounds);

    is_valid = GameManager_GetAutoAreaBounds(&bounds);

#if !defined(NDEBUG)
    GameManager_UpdateDebugOverlayZone();
#endif /* !defined(NDEBUG) */

    GameManager_UpdateOverlayBounds(&GameManager_AutoAreaBounds, is_valid, bounds);

    /* the circles end when the unit begins a job, such as clearing a site */
    is_valid = GameManager_SelectedUnit != nullptr && GameManager_HasRangeIndicators(&*GameManager_SelectedUnit) &&
               !GameManager_SelectedUnit->IsDisabled() &&
               GameManager_GetRangeIndicatorBounds(&*GameManager_SelectedUnit, &bounds);

    GameManager_UpdateOverlayBounds(&GameManager_RangeBounds, is_valid, bounds);

    /* item 165: the areas of the attack history; entries that come and go inside the same bounds, another color or
     * another team's history render the bounds again as well */
    {
        static uint32_t last_version = 0;
        static uint16_t last_team = PLAYER_TEAM_MAX;
        static int32_t last_color = -1;

        is_valid = GameManager_GetAttackHistoryBounds(&bounds);

        const uint32_t version = is_valid ? AutoHistory_Get(GameManager_PlayerTeam).GetVersion() : 0;
        const int32_t color = is_valid ? GameManager_AttackHistoryColor : -1;

        if (is_valid && GameManager_AttackHistoryBounds.valid &&
            (version != last_version || GameManager_PlayerTeam != last_team || color != last_color)) {
            GameManager_AddDrawBounds(&bounds);
        }

        last_version = version;
        last_team = GameManager_PlayerTeam;
        last_color = color;

        GameManager_UpdateOverlayBounds(&GameManager_AttackHistoryBounds, is_valid, bounds);
    }

    is_valid = false;

    if (GameManager_IsSeriesPreviewShown()) {
        for (const auto& site : GameManager_SeriesSites) {
            GameManager_AddLineBounds(&bounds, &is_valid, site.x * GFX_MAP_TILE_SIZE, site.y * GFX_MAP_TILE_SIZE,
                                      (site.x + 2) * GFX_MAP_TILE_SIZE, (site.y + 2) * GFX_MAP_TILE_SIZE);
        }
    }

    GameManager_UpdateOverlayBounds(&GameManager_SeriesBounds, is_valid, bounds);

    /* item 142: the squares of the other builders; a change of the squares inside the same bounds (the square an
     * engineer has built is dropped from its path) renders the bounds again as well */
    {
        const std::vector<GameManager_OtherBuildSite> last_sites = GameManager_OtherBuildSites;

        GameManager_UpdateOtherBuildSites();

        is_valid = false;

        for (const auto& site : GameManager_OtherBuildSites) {
            GameManager_AddLineBounds(&bounds, &is_valid, site.x * GFX_MAP_TILE_SIZE, site.y * GFX_MAP_TILE_SIZE,
                                      (site.x + site.size) * GFX_MAP_TILE_SIZE,
                                      (site.y + site.size) * GFX_MAP_TILE_SIZE);
        }

        if (is_valid && GameManager_OtherBuildBounds.valid && !(last_sites == GameManager_OtherBuildSites)) {
            GameManager_AddDrawBounds(&bounds);
        }

        GameManager_UpdateOverlayBounds(&GameManager_OtherBuildBounds, is_valid, bounds);
    }

    GameManager_UpdatePathLines();

    /* the lines of a chain, the same way: they go at once when the engineer is stopped */
    {
        static std::vector<std::pair<Point, Point>> last_lines;
        std::vector<std::pair<Point, Point>> lines = GameManager_GetPathChainLines();

        is_valid = false;

        for (const auto& [start, end] : lines) {
            GameManager_AddLineBounds(
                &bounds, &is_valid, std::min(start.x, end.x) * GFX_MAP_TILE_SIZE,
                std::min(start.y, end.y) * GFX_MAP_TILE_SIZE, (std::max(start.x, end.x) + 1) * GFX_MAP_TILE_SIZE,
                (std::max(start.y, end.y) + 1) * GFX_MAP_TILE_SIZE);
        }

        if (is_valid && GameManager_PathChainBounds.valid && lines != last_lines) {
            GameManager_AddDrawBounds(&bounds);
        }

        GameManager_UpdateOverlayBounds(&GameManager_PathChainBounds, is_valid, bounds);

        last_lines = std::move(lines);
    }
}

void GameManager_RenderSiteZones() {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t center_x = GameManager_SiteCell.x * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2;
    const int32_t center_y = GameManager_SiteCell.y * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2;

    GameManager_DrawRing(window, center_x, center_y, GameManager_SiteExclusionRadius, COLOR_RED);
    GameManager_DrawRing(window, center_x, center_y, GameManager_SiteProximityRadius, COLOR_YELLOW, true);
}

void GameManager_RenderSurveyIndicator(DrawMapBuffer* drawmap) {
    /* The survey toggle key (Tab by default) switches the survey display to the opposite of what the Survey
     * button and a selected surveyor want, without changing the button.
     */
    const bool is_survey_displayed =
        GameManager_DisplayButtonSurvey || (GameManager_IsSurveyorSelected && GameManager_SelectedUnit != nullptr);
    const bool is_toggle_on = (GameManager_HeldCircles & GAMEMANAGER_HELD_SURVEY_TOGGLE) != 0;

    if (is_survey_displayed != is_toggle_on) {
        DrawMap_RenderSurveyDisplay(drawmap);
    }

    DrawMap_RenderRubbleMaterial(drawmap, is_survey_displayed != is_toggle_on);
}

void GameManager_RenderMultiSelectIndicator() {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

    int32_t map_ulx{(GameManager_MultiSelectBounds.ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor -
                    Gfx_MapWindowUlx};
    int32_t map_uly{(GameManager_MultiSelectBounds.uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor -
                    Gfx_MapWindowUly};
    int32_t map_lrx{(GameManager_MultiSelectBounds.lrx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor -
                    Gfx_MapWindowUlx};
    int32_t map_lry{(GameManager_MultiSelectBounds.lry * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor -
                    Gfx_MapWindowUly};

    if (GameManager_MultiSelectBounds.ulx <= GameManager_MapWindowDrawBounds.lrx &&
        GameManager_MultiSelectBounds.lrx >= GameManager_MapWindowDrawBounds.ulx &&
        GameManager_MultiSelectBounds.uly <= GameManager_MapWindowDrawBounds.lry &&
        GameManager_MultiSelectBounds.lry >= GameManager_MapWindowDrawBounds.uly) {
        int32_t map_ulx2{std::max(map_ulx, 0)};
        int32_t map_uly2{std::max(map_uly, 0)};
        int32_t map_lrx2{std::min(map_lrx, WindowManager_MapWidth - 1)};
        int32_t map_lry2{std::min(map_lry, WindowManager_MapHeight - 1)};

        if (GameManager_MultiSelectBounds.uly >= GameManager_MapWindowDrawBounds.uly &&
            GameManager_MultiSelectBounds.uly <= GameManager_MapWindowDrawBounds.lry) {
            draw_line(window->buffer, window->width, map_ulx2, map_uly, map_lrx2, map_uly, COLOR_YELLOW);
        }
        if (GameManager_MultiSelectBounds.lrx >= GameManager_MapWindowDrawBounds.ulx &&
            GameManager_MultiSelectBounds.lrx <= GameManager_MapWindowDrawBounds.lrx) {
            draw_line(window->buffer, window->width, map_lrx, map_uly2, map_lrx, map_lry2, COLOR_YELLOW);
        }
        if (GameManager_MultiSelectBounds.lry >= GameManager_MapWindowDrawBounds.uly &&
            GameManager_MultiSelectBounds.lry <= GameManager_MapWindowDrawBounds.lry) {
            draw_line(window->buffer, window->width, map_ulx2, map_lry, map_lrx2, map_lry, COLOR_YELLOW);
        }
        if (GameManager_MultiSelectBounds.ulx >= GameManager_MapWindowDrawBounds.ulx &&
            GameManager_MultiSelectBounds.ulx <= GameManager_MapWindowDrawBounds.lrx) {
            draw_line(window->buffer, window->width, map_ulx, map_uly2, map_ulx, map_lry2, COLOR_YELLOW);
        }
    }
}

static_assert(ATTACK_MARKER_TEAM_COUNT == PLAYER_TEAM_MAX, "One list of attack marks for each team.");

/* the "under attack" marks of the minimap are on (item 114) */
static bool GameManager_AttackMarkersOn() {
    return ResourceManager_GetSettings()->GetNumericValue("minimap_attack_markers", 1) != 0;
}

void GameManager_RecordAttackMarkers(UnitInfo* target, UnitInfo* attacker, bool destroyed) {
    /* the cycle categories of who attacked and what was hit (item 261) */
    CombatCycle_Record(target, attacker, destroyed);

    EventsPanel_RecordHit(target, attacker, destroyed);

    if (target->team < ATTACK_MARKER_TEAM_COUNT && GameManager_AttackMarkersOn()) {
        auto& list = AttackMarkers_Teams[target->team];

        list.Add(target->grid_x, target->grid_y, destroyed ? ATTACK_MARKER_DESTROYED : ATTACK_MARKER_HIT);

        if (attacker->IsVisibleToTeam(target->team)) {
            list.Add(attacker->grid_x, attacker->grid_y, ATTACK_MARKER_ATTACKER);
        }
    }
}

void GameManager_RenderMinimapAttackMarkers() {
    /* they blink with the timer of the other blinking marks of the map */
    if (GameManager_PlayerTeam < ATTACK_MARKER_TEAM_COUNT && GameManager_MarkerColor != 0 &&
        GameManager_AttackMarkersOn()) {
        AttackMarkers_Plot(AttackMarkers_Teams[GameManager_PlayerTeam], ResourceManager_MinimapUnits,
                           ResourceManager_MapSize.x, ResourceManager_MapSize.y,
                           static_cast<uint8_t>(GameManager_GetOverlayColor(OVERLAY_COLOR_ATTACK_MARKERS)));
    }
}

/* asks for a redraw of the minimap when the marks of the player changed or have to blink */
static void GameManager_UpdateAttackMarkers() {
    static uint64_t blink_time = 0;
    static uint16_t last_team = PLAYER_TEAM_MAX;
    static uint32_t last_version = 0;
    static int32_t last_color = -1;
    static bool last_on = false;

    const bool on = GameManager_PlayerTeam < ATTACK_MARKER_TEAM_COUNT && GameManager_AttackMarkersOn();
    const AttackMarkerList* list = on ? &AttackMarkers_Teams[GameManager_PlayerTeam] : nullptr;
    const uint32_t version = list ? list->GetVersion() : 0;
    const int32_t color = on ? GameManager_GetOverlayColor(OVERLAY_COLOR_ATTACK_MARKERS) : -1;
    bool redraw =
        on != last_on || GameManager_PlayerTeam != last_team || version != last_version || color != last_color;

    if (list && !list->GetMarkers().empty() && timer_elapsed_time(blink_time) >= TIMER_FPS_TO_MS(24) * 5) {
        blink_time = timer_get();
        redraw = true;
    }

    if (redraw) {
        last_on = on;
        last_team = GameManager_PlayerTeam;
        last_version = version;
        last_color = color;

        GameManager_RenderMinimapDisplay = true;
        GameManager_RenderFlag1 = true;
    }
}

void GameManager_RenderMinimap() {
    if (GameManager_RenderMinimapDisplay) {
        WindowInfo* mmw = WindowManager_GetWindow(WINDOW_MINIMAP);
        const int32_t mmw_width{mmw->window.lrx - mmw->window.ulx + 1};
        const int32_t mmw_height{mmw->window.lry - mmw->window.uly + 1};
        Point map_size{ResourceManager_MapSize};
        const int32_t map_view_width{GameManager_MapView.lrx - GameManager_MapView.ulx + 1};
        const int32_t map_view_height{GameManager_MapView.lry - GameManager_MapView.uly + 1};

        buf_to_buf(ResourceManager_MinimapBgImage, mmw_width, mmw_height, mmw_width, mmw->buffer, mmw->width);

        if (map_size.x == ResourceManager_MinimapWindowSize.x && map_size.y == ResourceManager_MinimapWindowSize.y) {
            buf_to_buf(ResourceManager_MinimapUnits, map_size.x, map_size.y, map_size.x, mmw->buffer, mmw->width);

        } else {
            cscale(ResourceManager_MinimapUnits, map_size.x, map_size.y, map_size.x,
                   &mmw->buffer[ResourceManager_MinimapWindowOffset.y * mmw->width +
                                ResourceManager_MinimapWindowOffset.x],
                   mmw_width - ResourceManager_MinimapWindowOffset.x * 2,
                   mmw_height - ResourceManager_MinimapWindowOffset.y * 2, mmw->width);
        }

        draw_box(
            &mmw->buffer[ResourceManager_MinimapWindowOffset.y * mmw->width + ResourceManager_MinimapWindowOffset.x],
            mmw->width, GameManager_MapView.ulx * ResourceManager_MinimapWindowScale,
            GameManager_MapView.uly * ResourceManager_MinimapWindowScale,
            (static_cast<double>(GameManager_MapView.lrx) + 0.9) * ResourceManager_MinimapWindowScale,
            (static_cast<double>(GameManager_MapView.lry) + 0.9) * ResourceManager_MinimapWindowScale, COLOR_RED);

        if (GameManager_DisplayButtonMinimap2x) {
            uint8_t* minimap2x = new (std::nothrow) uint8_t[mmw_width * mmw_height];
            Point minimap_view_offset;

            minimap_view_offset.x = ResourceManager_MinimapWindowOffset.x / 2 +
                                    GameManager_GridCenterOffset.x * ResourceManager_MinimapWindowScale;
            minimap_view_offset.y = ResourceManager_MinimapWindowOffset.y / 2 +
                                    GameManager_GridCenterOffset.y * ResourceManager_MinimapWindowScale;

            uint8_t* address = &mmw->buffer[minimap_view_offset.y * mmw->width + minimap_view_offset.x];

            for (int32_t y = 0; y < (mmw_height / 2); ++y) {
                for (int32_t x = 0; x < (mmw_width / 2); ++x) {
                    minimap2x[(2 * y) * mmw_width + 2 * x] = address[y * mmw->width + x];
                    minimap2x[(2 * y) * mmw_width + 2 * x + 1] = address[y * mmw->width + x];
                }

                memcpy(&minimap2x[(2 * y + 1) * mmw_width], &minimap2x[(2 * y) * mmw_width], mmw_width);
            }

            buf_to_buf(minimap2x, mmw_width, mmw_height, mmw_width, mmw->buffer, mmw->width);

            delete[] minimap2x;
        }

        win_draw_rect(mmw->id, &mmw->window);
        GameManager_RenderMinimapDisplay = false;
    }
}

/* item 57: the turn overview replaces the unit portrait in the corner while the switch is on; it redraws every
 * frame, so overlays like the rename field or the loading screens cannot leave stale text behind */
static Button* Gamemanager_TurnOverviewButton{nullptr};
static int32_t Gamemanager_TurnOverviewPage{0};
/* the overview was drawn at the last frame, its corner goes back to the unit display when it stops */
static bool Gamemanager_TurnOverviewShowing{false};
/* the info lines of the selected unit, DrawTurnOverview redraws them above its rows every frame (item 57) */
static SmartString Gamemanager_InfoName;
static SmartString Gamemanager_InfoStatus;
static SmartString Gamemanager_InfoBuildingName;
static SmartString Gamemanager_InfoBuildingProgress;
static SmartString Gamemanager_InfoExperience;
static int32_t Gamemanager_InfoExtraLines{0};

void GameManager_TurnOverviewButtonPFunc(ButtonID bid, intptr_t value) {
    (void)bid;
    (void)value;

    /* clicking the overview flips between the last turn and the totals since the game started */
    Gamemanager_TurnOverviewPage = (Gamemanager_TurnOverviewPage + 1) % 2;
}

static void GameManager_TurnOverviewClearButton() {
    if (Gamemanager_TurnOverviewButton) {
        delete Gamemanager_TurnOverviewButton;
        Gamemanager_TurnOverviewButton = nullptr;
    }
}

bool GameManager_IsTurnOverviewActive() {
    TurnSummaryValues summary;
    const bool setting = ResourceManager_GetSettings()->GetNumericValue("turn_overview") != 0;
    const bool valid = TurnSummary_GetSummary(GameManager_PlayerTeam, summary);

    if (!setting || !valid) {
        return false;
    }

    return true;
}

void GameManager_DrawTurnOverview() {
    bool& was_showing = Gamemanager_TurnOverviewShowing;
    WindowInfo* window = WindowManager_GetWindow(WINDOW_CORNER_FLIC);

    /* the flic animation would fight the overview rows, it stays away while the overview shows */
    if (GameManager_IsTurnOverviewActive() && GameManager_SelectedUnit != nullptr &&
        GameManager_Flic.sw.buffer != nullptr) {
        GameManager_MenuDeleteFlic();
    }

    if (!GameManager_IsTurnOverviewActive()) {
        if (was_showing) {
            GameManager_TurnOverviewClearButton();

            GameManager_FillOrRestoreWindow(WINDOW_CORNER_FLIC, COLOR_BLACK, true);

            /* the corner goes back to the unit display: animation, name and info lines (item 57) */
            if (GameManager_SelectedUnit != nullptr) {
                char text[100];

                GameManager_MenuCreateFlic(GameManager_SelectedUnit->GetUnitType(), window->window.ulx,
                                           window->window.uly);

                Text_SetFont(GNW_TEXT_FONT_2);

                GameManager_SelectedUnit->GetDisplayName(text, sizeof(text));

                win_print(window->id, text, FLICSMGR_FLIC_SIZE, window->window.ulx, window->window.uly,
                          GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | COLOR_GREEN);

                GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);
            }
        }

        was_showing = false;

        return;
    }

    TurnSummaryValues summary;

    if (Gamemanager_TurnOverviewPage == 0 || !TurnSummary_GetTotals(GameManager_PlayerTeam, summary)) {
        (void)TurnSummary_GetSummary(GameManager_PlayerTeam, summary);
    }

    if (!Gamemanager_TurnOverviewButton) {
        Gamemanager_TurnOverviewButton =
            new (std::nothrow) Button(window->window.ulx, window->window.uly, window->window.lrx - window->window.ulx,
                                      window->window.lry - window->window.uly);

        if (Gamemanager_TurnOverviewButton) {
            Gamemanager_TurnOverviewButton->SetPFunc(GameManager_TurnOverviewButtonPFunc, 0);
            Gamemanager_TurnOverviewButton->RegisterButton(window->id);
            Gamemanager_TurnOverviewButton->Enable();
        }
    }

    GameManager_FillOrRestoreWindow(WINDOW_CORNER_FLIC, COLOR_BLACK, false);

    Text_SetFont(GNW_TEXT_FONT_2);

    char text[64];
    const int32_t row_flags = GNW_TEXT_ALLOW_TRUNCATED;
    const int32_t row_height = Text_GetHeight() + 1;
    /* the corner windows share one screen-sized GNW window, the rows are positioned in screen coordinates */
    const int32_t text_x = window->window.ulx + 2;

    /* with a unit selected its info lines come first, the overview rows start below them (item 57) */
    int32_t y = window->window.uly + 1;

    if (GameManager_SelectedUnit != nullptr && Gamemanager_InfoName.GetLength() > 0) {
        int32_t line_uly = window->window.uly;

        win_print(window->id, Gamemanager_InfoName.GetCStr(), 128, window->window.ulx, line_uly,
                  GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | COLOR_GREEN);

        line_uly += Text_GetHeight();

        win_print(window->id, Gamemanager_InfoStatus.GetCStr(), 128, window->window.ulx, line_uly,
                  GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | 0xA2);

        if (Gamemanager_InfoBuildingName.GetLength() > 0) {
            line_uly += Text_GetHeight();

            win_print(window->id, Gamemanager_InfoBuildingName.GetCStr(), 128, window->window.ulx, line_uly,
                      GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | 0xA2);
        }

        if (Gamemanager_InfoBuildingProgress.GetLength() > 0) {
            line_uly += Text_GetHeight();

            win_print(window->id, Gamemanager_InfoBuildingProgress.GetCStr(), 128, window->window.ulx, line_uly,
                      GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | 0xA2);
        }

        if (Gamemanager_InfoExperience.GetLength() > 0) {
            line_uly += Text_GetHeight();

            win_print(window->id, Gamemanager_InfoExperience.GetCStr(), 128, window->window.ulx, line_uly,
                      GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | COLOR_GREEN);
        }

        y = window->window.uly +
            Text_GetHeight() * (2 + Gamemanager_InfoExtraLines + (Gamemanager_InfoExperience.GetLength() > 0 ? 1 : 0)) +
            1;
    }

    /* the rows stop at the bottom of the corner window, the status panel starts there */
    const auto print_row = [&](const char* row_text, int32_t color) {
        if (y + Text_GetHeight() <= window->window.lry) {
            win_print(window->id, row_text, 0, text_x, y, row_flags | color);
        }
    };

    if (Gamemanager_TurnOverviewPage == 0) {
        snprintf(text, sizeof(text), _(ddb6), summary.turn);

    } else {
        snprintf(text, sizeof(text), _(ddc1), summary.turn);
    }

    print_row(text, COLOR_GREEN);

    y += row_height;
    snprintf(text, sizeof(text), _(ddb7), summary.credits_now, summary.credits_delta);
    print_row(text, COLOR_ROMAN_SILVER);

    y += row_height;
    snprintf(text, sizeof(text), _(ddb8), summary.material_now, summary.material_delta);
    print_row(text, COLOR_CHROME_YELLOW);

    y += row_height;
    snprintf(text, sizeof(text), _(ddb9), summary.fuel_now, summary.fuel_delta);
    print_row(text, COLOR_PASTEL_YELLOW);

    y += row_height;
    snprintf(text, sizeof(text), _(ddba), summary.units_built, summary.buildings_built);
    print_row(text, COLOR_ROMAN_SILVER);

    y += row_height;
    snprintf(text, sizeof(text), _(ddbb), summary.units_lost, summary.buildings_lost);
    print_row(text, summary.units_lost || summary.buildings_lost ? COLOR_RED : COLOR_ROMAN_SILVER);

    y += row_height;
    snprintf(text, sizeof(text), _(ddbc), summary.upgrades_gold);
    print_row(text, COLOR_ROMAN_SILVER);

    y += row_height;
    snprintf(text, sizeof(text), _(ddbd), summary.research_finished, summary.research_underway);
    print_row(text, COLOR_ROMAN_SILVER);

    y += row_height;
    snprintf(text, sizeof(text), _(ddbe), summary.score_now, summary.score_delta);
    print_row(text, COLOR_ROMAN_SILVER);

    y += row_height;
    snprintf(text, sizeof(text), _(ddbf), summary.rank, summary.team_count);
    print_row(text, COLOR_ROMAN_SILVER);

    if (Gamemanager_TurnOverviewPage == 0 && ini_setting_victory_type == VICTORY_TYPE_DURATION &&
        ini_setting_victory_limit > GameManager_TurnCounter) {
        y += row_height;
        snprintf(text, sizeof(text), _(ddc0), ini_setting_victory_limit - GameManager_TurnCounter);
        print_row(text, COLOR_ROMAN_SILVER);
    }

    win_draw_rect(window->id, &window->window);

    was_showing = true;
}

void GameManager_RenderMap() {
    bool is_message_box_active;

    if (ResourceManager_GetActiveWorld() == nullptr || GameManager_DisableMapRendering || Autoplay_IsOn()) {
        return;
    }

    if (GameManager_GridOffset.x || GameManager_GridOffset.y) {
        GameManager_UpdateMainMapView(MAP_VIEW_SCROLL, GameManager_GridOffset.x, GameManager_GridOffset.y);

        GameManager_GridOffset.x = 0;
        GameManager_GridOffset.y = 0;

    } else {
        GameManager_GridStepLevel = GameManager_QuickScroll;
        GameManager_GridStepOffset = 0;
    }

    GameManager_UpdateOverlayZones();

    DrawMap_RenderBuildMarker();
    DrawMap_UpdateOffBuildingMarkers();
    DrawMap_UpdateFogMarks();
    DrawMap_UpdateStrategicView();
    GameManager_UpdateAttackMarkers();

    /* the position box of the open Tasks panel follows the selected unit */
    Checklist_UpdateDisplay(false);

    EventsPanel_Update(Checklist_IsPanelOpen() || Behavior_IsPanelOpen() || CycleFilter_IsPanelOpen() ||
                       GameManager_PopupButtons.popup_count != 0);
    EventsButton_ShowState();

    if (GameManager_RenderFlag1) {
        if (GameManager_RenderMinimapDisplay) {
            if (GameManager_GameState == GAME_STATE_7_SITE_SELECT ||
                GameManager_GameState == GAME_STATE_12_DEPLOYING_UNITS ||
                GameManager_GameState == GAME_STATE_13_SITE_SELECTED) {
                GameManager_RenderMinimapDisplay = false;

            } else {
                memcpy(ResourceManager_MinimapUnits, ResourceManager_MinimapFov,
                       ResourceManager_MapSize.x * ResourceManager_MapSize.y);
            }
        }

        if (GameManager_RenderEnable) {
            Rect bounds = GameManager_MultiSelectBounds;
            WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
            int32_t width;
            int32_t height;

            width =
                (((GameManager_MousePosition2.x - window->window.ulx) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                GameManager_MapWindowDrawBounds.ulx;
            height =
                (((GameManager_MousePosition2.y - window->window.uly) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                GameManager_MapWindowDrawBounds.uly;

            GameManager_MultiSelectBounds.ulx =
                std::min(static_cast<int32_t>(GameManager_ScaledMousePosition.x), width);
            GameManager_MultiSelectBounds.uly =
                std::min(static_cast<int32_t>(GameManager_ScaledMousePosition.y), height);
            GameManager_MultiSelectBounds.lrx =
                std::max(static_cast<int32_t>(GameManager_ScaledMousePosition.x), width);
            GameManager_MultiSelectBounds.lry =
                std::max(static_cast<int32_t>(GameManager_ScaledMousePosition.y), height);

            bounds.ulx = std::min(bounds.ulx, GameManager_MultiSelectBounds.ulx);
            bounds.uly = std::min(bounds.uly, GameManager_MultiSelectBounds.uly);
            bounds.lrx = std::max(bounds.lrx, GameManager_MultiSelectBounds.lrx);
            bounds.lry = std::max(bounds.lry, GameManager_MultiSelectBounds.lry);

            GameManager_AddDrawBounds(&bounds);

            GameManager_RenderEnable = false;
        }

        is_message_box_active = MessageManager_MessageBox_IsActive;

        if (is_message_box_active) {
            Rect bounds;

            GameManager_GetScaledMessageBoxBounds(&bounds);
            if (DrawMap_IsInsideBounds(&bounds)) {
                GameManager_AddDrawBounds(&bounds);

            } else {
                is_message_box_active = false;
            }
        }

        DrawMapBuffer drawmap;

        DrawMap_RenderMapTiles(&drawmap, GameManager_DisplayButtonGrid);

        if (GameManager_HumanPlayerCount && GameManager_GameState == GAME_STATE_11_TURN_ACTIVE &&
            GameManager_ActiveTurnTeam != GameManager_PlayerTeam) {
            DrawMap_RedrawDirtyZones();

            GameManager_RenderMinimapDisplay = false;
            GameManager_RenderFlag1 = false;
            GameManager_RenderFlag2 = false;

        } else {
            const uint64_t current_time = timer_get();

            if (timer_elapsed_time(GameManager_MarkerColorUpdateTimestamp) >= TIMER_FPS_TO_MS(24) * 5) {
                GameManager_MarkerColor ^= 0xFF;
                GameManager_MarkerColorUpdateTimestamp = current_time;
            }

            DrawMap_RenderUnits();

            GameManager_RenderSurveyIndicator(&drawmap);

#if !defined(NDEBUG)
            TacticalOverlay_Render();
#endif /* !defined(NDEBUG) */

            GameManager_RenderScanRangeIndicators();
            GameManager_RenderFogRange();
            GameManager_RenderDangerStop();
            GameManager_RenderSiteZones();

            GameManager_RenderAutoAreaIndicator();
            GameManager_RenderSeriesPreview();
            GameManager_RenderPathChain();
            GameManager_RenderSeriesCont();
            GameManager_RenderOtherBuildLines();
            GameManager_RenderPathLines();
            GameManager_RenderAttackHistory();

#if !defined(NDEBUG)
            GameManager_RenderDebugOverlay();
#endif /* !defined(NDEBUG) */

            if (is_message_box_active) {
                MessageManager_DrawMessageBox();
            }

            GameManager_RenderSiteLabel();
            GameManager_RenderWhyNot();

            if (GameManager_RenderState == 2) {
                GameManager_RenderMultiSelectIndicator();
            }

            GameManager_DrawTurnOverview();

            DrawMap_RedrawDirtyZones();

            GameManager_RenderFlag1 = false;
            GameManager_RenderFlag2 = false;

            GameManager_RenderMinimap();
        }
    }
}

bool GameManager_CargoSelection(uint16_t team) {
    CargoMenu cargo_menu(team);
    char message[200];
    const auto menu_team_names = menu_get_team_names();

    if (GameManager_HumanPlayerCount) {
        sprintf(message, _(df78), menu_team_names[team]);

        MessageManager_DrawMessage(message, MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL, true);
    }

    return cargo_menu.Run();
}

bool GameManager_PlayerMissionSetup(uint16_t team) {
    uint32_t team_gold;
    auto mission_supplies = &UnitsManager_TeamMissionSupplies[team];

    GameManager_GameState = GAME_STATE_7_SITE_SELECT;

    mouse_show();

    GameManager_PlayerTeam = team;
    GameManager_ActiveTurnTeam = team;

    ResourceManager_GetSettings()->SetNumericValue("player_clan", UnitsManager_TeamInfo[team].team_clan);

    if (GameManager_IsMapInitialized) {
        GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, 4, 0, false);
        GameManager_ProcessTick(1);
    }

    mission_supplies->units.Clear();
    mission_supplies->cargos.Clear();

    do {
        GameManager_GameState = GAME_STATE_7_SITE_SELECT;

        auto clans = ResourceManager_GetClans();
        auto clan_id = ResourceManager_GetClanID(static_cast<TeamClanType>(UnitsManager_TeamInfo[team].team_clan));

        team_gold = ResourceManager_GetSettings()->GetNumericValue("start_gold");

        if (clans) {
            team_gold += clans->GetCredits(clan_id);
        }

        if (team_gold) {
            if (!GameManager_CargoSelection(team)) {
                return false;
            }

        } else {
            auto mission_manager = ResourceManager_GetMissionManager();

            if (mission_manager && mission_manager->GetGameRulesHandler()) {
                mission_supplies->team_gold = 0;
                UnitsManager_TeamInfo[team].stats_gold_spent_on_upgrades = 0;

                mission_supplies->units.Clear();
                mission_supplies->cargos.Clear();

                if (!mission_manager->GetGameRulesHandler()->GetMissionLoadout(team, clan_id, *mission_supplies)) {
                    return false;
                }
            }
        }

        if (!GameManager_IsMapInitialized) {
            GameManager_InitMap();
        }

        if (GameManager_HumanPlayerCount && !team_gold) {
            GameManager_DrawSelectSiteMessage(team);
        }

        UnitsManager_TeamMissionSupplies[team].proximity_alert_ack = 1;

        if (GameManager_SelectSite(team)) {
            MessageManager_MessageBox_IsActive = false;

            return true;
        }

    } while (GameManager_GameState != GAME_STATE_3_MAIN_MENU && GameManager_GameState != GAME_STATE_15_FATAL_ERROR &&
             team_gold);

    return false;
}

void GameManager_DrawSelectSiteMessage(uint16_t team) {
    SmartString string;
    const auto menu_team_names = menu_get_team_names();

    string = menu_team_names[team];
    string += ":\n";
    string += _(851c);

    MessageManager_DrawMessage(string.GetCStr(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL, true);
}

bool GameManager_SelectSite(uint16_t team) {
    int32_t proximity_alert_ack;
    bool flag;
    int32_t starting_position_x;
    int32_t starting_position_y;
    int32_t grid_x_overlap{0};
    int32_t grid_y_overlap{0};
    int32_t proximity_state;

    proximity_alert_ack = UnitsManager_TeamMissionSupplies[team].proximity_alert_ack;

    if (proximity_alert_ack == 1) {
        flag = true;

        MessageManager_DrawMessage(_(dfe1), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
        ResourceManager_GetSoundManager().PlayVoice(V_M278, V_F177);

    } else {
        flag = false;
    }

    while (proximity_alert_ack != 0 && proximity_alert_ack != 6) {
        MouseEvent::Clear();
        GameManager_GameState = GAME_STATE_7_SITE_SELECT;

        if (flag) {
            while (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
                GameManager_ProgressTurn();
            }
        }

        if (GameManager_GameState == GAME_STATE_14_EXIT_SITE_SELECT ||
            GameManager_GameState == GAME_STATE_3_MAIN_MENU || GameManager_GameState == GAME_STATE_15_FATAL_ERROR) {
            proximity_alert_ack = 6;
            break;
        }

        GameManager_GameState = GAME_STATE_7_SITE_SELECT;

        Cursor_SetCursor(CURSOR_HAND);

        starting_position_x = UnitsManager_TeamMissionSupplies[team].starting_position.x;
        starting_position_y = UnitsManager_TeamMissionSupplies[team].starting_position.y;

        if (flag && proximity_alert_ack == 2) {
            if (labs(starting_position_x - grid_x_overlap) <= 3 && labs(starting_position_y - grid_y_overlap) <= 3) {
                UnitsManager_TeamMissionSupplies[team].starting_position.x = grid_x_overlap;
                UnitsManager_TeamMissionSupplies[team].starting_position.y = grid_y_overlap;

                proximity_alert_ack = 4;

            } else {
                proximity_alert_ack = 1;
            }
        }

        if (proximity_alert_ack == 1 || proximity_alert_ack == 2 || proximity_alert_ack == 3) {
            GameManager_DrawProximityZones(starting_position_x, starting_position_y);
        }

        UnitsManager_TeamMissionSupplies[team].proximity_alert_ack = proximity_alert_ack;

        if (Remote_IsNetworkGame) {
            Remote_SendNetPacket_12(team);
            proximity_state = Remote_SiteSelectMenu();

        } else if (flag) {
            proximity_state = GameManager_UpdateProximityState(team);
        } else {
            proximity_state = proximity_alert_ack;
        }

        switch (proximity_state) {
            case 0:
            case 5:
            case 6: {
                flag = false;
                proximity_alert_ack = proximity_state;
            } break;

            case 2: {
                if (proximity_alert_ack == 4) {
                    flag = false;

                    if (!Remote_IsNetworkGame) {
                        proximity_alert_ack = 0;
                    }

                } else {
                    MessageManager_DrawMessage(_(5cb4), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

                    grid_x_overlap = starting_position_x;
                    grid_y_overlap = starting_position_y;

                    proximity_alert_ack = 2;
                    flag = true;
                }

            } break;

            case 3: {
                MessageManager_DrawMessage(_(3a97), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);

                proximity_alert_ack = 1;
                flag = true;
            } break;
        }
    }

    GameManager_SiteExclusionRadius = 0;
    GameManager_SiteProximityRadius = 0;
    GameManager_UpdateDrawBounds();

    return proximity_alert_ack == 0;
}

int32_t GameManager_UpdateProximityState(uint16_t team) {
    int32_t state;

    state = 0;

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (i != team && UnitsManager_TeamInfo[i].team_type == TEAM_TYPE_PLAYER) {
            switch (GameManager_CheckLandingZones(team, i)) {
                case 2: {
                    if (state == 0) {
                        state = 2;
                    }

                    if (UnitsManager_TeamMissionSupplies[i].proximity_alert_ack == 0 ||
                        UnitsManager_TeamMissionSupplies[i].proximity_alert_ack == 1) {
                        UnitsManager_TeamMissionSupplies[i].proximity_alert_ack = 2;
                    }

                } break;

                case 3: {
                    state = 3;
                    UnitsManager_TeamMissionSupplies[i].proximity_alert_ack = 3;

                } break;
            }
        }
    }

    return state;
}

int32_t GameManager_CheckLandingZones(uint16_t team1, uint16_t team2) {
    int32_t status;
    int32_t proximity_range;
    int32_t exclude_range;
    int32_t distance_x;
    int32_t distance_y;

    if (UnitsManager_TeamMissionSupplies[team2].units.GetCount()) {
        proximity_range = ResourceManager_GetSettings()->GetNumericValue("proximity_range");
        exclude_range = ResourceManager_GetSettings()->GetNumericValue("exclude_range");

        distance_x = labs(UnitsManager_TeamMissionSupplies[team1].starting_position.x -
                          UnitsManager_TeamMissionSupplies[team2].starting_position.x);

        distance_y = labs(UnitsManager_TeamMissionSupplies[team1].starting_position.y -
                          UnitsManager_TeamMissionSupplies[team2].starting_position.y);

        if (distance_x <= exclude_range && distance_y <= exclude_range) {
            status = 3;

        } else if (distance_x > proximity_range || distance_y > proximity_range ||
                   (UnitsManager_TeamMissionSupplies[team1].proximity_alert_ack == 4 &&
                    UnitsManager_TeamMissionSupplies[team2].proximity_alert_ack == 4)) {
            status = 0;

        } else {
            status = 2;
        }

    } else {
        status = 0;
    }

    return status;
}

void GameManager_InitMap() {
    mouse_hide();

    GameManager_LastZoomLevel = 0;
    Gfx_ZoomLevel = 0;

    GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, 4, 0, false);
    GameManager_ProcessTick(1);
    mouse_show();

    GameManager_IsMapInitialized = true;
}

void GameManager_SelectNextUnit(int32_t seek_direction) {
    UnitInfo* unit;

    GameManager_ManagePlayerAction();
    GameManager_UpdateDrawBounds();

    unit = Access_SeekNextUnit(GameManager_PlayerTeam, &*GameManager_SelectedUnit, seek_direction);

    if (!unit) {
        unit = GameManager_GetFirstRelevantUnit(GameManager_PlayerTeam);
    }

    if (unit) {
        if (!GameManager_IsInsideMapView(unit)) {
            GameManager_UpdateMainMapView(MAP_VIEW_CENTER, unit->grid_x, unit->grid_y);
        }

        GameManager_MenuUnitSelect(unit);

    } else {
        GameManager_MenuUnitSelect(nullptr);
    }
}

/* the start pixel that puts the map's last pixel on the window's last screen pixel */
int32_t GameManager_GetMapViewStartLimit(int32_t map_pixels, int32_t window_pixels, int32_t view_pixels) {
    int32_t limit = std::max(0, map_pixels - view_pixels);

    while (Gfx_ScaleInt32(map_pixels - 1) - Gfx_ScaleInt32(limit) >= window_pixels) {
        ++limit;
    }

    return limit;
}

/* the last map pixel from start that is drawn inside the window */
int32_t GameManager_GetMapViewEnd(int32_t start, int32_t map_pixels, int32_t window_pixels, int32_t view_pixels) {
    int32_t end = std::min(start + view_pixels, map_pixels) - 1;

    while (Gfx_ScaleInt32(end) - Gfx_ScaleInt32(start) >= window_pixels) {
        --end;
    }

    return end;
}

bool GameManager_UpdateMapDrawBounds(int32_t ulx, int32_t uly) {
    const int32_t map_width = ResourceManager_MapSize.x * GFX_MAP_TILE_SIZE;
    const int32_t map_height = ResourceManager_MapSize.y * GFX_MAP_TILE_SIZE;
    int32_t width_pixels;
    int32_t height_pixels;
    int32_t lrx;
    int32_t lry;
    bool result;

    width_pixels = (WindowManager_MapWidth * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;
    height_pixels = (WindowManager_MapHeight * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;

    if (ulx < 0) {
        ulx = 0;
    }

    if (uly < 0) {
        uly = 0;
    }

    while (((width_pixels * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) < WindowManager_MapWidth) {
        ++width_pixels;
    }

    while (((height_pixels * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) < WindowManager_MapHeight) {
        ++height_pixels;
    }

    ulx = std::min(ulx, GameManager_GetMapViewStartLimit(map_width, WindowManager_MapWidth, width_pixels));
    uly = std::min(uly, GameManager_GetMapViewStartLimit(map_height, WindowManager_MapHeight, height_pixels));

    lrx = GameManager_GetMapViewEnd(ulx, map_width, WindowManager_MapWidth, width_pixels);
    lry = GameManager_GetMapViewEnd(uly, map_height, WindowManager_MapHeight, height_pixels);

    if (ulx == GameManager_MapWindowDrawBounds.ulx && uly == GameManager_MapWindowDrawBounds.uly &&
        lrx == GameManager_MapWindowDrawBounds.lrx && lry == GameManager_MapWindowDrawBounds.lry) {
        result = false;

    } else {
        GameManager_MapWindowDrawBounds.ulx = ulx;
        GameManager_MapWindowDrawBounds.uly = uly;
        GameManager_MapWindowDrawBounds.lrx = lrx;
        GameManager_MapWindowDrawBounds.lry = lry;

        Gfx_MapWindowUlx = (GameManager_MapWindowDrawBounds.ulx * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;
        Gfx_MapWindowUly = (GameManager_MapWindowDrawBounds.uly * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

        GameManager_MapView.ulx = GameManager_MapWindowDrawBounds.ulx / GFX_MAP_TILE_SIZE;
        GameManager_MapView.uly = GameManager_MapWindowDrawBounds.uly / GFX_MAP_TILE_SIZE;
        GameManager_MapView.lrx = GameManager_MapWindowDrawBounds.lrx / GFX_MAP_TILE_SIZE;
        GameManager_MapView.lry = GameManager_MapWindowDrawBounds.lry / GFX_MAP_TILE_SIZE;

        result = true;
    }

    return result;
}

float GameManager_GetScrollRateLimit() { return GameManager_ScrollRateLimit; }

float GameManager_UpdateScrollRateLimit() {
    const uint64_t elapsed_time = timer_elapsed_time(GameManager_ScrollTimeStamp);
    const uint64_t time_limit = TIMER_FPS_TO_MS(Svga_GetScreenRefreshRate());

    GameManager_ScrollTimeStamp = timer_get();

    if (elapsed_time > time_limit * 1.5f) {
        GameManager_ScrollRateLimit = 1.5f;

    } else {
        GameManager_ScrollRateLimit = static_cast<float>(elapsed_time) / time_limit;
    }

    return GameManager_ScrollRateLimit;
}

/* moves the view so that its upper left corner is at the map pixel, as far as the map goes */
bool GameManager_MoveMainMapView(int32_t ulx, int32_t uly) {
    const auto last_map_view_ulx = GameManager_MapView.ulx;
    const auto last_map_view_uly = GameManager_MapView.uly;

    if (!GameManager_UpdateMapDrawBounds(ulx, uly)) {
        return false;
    }

    GameManager_MapViewCenter.x += GameManager_MapView.ulx - last_map_view_ulx;
    GameManager_MapViewCenter.y += GameManager_MapView.uly - last_map_view_uly;

    return true;
}

bool GameManager_ScrollMainMapView(int32_t& offset_x, int32_t& offset_y) {
    GameManager_ScrollRate += GameManager_GridStepLevel * GameManager_GetScrollRateLimit();
    const int32_t step_level = GameManager_ScrollRate;

    offset_x = offset_x * step_level + GameManager_MapWindowDrawBounds.ulx;
    offset_y = offset_y * step_level + GameManager_MapWindowDrawBounds.uly;

    GameManager_ScrollRate -= step_level;
    GameManager_GridStepOffset += step_level;

    return GameManager_MoveMainMapView(offset_x, offset_y);
}

bool GameManager_CenterMainMapView(int32_t ulx, int32_t uly) {
    ulx = std::min(ResourceManager_MapSize.x - 4, std::max(ulx, (WindowManager_MapWidth / GFX_MAP_TILE_SIZE) / 2));
    uly = std::min(ResourceManager_MapSize.y - 4, std::max(uly, (WindowManager_MapHeight / GFX_MAP_TILE_SIZE) / 2));

    if (GameManager_MapViewCenter.x == ulx && GameManager_MapViewCenter.y == uly) {
        return false;
    }

    GameManager_MapViewCenter.x = ulx;
    GameManager_MapViewCenter.y = uly;

    ulx = (GameManager_MapViewCenter.x * GFX_MAP_TILE_SIZE) + GFX_MAP_TILE_SIZE / 2;
    uly = (GameManager_MapViewCenter.y * GFX_MAP_TILE_SIZE) + GFX_MAP_TILE_SIZE / 2;

    ulx -= (((WindowManager_MapWidth * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) / 2);
    uly -= (((WindowManager_MapHeight * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) / 2);

    return GameManager_UpdateMapDrawBounds(ulx, uly);
}

bool GameManager_ZoomMainMapView(int32_t zoom_level, bool mode) {
    zoom_level = std::min(64, std::max(ResourceManager_MainmapZoomLimit, zoom_level));

    if ((Gfx_ZoomLevel == static_cast<uint32_t>(zoom_level)) && !mode) {
        return false;
    }

    Gfx_ZoomLevel = zoom_level;
    Gfx_MapScalingFactor = GFX_SCALE_NUMERATOR / Gfx_ZoomLevel;

    GameManager_UpdateZoomSlider();

    GameManager_QuickScroll = ResourceManager_GetSettings()->GetNumericValue("quick_scroll");

    if (GameManager_QuickScroll < 4) {
        GameManager_QuickScroll = 16;
        ResourceManager_GetSettings()->SetNumericValue("quick_scroll", GameManager_QuickScroll);
    }

    GameManager_QuickScroll = (Gfx_MapScalingFactor * GameManager_QuickScroll) / GFX_SCALE_DENOMINATOR;

    GameManager_GridStepLevel = GameManager_QuickScroll;
    GameManager_GridStepOffset = 0;

    const Point last_center{GameManager_MapViewCenter};

    GameManager_MapViewCenter.x = 0;
    GameManager_MapViewCenter.y = 0;

    return GameManager_CenterMainMapView(last_center.x, last_center.y);
}

void GameManager_UpdateZoomSlider() {
    if (GameManager_GameState != GAME_STATE_7_SITE_SELECT) {
        WindowInfo* window{WindowManager_GetWindow(WINDOW_ZOOM_SLIDER_WINDOW)};
        const int32_t width = (25 + 3) * WindowManager_GetScale();
        const int32_t offset =
            ((window->window.lrx - window->window.ulx - width) * (64 - Gfx_ZoomLevel)) / 60 + width / 2;

        WindowManager_LoadSimpleImage(ZOOMPNL1, window->window.ulx, window->window.uly, false);
        WindowManager_LoadSimpleImage(ZOOMPTR, offset + window->window.ulx, window->window.uly + 1, true);

        win_draw_rect(window->id, &window->window);
    }
}

void GameManager_UpdateMainMapView(int32_t mode, int32_t ulx, int32_t uly, bool flag) {
    GameManager_UpdateScrollRateLimit();

    switch (mode) {
        case MAP_VIEW_ZOOM: {
            if (!GameManager_ZoomMainMapView(ulx, flag)) {
                return;
            }
        } break;

        case MAP_VIEW_CENTER: {
            if (!GameManager_CenterMainMapView(ulx, uly)) {
                return;
            }
        } break;

        case MAP_VIEW_SCROLL: {
            if (!GameManager_ScrollMainMapView(ulx, uly)) {
                return;
            }
        } break;

        case MAP_VIEW_DRAG: {
            if (!GameManager_MoveMainMapView(GameManager_MapWindowDrawBounds.ulx + ulx,
                                             GameManager_MapWindowDrawBounds.uly + uly)) {
                return;
            }
        } break;
    }

    GameManager_UpdateGridCenterOffset(GameManager_DisplayButtonMinimap2x);
    GameManager_DeinitPopupButtons(false);
    GameManager_UpdateDrawBounds();

    if (GameManager_RenderState == 2) {
        GameManager_RenderEnable = true;
    }

    ResourceManager_GetSoundManager().UpdateSfxPosition();
}

/* With auto select, a unit of the player that can do nothing more this turn is done for the turn, and the next unit is
 * selected. Another team's unit only stays selected.
 */
void GameManager_AutoSelectNext(UnitInfo* unit) {
    if (!ResourceManager_GetSettings()->GetNumericValue("auto_select") || unit->team != GameManager_PlayerTeam ||
        GameManager_IsInteractable(unit)) {
        GameManager_EnableMainMenu(unit);

    } else {
        if (unit->GetOrder() == ORDER_AWAIT && !unit->IsDisabled()) {
            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_READY_TO_EXECUTE_ORDER);
        }

        GameManager_SelectNextUnit(1);
        GameManager_EnableMainMenu(nullptr);
        GameManager_MenuClickFindButton();
    }
}

Point GameManager_GetStartPositionMiningStation(uint16_t team) {
    TeamMissionSupplies* supplies = &UnitsManager_TeamMissionSupplies[team];
    const int32_t max_resources = ResourceManager_GetSettings()->GetNumericValue("max_resources");
    const int32_t minimum_fuel = (max_resources * 8 + 10) / 20;
    const int32_t minimum_materials = (max_resources * 12 + 10) / 20;
    Point point(supplies->starting_position);
    int16_t cargo_raw{0};
    int16_t cargo_fuel{0};
    int16_t cargo_gold{0};

    Survey_GetTotalResourcesInArea(point.x, point.y, 1, &cargo_raw, &cargo_gold, &cargo_fuel, true, team);

    if (!GameManager_IsValidStartingPosition(point.x, point.y) || cargo_raw < minimum_materials ||
        cargo_fuel < minimum_fuel) {
        for (int32_t range = 1; range < 10; ++range) {
            point.x = supplies->starting_position.x - range;
            point.y = supplies->starting_position.y + range;

            for (int32_t direction = 0; direction < 8; direction += 2) {
                for (int32_t i = 0; i < 2 * range; ++i) {
                    point += DIRECTION_OFFSETS[direction];

                    if (GameManager_IsValidStartingPosition(point.x, point.y)) {
                        Survey_GetTotalResourcesInArea(point.x, point.y, 1, &cargo_raw, &cargo_gold, &cargo_fuel, true,
                                                       team);
                        if (cargo_raw >= minimum_materials && cargo_fuel >= minimum_fuel) {
                            return point;
                        }
                    }
                }
            }
        }
    }

    SDL_assert(GameManager_IsValidStartingPosition(point.x, point.y));

    return point;
}

Point GameManager_GetStartingPositionPowerGenerator(Point point, uint16_t team) {
    point.x -= 1;
    point.y += 2;

    for (int32_t direction = 0; direction < 8; direction += 2) {
        for (int32_t i = 0; i < 2; ++i) {
            point += DIRECTION_OFFSETS[direction];

            if (Access_IsAccessible(POWGEN, team, point.x, point.y, AccessModifier_SameClassBlocks)) {
                return point;
            }
        }

        point += DIRECTION_OFFSETS[direction];
    }

    point.y -= 1;

    return point;
}

void GameManager_GameSetup(int32_t game_state) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    int32_t zoom_level;
    int32_t max_zoom_level;
    uint64_t timestamp;

    GameManager_InitUnitsAndGameState();

    if (Remote_IsNetworkGame) {
        if (game_state == GAME_STATE_6_GAME_SETUP) {
            Remote_SendNetPacket_Signal(REMOTE_PACKET_26, GameManager_PlayerTeam,
                                        UnitsManager_TeamInfo[GameManager_PlayerTeam].team_clan);
            ResourceManager_InitClanUnitValues(GameManager_PlayerTeam);
        }

        Randomizer_SetSeed(Remote_RngSeed);
    }

    Ai_Init();

    ResourceManager_GetPathsManager().Clear();

    if (game_state == GAME_STATE_6_GAME_SETUP) {
        const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

        GameManager_GameState = GAME_STATE_7_SITE_SELECT;

        if (!GameManager_InitGame()) {
            return;
        }

        MouseEvent::Clear();

        /* the intro's screen refresh runs no unit orders, so a game starts alike with or without it */
        GameManager_GameState = GAME_STATE_11_TURN_ACTIVE;

        if (mission_category == MISSION_CATEGORY_CUSTOM) {
            if (GameManager_PlayScenarioIntro) {
                Color* palette;

                GameManager_LandingSequence.DeleteButtons();
                palette = GameManager_MenuFadeOut(250);
                Movie_Play(DEMO1FLC);
                memcpy(WindowManager_ColorPalette, palette, PALETTE_STRIDE * PALETTE_SIZE);

                delete[] palette;

                WindowManager_LoadBigImage(FRAMEPIC, window, window->width, false, true, -1, -1, false, true);
                GameManager_ProcessTick(true);
                WindowManager_FadeIn(100);

                GameManager_PlayScenarioIntro = false;
            }
        }

        GameManager_LandingSequence.OpenPanel();

        zoom_level = 4;
        max_zoom_level = 64;

        if (ResourceManager_DisableEnhancedGraphics) {
            max_zoom_level = 32;
        }

        while (zoom_level <= max_zoom_level) {
            timestamp = timer_get();

            GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, zoom_level, 0, false);
            GameManager_ProcessTick(false);

            while ((timer_get() - timestamp) < TIMER_FPS_TO_MS(48)) {
                SDL_Delay(1);
            }

            zoom_level *= 2;
        }

    } else {
        const auto mission = ResourceManager_GetMissionManager()->GetMission();
        const auto mission_category = mission->GetCategory();
        const auto filepath = mission->GetMission();

        GameManager_GameState = GAME_STATE_10_LOAD_GAME;

        if (SaveLoad_Load(filepath, mission_category, !Remote_IsNetworkGame, Remote_IsNetworkGame)) {
            if (ResourceManager_GetMissionManager()->IsMissionStart()) {
                ResourceManager_GetMissionManager()->SetMissionStart(false);

                UnitsManager_RecountBuiltStatistics();
            }

            GameManager_UpdateDrawBounds();
            Access_UpdateVisibilityStatus(GameManager_AllVisible, false);

            /* an autoplay game that starts from a save: the human players become computer players */
            if (Autoplay_IsOn()) {
                Autoplay_AfterLoad();
            }

        } else {
            GameManager_GameState = GAME_STATE_3_MAIN_MENU;
            return;
        }

        GameManager_GameState = GAME_STATE_11_TURN_ACTIVE;

        GameManager_LandingSequence.OpenPanel();
        GameManager_UpdateHumanPlayerCount();
        GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, 4, 0, false);

        // a team that has lost all its units looks at the middle of the map
        const auto unit = GameManager_GetFirstRelevantUnit(GameManager_PlayerTeam);
        const Point center = unit ? Point(unit->grid_x, unit->grid_y)
                                  : Point(ResourceManager_MapSize.x / 2, ResourceManager_MapSize.y / 2);

        GameManager_UpdateMainMapView(MAP_VIEW_CENTER, center.x, center.y);
        GameManager_ProcessTick(true);
    }

    GameManager_GameState = GAME_STATE_8_IN_GAME;

    Access_UpdateVisibilityStatus(GameManager_AllVisible, game_state == GAME_STATE_6_GAME_SETUP);

    ResourceManager_GetSoundManager().PlayMusic(
        static_cast<ResourceID>(CustomMaps_GetWorldType(ResourceManager_GetSettings()->GetNumericValue("world")) +
                                SNOW_MSC),
        true);

    GameManager_MenuAnimateDisplayControls();
    GameManager_MenuInitDisplayControls();
    GameManager_DisableMainMenu();

    /* item 132: a new game starts with the display buttons and the zoom of the last one; a load restores them later, in
     * GameManager_UpdatePanelButtons() */
    if (game_state == GAME_STATE_6_GAME_SETUP && GameManager_IsDisplayMemoryOn()) {
        const DisplayMemoryState remembered = GameManager_GetRememberedDisplayState();

        GameManager_ApplyDisplayButtons(remembered.buttons);

        /* hot seat: one set for the machine, every human team of the new game starts with it */
        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER && team != GameManager_PlayerTeam) {
                CTInfo* const team_info = &UnitsManager_TeamInfo[team];

                team_info->display_button_survey = (remembered.buttons & DISPLAY_MEMORY_SURVEY) != 0;
                team_info->display_button_hits = (remembered.buttons & DISPLAY_MEMORY_HITS) != 0;
                team_info->display_button_scan = (remembered.buttons & DISPLAY_MEMORY_SCAN) != 0;
                team_info->display_button_status = (remembered.buttons & DISPLAY_MEMORY_STATUS) != 0;
                team_info->display_button_ammo = (remembered.buttons & DISPLAY_MEMORY_AMMO) != 0;
                team_info->display_button_grid = (remembered.buttons & DISPLAY_MEMORY_GRID) != 0;
                team_info->display_button_colors = (remembered.buttons & DISPLAY_MEMORY_COLORS) != 0;
                team_info->display_button_range = (remembered.buttons & DISPLAY_MEMORY_RANGE) != 0;
                team_info->display_button_paths = (remembered.buttons & DISPLAY_MEMORY_PATHS) != 0;
                team_info->display_button_minimap_2x = (remembered.buttons & DISPLAY_MEMORY_MINIMAP_2X) != 0;
                team_info->display_button_minimap_tnt = (remembered.buttons & DISPLAY_MEMORY_MINIMAP_TNT) != 0;
            }
        }

        if (remembered.zoom > 0) {
            GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, remembered.zoom, 0);
        }
    }

    GameManager_ArmDisplayMemory();

    GameManager_UpdateTurnTimer(false, GameManager_TurnTimerValue);
    GameManager_DrawMouseCoordinates(0, 0);

    mouse_hide();
    mouse_set_position(WindowManager_GetWidth(window) / 2, WindowManager_GetHeight(window) / 2);
    mouse_show();

    GameManager_LogGameStart();
}

/* Marks a new or loaded game in the AI log and starts its order log game and its game record.
 */
void GameManager_LogGameStart() {
    if (const World* world = ResourceManager_GetActiveWorld()) {
        const ResourceID res_id = world->GetResourceId();
        AILOG(log, "Game start on world {}, {}x{} map.",
              (res_id < RESOURCE_E) ? ResourceManager_GetResourceID(res_id) : "custom", world->GetMapSize().x,
              world->GetMapSize().y);
    }

    ORDER_LOG_GAME_START();

    /* not the demo of the main menu, it plays by itself */
    if (!GameManager_DemoMode) {
        GameRecord_GameStart();
    }
}

void GameManager_GameLoopCleanup() {
    /* the last state of the game, while its units are there (item 318) */
    GameRecord_GameEnd();

    /* the debug display of the attack history is off in the next game (item 165) */
    AutoHistory_ClearDisplay();

    /* the display buttons and the zoom of the game that ends (item 132) */
    GameManager_UpdateDisplayMemory();
    GameManager_FlushDisplayMemory();
    GameManager_IsDisplayMemoryArmed = false;

    ORDER_LOG_GAME_END();

    Remote_UpdatePauseTimer = false;
    GameManager_RequestMenuExit = false;
    GameManager_TurnTimerValue = 0;

    ResourceManager_GetSoundManager().FreeAllSamples();

    GameManager_DeinitPopupButtons(false);

    if (Remote_IsNetworkGame) {
        Remote_LeaveGame(GameManager_PlayerTeam, true);
    }

    GameManager_SelectedUnit = nullptr;

    GameManager_LandingSequence.ClosePanel();

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        UnitsManager_TeamInfo[team].heat_map.reset();
    }

    UnitsManager_GroundCoverUnits.Clear();
    UnitsManager_MobileLandSeaUnits.Clear();
    UnitsManager_ParticleUnits.Clear();
    UnitsManager_StationaryUnits.Clear();
    UnitsManager_MobileAirUnits.Clear();

    Hash_UnitHash.Clear();
    Hash_MapHash.Clear();

    GameManager_SelectedUnit = nullptr;
    GameManager_TempTape = nullptr;

    ResourceManager_CargoMap = nullptr;

    delete GameManager_TurnTimerImageNormal;
    GameManager_TurnTimerImageNormal = nullptr;

    delete GameManager_TurnTimerImageScaled;
    GameManager_TurnTimerImageScaled = nullptr;

    GameManager_MenuDeinitDisplayControls();
    ResourceManager_FreeResources();
}

void GameManager_UpdateProductions(uint16_t team, SmartList<UnitInfo>* units) {
    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        if ((*it).team == team) {
            (*it).UpdateProduction();
        }
    }
}

void GameManager_ResupplyUnits(uint16_t team, SmartList<UnitInfo>* units) {
    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        if ((*it).team == team && !(*it).IsDisabled()) {
            (*it).Resupply();
        }
    }
}

/* a change of what the team produces or consumes is decided but not carried out yet */
bool GameManager_IsEconomyOrderPending(uint16_t team) {
    SmartList<UnitInfo>* const unit_lists[] = {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits};
    bool result = false;

    for (uint32_t i = 0; i < std::size(unit_lists) && !result; ++i) {
        for (auto it = unit_lists[i]->Begin(), it_end = unit_lists[i]->End(); it != it_end && !result; ++it) {
            if ((*it).team == team) {
                const UnitOrderType order = (*it).GetOrder();
                const UnitOrderStateType state = (*it).GetOrderState();

                if (order == ORDER_BUILD) {
                    result = state == ORDER_STATE_INIT || state == ORDER_STATE_IN_PROGRESS ||
                             state == ORDER_STATE_IN_TRANSITION || state == ORDER_STATE_BUILD_CANCEL ||
                             state == ORDER_STATE_BUILD_ABORT;

                } else if (order == ORDER_POWER_ON || order == ORDER_POWER_OFF) {
                    result = state == ORDER_STATE_INIT;
                }
            }
        }
    }

    return result;
}

void GameManager_ManageEconomy(uint16_t team) {
    SDL_assert(!GameManager_IsEconomyOrderPending(team));

    UnitsManager_TeamInfo[team].team_units->OptimizeComplexes(team);

    UnitsManager_ProcessEconomyOrders(team);

    const auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();

    for (auto it = complexes.Begin(), it_end = complexes.End(); it != it_end; ++it) {
        Access_UpdateResourcesTotal(it->Get());
    }

    SDL_assert(!GameManager_IsEconomyOrderPending(team));

    /* item 184: collect stationary mining/storage production before mobile builders update */
    GameManager_UpdateProductions(team, &UnitsManager_StationaryUnits);

    /* item 342: what no store had room for */
    IdleCost_RecordLoss(team, GameManager_TurnCounter - 1);

    GameManager_UpdateProductions(team, &UnitsManager_MobileLandSeaUnits);
    GameManager_UpdateProductions(team, &UnitsManager_MobileAirUnits);

    GameManager_ResupplyUnits(team, &UnitsManager_MobileLandSeaUnits);
    GameManager_ResupplyUnits(team, &UnitsManager_StationaryUnits);
    GameManager_ResupplyUnits(team, &UnitsManager_MobileAirUnits);

    /* the spread after a finished level that waited for the end of the turn (item 209) */
    ResearchMenu_RespreadIfPending(team);

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        ResearchTopic* topic = &UnitsManager_TeamInfo[team].research_topics[i];

        if (topic->allocation && topic->turns_to_complete == 0) {
            ResearchMenu_UpdateResearchProgress(team, i, 0);
        }
    }
}

void GameManager_UpdateScoreGraph() {
    EconomyReport_RecordTurn(GameManager_TurnCounter);

    /* the turn overview compares the totals of this turn against the turn before (item 57) */
    TurnSummary_RecordTurn(GameManager_TurnCounter);

    GameRecord_EndTurn(GameManager_TurnCounter);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        memmove(&UnitsManager_TeamInfo[team].score_graph[0], &UnitsManager_TeamInfo[team].score_graph[1],
                sizeof(UnitsManager_TeamInfo[team].score_graph) - sizeof(int16_t));

        UnitsManager_TeamInfo[team]
            .score_graph[(sizeof(UnitsManager_TeamInfo[team].score_graph) - sizeof(int16_t)) / sizeof(int16_t)] =
            UnitsManager_TeamInfo[team].team_points;
    }
}

uint16_t GameManager_EvaluateWinner() {
    uint16_t result;

    if (ini_setting_victory_type == VICTORY_TYPE_SCORE) {
        uint16_t highest_team_points_team = 0;
        int64_t highest_team_points = -1;

        for (uint16_t i = 0; i < PLAYER_TEAM_MAX - 1; ++i) {
            if (UnitsManager_TeamInfo[i].team_type != TEAM_TYPE_NONE &&
                UnitsManager_TeamInfo[i].team_type != TEAM_TYPE_ELIMINATED &&
                UnitsManager_TeamInfo[i].team_points > highest_team_points) {
                highest_team_points = UnitsManager_TeamInfo[i].team_points;
                highest_team_points_team = i;
            }
        }

        result = highest_team_points_team;

    } else {
        result = 0;
    }

    return result;
}

void GameManager_AnnounceWinner(uint16_t team) {
    uint16_t winner;

    winner = GameManager_EvaluateWinner();

    /* teams 5 to 8 have the "team has taken the lead" voice when its recording is installed */
    if (winner != team) {
        TeamVoices_Play(winner, TEAM_VOICE_LEAD);
    }
}

void GameManager_DrawTurnCounter(int32_t turn_count) {
    char text[10];

    sprintf(text, "%i", turn_count);

    GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_TURN_COUNTER, text, 0xA2);
}

void GameManager_DrawTimer(char* text, int32_t color) {
    Rect bounds;
    WindowInfo window;
    Image* turn_timer_image;

    window.id = win_get_top_win(WindowManager_WindowWidth / 2, WindowManager_WindowHeight / 2);
    window.buffer = win_get_buf(window.id);
    window.window.ulx = 0;
    window.window.uly = 0;
    window.window.lrx = win_width(window.id) - 1;
    window.window.lry = win_height(window.id) - 1;
    window.width = win_width(window.id);

    if (window.width == 640) {
        bounds.ulx = 524;
        bounds.uly = 10;
        bounds.lrx = bounds.ulx + 62;
        bounds.lry = bounds.uly + 24;

        if (!GameManager_TurnTimerImageNormal) {
            GameManager_TurnTimerImageNormal =
                new (std::nothrow) Image(bounds.ulx, bounds.uly, bounds.lrx - bounds.ulx, bounds.lry - bounds.uly);
            GameManager_TurnTimerImageNormal->Copy(&window);
        }

        turn_timer_image = GameManager_TurnTimerImageNormal;

    } else {
        bounds.ulx = WindowManager_ScaleUlx(&window, 524);
        bounds.uly = WindowManager_ScaleUly(&window, 10);
        bounds.lrx = bounds.ulx + 62;
        bounds.lry = bounds.uly + 24;

        if (!GameManager_TurnTimerImageScaled) {
            GameManager_TurnTimerImageScaled =
                new (std::nothrow) Image(bounds.ulx, bounds.uly, bounds.lrx - bounds.ulx, bounds.lry - bounds.uly);
            GameManager_TurnTimerImageScaled->Copy(&window);
        }

        turn_timer_image = GameManager_TurnTimerImageScaled;
    }

    turn_timer_image->Write(&window);

    Text_SetFont(GNW_TEXT_FONT_5);

    Text_TextBox(window.buffer, window.width, text, bounds.ulx, bounds.uly, bounds.lrx - bounds.ulx,
                 bounds.lry - bounds.uly, color, true);

    win_draw_rect(window.id, &bounds);
}

void GameManager_DrawTurnTimer(int32_t turn_time, bool mode) {
    int32_t color;
    char text[32];

    if (turn_time <= 20) {
        if (GameManager_IsTurnTimerActive && GameManager_PlayerTeam == GameManager_ActiveTurnTeam) {
            if (turn_time == 20 && ResourceManager_GetSettings()->GetNumericValue("timer") > 20) {
                ResourceManager_GetSoundManager().PlayVoice(V_M272, V_F273);
            } else if (!UnitsManager_TeamInfo[GameManager_PlayerTeam].finished_turn &&
                       ResourceManager_GetSettings()->GetNumericValue("timer") > 20 && Remote_UpdatePauseTimer) {
                ResourceManager_GetSoundManager().PlayVoice(V_M275, V_F275);
            }

            GameManager_IsTurnTimerActive = false;
        }

        color = COLOR_RED;

    } else {
        color = 0xA2;
    }

    snprintf(text, sizeof(text), "%2.2i:%2.2i", turn_time / 60, turn_time % 60);

    if (mode) {
        GameManager_DrawTimer(text, color);

    } else {
        GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_TURN_TIMER, text, color);
    }
}

void GameManager_UpdateTurnTimer(bool mode, int32_t turn_time) {
    GameManager_TurnTimerValue = turn_time;
    if (GameManager_TurnTimerValue) {
        Remote_UpdatePauseTimer = mode;

        if (Remote_UpdatePauseTimer) {
            Remote_PauseTimeStamp = timer_get();
        }
    } else {
        Remote_UpdatePauseTimer = false;
    }

    GameManager_DrawTurnTimer(GameManager_TurnTimerValue);
    GameManager_RequestMenuExit = false;
}

void GameManager_DrawDisplayPanel(int32_t control_id, const char* text, int32_t color, int32_t ulx) {
    if (GameManager_DisplayControlsInitialized) {
        struct MenuDisplayControl* control = &GameManager_MenuDisplayControls[control_id];
        struct ImageSimpleHeader* image =
            reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(control->resource_id));

        buf_to_buf(&image->transparent_color, image->width, image->height, image->width, control->image->GetData(),
                   image->width);

        Text_SetFont(GNW_TEXT_FONT_5);

        Text_TextBox(control->image->GetData(), image->width, text, ulx, 0, image->width - ulx, image->height, color,
                     true);

        control->button->CopyUp(control->image->GetData());

        control->button->Disable();
        control->button->Enable();
    }
}

void GameManager_UpdateGuiControl(uint16_t team) {
    WindowInfo* window;
    char message[200];
    const auto menu_team_names = menu_get_team_names();

    GameManager_UpdateTurnTimer(false, 0);
    GameManager_MenuClickSurveyButton(false);
    GameManager_MenuClickStatusButton(false);
    GameManager_MenuClickColorsButton(false);
    GameManager_MenuClickHitsButton(false);
    GameManager_MenuClickAmmoButton(false);
    GameManager_MenuClickRangeButton(false);
    GameManager_MenuClickScanButton(false);
    GameManager_MenuClickGridButton(false);
    GameManager_MenuClickMinimap2xButton(false);
    GameManager_MenuClickMinimapTntButton(false);
    GameManager_MenuDeleteFlic();
    GameManager_FillOrRestoreWindow(WINDOW_CORNER_FLIC, COLOR_BLACK, true);
    GameManager_FillOrRestoreWindow(WINDOW_STAT_WINDOW, COLOR_BLACK, true);

    if (GameManager_SelectedUnit != nullptr) {
        ResourceManager_GetSoundManager().PlaySfx(&*GameManager_SelectedUnit, Unit::SFX_TYPE_INVALID);
    }

    GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, 4, 0);
    GameManager_ProcessTick(true);
    Access_UpdateMinimapFogOfWar(team, false, true);

    window = WindowManager_GetWindow(WINDOW_MINIMAP);

    const int32_t window_width{window->window.lrx - window->window.ulx + 1};
    const int32_t window_height{window->window.lry - window->window.uly + 1};

    if (ResourceManager_MapSize.x == window_width && ResourceManager_MapSize.y == window_height) {
        buf_to_buf(ResourceManager_MinimapFov, ResourceManager_MapSize.x, ResourceManager_MapSize.y,
                   ResourceManager_MapSize.x, window->buffer, window->width);

    } else {
        cscale(ResourceManager_MinimapFov, ResourceManager_MapSize.x, ResourceManager_MapSize.y,
               ResourceManager_MapSize.x, window->buffer, window_width, window_height, window->width);
    }

    win_draw_rect(window->id, &window->window);

    sprintf(message, _(c2eb), menu_team_names[team]);

    MessageManager_DrawMessage(message, MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL, true);

    GameManager_PlayerTeam = team;

    GameManager_UpdatePanelButtons(team);
}

uint16_t GameManager_GetCrc16(uint16_t data, uint16_t crc_checksum) {
    for (int32_t i = 0; i < 16; ++i) {
        if (crc_checksum & 0x8000) {
            crc_checksum = (crc_checksum << 1) ^ 0x1021u;
        } else {
            crc_checksum <<= 1;
        }
    }

    return crc_checksum ^ data;
}

uint16_t GameManager_GetUnitListChecksum(SmartList<UnitInfo>* units, uint16_t team, uint16_t crc_checksum) {
    if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE || team == PLAYER_TEAM_ALIEN) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).GetId() != UnitInfo::NO_ID && !((*it).flags & EXPLODING) && (*it).team == team) {
                crc_checksum = GameManager_GetCrc16((*it).team, crc_checksum);
                crc_checksum = GameManager_GetCrc16((*it).GetUnitType(), crc_checksum);
                crc_checksum = GameManager_GetCrc16((*it).unit_id, crc_checksum);
                crc_checksum = GameManager_GetCrc16((*it).grid_x, crc_checksum);
                crc_checksum = GameManager_GetCrc16((*it).grid_y, crc_checksum);
                crc_checksum = GameManager_GetCrc16((*it).hits, crc_checksum);

                if (!((*it).flags & STATIONARY)) {
                    crc_checksum = GameManager_GetCrc16((*it).speed, crc_checksum);
                }

                crc_checksum = GameManager_GetCrc16((*it).shots, crc_checksum);

                if (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType()) {
                    crc_checksum = GameManager_GetCrc16((*it).storage, crc_checksum);
                }

                crc_checksum = GameManager_GetCrc16((*it).ammo, crc_checksum);
            }
        }
    }

    return crc_checksum;
}

uint16_t GameManager_GetUnitsChecksum() {
    uint16_t crc_checksum = 0xFFFF;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        crc_checksum = GameManager_GetUnitListChecksum(&UnitsManager_GroundCoverUnits, team, crc_checksum);
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        crc_checksum = GameManager_GetUnitListChecksum(&UnitsManager_MobileLandSeaUnits, team, crc_checksum);
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        crc_checksum = GameManager_GetUnitListChecksum(&UnitsManager_StationaryUnits, team, crc_checksum);
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        crc_checksum = GameManager_GetUnitListChecksum(&UnitsManager_MobileAirUnits, team, crc_checksum);
    }

    return crc_checksum;
}

bool GameManager_CheckDesync() {
    bool result;

    if (Remote_IsNetworkGame) {
        uint16_t crc_checksum = GameManager_GetUnitsChecksum();

        /* every player plays by the same rules: a computer with other values shows up here as a desync instead of
         * playing a different game
         */
        for (const auto& field : NetworkRules_GetFields()) {
            crc_checksum = GameManager_GetCrc16(static_cast<uint16_t>(Rules_GetStateValue(field.key)), crc_checksum);
        }

        if (Remote_CheckDesync(GameManager_PlayerTeam, crc_checksum)) {
            result = true;

        } else {
            /* the values of this computer, to be compared with the log of the others */
            std::string rule_values;

            for (const auto& field : NetworkRules_GetFields()) {
                rule_values += std::format(" {}={}", field.key, Rules_GetStateValue(field.key));
            }

            SDL_Log("Desync: the rules of this computer:%s", rule_values.c_str());

            if (!GameManager_AutoSaveWritten) {
                /* without an auto-save of its own the game has nothing to restart from */
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;

                MessageManager_DrawMessage(_(df36), MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL);

            } else if (DesyncMenu_Menu()) {
                const auto mission = ResourceManager_GetMissionManager()->GetMission();
                const auto save_file_category = SaveLoad_GetSaveFileCategory(mission->GetCategory());

                /* the restart loads the auto-save, not the file the game was started or loaded from */
                if (!SaveLoad_LoadSlotMission(save_file_category, 10) ||
                    !GameManager_LoadGame(10, GameManager_MenuFadeOut())) {
                    GameManager_GameState = GAME_STATE_3_MAIN_MENU;

                    MessageManager_DrawMessage(_(df36), MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL);
                }

            } else {
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;
            }

            MouseEvent::Clear();

            result = false;
        }

    } else {
        result = true;
    }

    return result;
}

/* The autosave and a save that waited (SaveQueue) at the start of a turn, after the economy and the finished units of
 * the turn (GameManager_ProgressBuildState) and, in single player and hot seat games, before the computer players
 * begin their turn, so that the game that goes on and a load of the save start the turn alike.
 */
void GameManager_SaveAtTurnStart(uint16_t team, int32_t game_state, bool enable_autosave) {
    const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

    /* right after a load the units continue what they did when the game was saved */
    (void)UnitAudit_Run("turn start", game_state != GAME_STATE_10_LOAD_GAME);

    if (Autoplay_IsOn()) {
        Autoplay_AtTurnStartSave(game_state == GAME_STATE_10_LOAD_GAME);
    }

    /* a loaded game does not replace the last autosave with itself, the autosave and its backups keep the game that
     * was played before; network games keep the original autosave after a load, their desync recovery reloads it
     */
    const bool loaded = game_state == GAME_STATE_10_LOAD_GAME && !Remote_IsNetworkGame;

    if (enable_autosave && !loaded && mission_category != MISSION_CATEGORY_DEMO &&
        ResourceManager_GetSettings()->GetNumericValue("auto_save")) {
        char log_message[30];
        const auto file_name = SaveLoad_GetSaveFileName(SaveLoad_GetSaveFileCategory(mission_category), 10);

        snprintf(log_message, sizeof(log_message), _(263f), GameManager_TurnCounter);

        SaveLoadMenu_Save(file_name.c_str(), log_message, false, true, game_state != GAME_STATE_10_LOAD_GAME);

        GameManager_AutoSaveWritten = true;
    }

    /* after the autosave, both start the game that goes on from them with the same random numbers */
    GameRecord_TurnStart(game_state == GAME_STATE_10_LOAD_GAME);

    /* the start of a human player's turn (or of a turn of simultaneous moves) is a stable moment for a save that
     * waited, the computer players are done
     */
    if (GameManager_PlayMode == PLAY_MODE_SIMULTANEOUS_MOVES ||
        UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_COMPUTER) {
        SaveQueue_ProcessAtTurnStart();
    }
}

void GameManager_UpdateGui(uint16_t team, int32_t game_state, bool enable_autosave, bool begin_computer_turns) {
    int32_t ini_timer_setting;
    bool turn_start_saved{false};
    const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

    GameManager_ActiveTurnTeam = team;

    GameManager_EnableMainMenu(nullptr);

    if (game_state == GAME_STATE_10_LOAD_GAME) {
        ini_timer_setting = ResourceManager_GetSettings()->GetNumericValue("timer");
        GameManager_GameState = SaveLoadMenu_GameState;

        EventsPanel_AfterLoad();

        GameManager_UpdatePanelButtons(GameManager_PlayerTeam);
        GameManager_ArmDisplayMemory();

    } else {
        ini_timer_setting = ResourceManager_GetSettings()->GetNumericValue("timer");
        GameManager_GameState = GAME_STATE_11_TURN_ACTIVE;
    }

    if (ini_timer_setting == 0 && UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_COMPUTER) {
        ini_timer_setting = 45;
    }

    switch (UnitsManager_TeamInfo[team].team_type) {
        case TEAM_TYPE_ELIMINATED:
        case TEAM_TYPE_NONE: {
            GameManager_GameState = GAME_STATE_9_END_TURN;
            return;
        } break;

        case TEAM_TYPE_PLAYER: {
            GameManager_MenuClickEndTurnButton(true);

            if (GameManager_PlayerTeam != team) {
                if (GameManager_HumanPlayerCount) {
                    GameManager_UpdateGuiControl(team);
                }

                GameManager_PlayerTeam = team;

                Access_UpdateMinimapFogOfWar(team, GameManager_AllVisible);
            }

            if (game_state != GAME_STATE_10_LOAD_GAME) {
                if (ini_setting_victory_type == VICTORY_TYPE_DURATION &&
                    GameManager_TurnCounter == (ini_setting_victory_limit - 9)) {
                    DialogMenu_Menu(_(4556));
                }

                GameManager_ProgressBuildState(team);

                if (GameManager_SelectedUnit != nullptr) {
                    GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);

                } else if (GameManager_TurnCounter == 1) {
                    GameManager_SelectNextUnit(1);
                }
            }
        } break;

        case TEAM_TYPE_COMPUTER: {
            if (game_state != GAME_STATE_10_LOAD_GAME) {
                GameManager_ProgressBuildState(team);

                ini_timer_setting = ResourceManager_GetSettings()->GetNumericValue("endturn");

                if (ini_timer_setting < 45) {
                    ini_timer_setting = 45;
                }
            }

            /* saved before the computer player begins its turn, see GameManager_SaveAtTurnStart() */
            if (!turn_start_saved && !Remote_IsNetworkGame) {
                GameManager_SaveAtTurnStart(team, game_state, enable_autosave);

                turn_start_saved = true;
            }

            Ai_BeginTurn(team);

            GameManager_MenuClickEndTurnButton(0);
        } break;

        case TEAM_TYPE_REMOTE: {
            if (game_state != GAME_STATE_10_LOAD_GAME) {
                GameManager_ProgressBuildState(team);
            }
        } break;
    }

    GameManager_IsTurnTimerActive = true;

    GameManager_UpdateTurnTimer(true, ini_timer_setting);

    if (game_state == GAME_STATE_10_LOAD_GAME && mission_category == MISSION_CATEGORY_TRAINING &&
        GameManager_SelectedUnit != nullptr) {
        GameManager_DrawUnitStatusMessage(&*GameManager_SelectedUnit);
    }

    if (GameManager_CheckDesync()) {
        if (!turn_start_saved) {
            GameManager_SaveAtTurnStart(team, game_state, enable_autosave);
        }

        if (GameManager_ActiveTurnTeam == GameManager_PlayerTeam) {
            ResourceManager_GetSoundManager().PlayVoice(V_M053, V_F053);
        }
    }

    /* simultaneous moves in single player and hot seat games, see GameManager_TeamTurnConcurrent() */
    if (begin_computer_turns) {
        for (uint8_t computer_team = PLAYER_TEAM_RED; computer_team < PLAYER_TEAM_MAX - 1; ++computer_team) {
            if (computer_team != GameManager_PlayerTeam &&
                UnitsManager_TeamInfo[computer_team].team_type == TEAM_TYPE_COMPUTER) {
                Ai_BeginTurn(computer_team);
            }
        }
    }

    while (GameManager_GameState == GAME_STATE_8_IN_GAME) {
        GameManager_ProgressTurn();
    }
}

bool GameManager_AreTeamsFinishedTurn() {
    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE &&
            UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_ELIMINATED &&
            !UnitsManager_TeamInfo[team].finished_turn) {
            return false;
        }
    }

    return true;
}

bool GameManager_IsInsideMapView(UnitInfo* unit) {
    bool result;

    if (unit->flags & BUILDING) {
        if (unit->grid_x <= GameManager_MapView.lrx && unit->grid_y <= GameManager_MapView.lry &&
            unit->grid_x + 1 >= GameManager_MapView.ulx && unit->grid_y + 1 >= GameManager_MapView.uly) {
            result = true;

        } else {
            result = false;
        }

    } else if (unit->grid_x <= GameManager_MapView.lrx && unit->grid_y <= GameManager_MapView.lry &&
               unit->grid_x >= GameManager_MapView.ulx && unit->grid_y >= GameManager_MapView.uly) {
        result = true;

    } else {
        result = false;
    }

    return result;
}

bool GameManager_OptimizeProduction(uint16_t team, Complex* complex, bool is_player_team, bool mode) {
    bool result;

    if (complex->material >= 0 && complex->fuel >= 0 && complex->gold >= 0 && complex->power >= 0 &&
        complex->workers >= 0) {
        result = true;

    } else {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER) {
            is_player_team = false;
        }

        if (mode) {
            if (GameManager_SelectedUnit != nullptr && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER &&
                GameManager_SelectedUnit->GetComplex() == complex) {
                ProductionManager_OptimizeProduction(team, complex, &*GameManager_SelectedUnit, is_player_team);

            } else {
                ProductionManager_OptimizeProduction(team, complex, nullptr, is_player_team);
            }

            result = false;

        } else {
            result = false;
        }
    }

    return result;
}

/* The time the screen was drawn and the input processed last while the computer turns run fast. */
static uint64_t GameManager_FastTurnFrameTimestamp;

/* the left mouse button is held down on the minimap (item 210) */
static bool GameManager_IsMinimapHeld() {
    return GameManager_ActiveWindow == WINDOW_MINIMAP && (mouse_get_buttons() & MOUSE_LONG_PRESS_LEFT) != 0;
}

/* "slow_ai_in_view" (item 139) and "slow_ai_in_scan" (item 178): true while a unit of a computer player that the
 * player's team can see is moving or firing on the screen (or anywhere in the player's scan range when
 * "slow_ai_in_scan" is on, centering the map on it when none is already in view). Checked on every tick during fast
 * computer turns so a unit entering the view slows the turn down on its very first step rather than after crossing
 * several tiles during a throttle window; the answer stays true for 200 ms after the last acting unit so the gap
 * between two steps does not speed the turn up for a moment.
 */
static bool GameManager_IsComputerActionInView(bool slow_in_view, bool slow_in_scan) {
    constexpr uint32_t HOLD_MS = 200;
    static uint64_t seen_at = 0;
    static bool seen = false;
    static uint16_t last_scan_unit_id = 0;

    const auto is_acting = [](UnitInfo& unit) {
        if (unit.hits <= 0 || UnitsManager_TeamInfo[unit.team].team_type != TEAM_TYPE_COMPUTER) {
            return false;
        }

        const UnitOrderType order = unit.GetOrder();
        const UnitOrderStateType state = unit.GetOrderState();

        const bool is_acting_order =
            ((order == ORDER_MOVE || order == ORDER_MOVE_TO_UNIT || order == ORDER_MOVE_TO_ATTACK) &&
             (state == ORDER_STATE_IN_PROGRESS || state == ORDER_STATE_IN_TRANSITION ||
              state == ORDER_STATE_NEW_ORDER)) ||
            order == ORDER_FIRE;

        return is_acting_order && unit.IsVisibleToTeam(GameManager_PlayerTeam);
    };

    bool found_in_view = false;
    UnitInfo* scan_focus = nullptr;

    for (SmartList<UnitInfo>* units :
         {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end && !found_in_view; ++it) {
            if (!is_acting(*it)) {
                continue;
            }

            if (GameManager_IsInsideMapView(&*it)) {
                found_in_view = true;
            } else if (slow_in_scan && (scan_focus == nullptr || (*it).GetId() == last_scan_unit_id)) {
                scan_focus = &*it;
            }
        }
    }

    bool found = false;

    if (found_in_view) {
        found = slow_in_view || slow_in_scan;
    } else if (slow_in_scan && scan_focus != nullptr) {
        found = true;
        last_scan_unit_id = scan_focus->GetId();

        /* the left button held down on the minimap keeps the map where the player points until it is released (item
         * 210); the turn goes on as before
         */
        if (!GameManager_IsMinimapHeld()) {
            GameManager_UpdateMainMapView(MAP_VIEW_CENTER, scan_focus->grid_x, scan_focus->grid_y, true);
            GameManager_RenderEnable = true;
        }
    }

    if (found) {
        seen_at = timer_get();
    }

    seen = found || (seen && timer_elapsed_time(seen_at) < HOLD_MS);

    if (!seen) {
        last_scan_unit_id = 0;
    }

    return seen;
}

/* the turn phases in which the work of the game does not have to wait for the frame time ("fast_computer_turns", item
 * 66): every human player has ended the turn, in turn based games a computer player is on turn. Never while a human
 * player has their own turn (the human team has not finished its turn until the End Turn button or the turn timer ends
 * it), in network games (the ticks are synchronised there), in a demo, or outside of the turns (landing, loading).
 */
/* Quick own end-turn moves: with Fast on and the switch "fast_own_end_turn", the end of a human player's turn (the
 * attacks and moves the player's units still make after End Turn) runs fast too, see GameManager_IsFastComputerTurn.
 */
static bool GameManager_IsQuickOwnEndTurn() {
    if (GameManager_PlayMode != PLAY_MODE_TURN_BASED ||
        !ResourceManager_GetSettings()->GetNumericValue("fast_own_end_turn", 0)) {
        return false;
    }

    const auto& team = UnitsManager_TeamInfo[GameManager_ActiveTurnTeam];

    return team.team_type == TEAM_TYPE_PLAYER && team.finished_turn;
}

static bool GameManager_IsFastComputerTurnPhase() {
    if (Remote_IsNetworkGame || GameManager_DemoMode || Autoplay_IsOn() ||
        !ResourceManager_GetSettings()->GetNumericValue("fast_computer_turns", 1)) {
        return false;
    }

    if (GameManager_GameState != GAME_STATE_8_IN_GAME && GameManager_GameState != GAME_STATE_9_END_TURN &&
        GameManager_GameState != GAME_STATE_11_TURN_ACTIVE) {
        return false;
    }

    if (GameManager_PlayMode == PLAY_MODE_TURN_BASED) {
        return UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type == TEAM_TYPE_COMPUTER ||
               GameManager_IsQuickOwnEndTurn();
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER && !UnitsManager_TeamInfo[team].finished_turn) {
            return false;
        }
    }

    return true;
}

/* item 259: while Watch ("watch_ai") is on after the player clicks End Turn, pan the map to show the player's own
 * units and turrets attacking enemies (end-of-turn sentry shots, queued attack moves, and reaction fire) and keep
 * normal frame pacing while those shots and projectiles play out.
 */
static bool GameManager_WatchPlayerEndTurnAttack() {
    constexpr uint32_t HOLD_MS = 200;
    static uint64_t active_at = 0;
    static bool active = false;

    if (Remote_IsNetworkGame || GameManager_DemoMode || Autoplay_IsOn() || !AiButtons_IsWatchOn() ||
        !UnitsManager_TeamInfo[GameManager_PlayerTeam].finished_turn) {
        active = false;

        return false;
    }

    UnitInfo* firing = nullptr;
    UnitInfo* moving = nullptr;

    for (SmartList<UnitInfo>* units :
         {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            UnitInfo& unit = *it;

            if (unit.hits <= 0 || unit.team != GameManager_PlayerTeam) {
                continue;
            }

            const UnitOrderType order = unit.GetOrder();
            const UnitOrderStateType state = unit.GetOrderState();

            if (order == ORDER_FIRE && state != ORDER_STATE_ATTACK_PENDING) {
                firing = &unit;
                break;
            }

            if (!moving && order == ORDER_MOVE_TO_ATTACK &&
                (state == ORDER_STATE_IN_PROGRESS || state == ORDER_STATE_IN_TRANSITION)) {
                moving = &unit;
            }
        }

        if (firing) {
            break;
        }
    }

    bool projectile_in_flight = false;

    if (!firing) {
        for (auto it = UnitsManager_ParticleUnits.Begin(), it_end = UnitsManager_ParticleUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == GameManager_PlayerTeam &&
                (((*it).flags & MISSILE_UNIT) || (*it).GetOrder() == ORDER_EXPLODE)) {
                projectile_in_flight = true;
                break;
            }
        }
    }

    const bool found = firing != nullptr || projectile_in_flight || moving != nullptr;

    if (!GameManager_IsMinimapHeld()) {
        const auto in_view = [](int32_t gx, int32_t gy) {
            return gx >= GameManager_MapView.ulx && gx <= GameManager_MapView.lrx && gy >= GameManager_MapView.uly &&
                   gy <= GameManager_MapView.lry;
        };

        if (firing != nullptr) {
            const int32_t sx = firing->grid_x;
            const int32_t sy = firing->grid_y;
            const int32_t tx = firing->fire_on_grid_x;
            const int32_t ty = firing->fire_on_grid_y;
            const int32_t view_w = std::max(1, GameManager_MapView.lrx - GameManager_MapView.ulx + 1);
            const int32_t view_h = std::max(1, GameManager_MapView.lry - GameManager_MapView.uly + 1);
            const bool both_fit = std::abs(sx - tx) + 2 <= view_w && std::abs(sy - ty) + 2 <= view_h;

            if (both_fit) {
                if (!in_view(sx, sy) || !in_view(tx, ty)) {
                    GameManager_UpdateMainMapView(MAP_VIEW_CENTER, (sx + tx) / 2, (sy + ty) / 2, true);
                    GameManager_RenderEnable = true;
                }
            } else if (!in_view(tx, ty)) {
                GameManager_UpdateMainMapView(MAP_VIEW_CENTER, tx, ty, true);
                GameManager_RenderEnable = true;
            }
        } else if (!projectile_in_flight && moving != nullptr && !GameManager_IsInsideMapView(moving)) {
            GameManager_UpdateMainMapView(MAP_VIEW_CENTER, moving->grid_x, moving->grid_y, true);
            GameManager_RenderEnable = true;
        }
    }

    if (found) {
        active_at = timer_get();
    }

    active = found || (active && timer_elapsed_time(active_at) < HOLD_MS);

    return active;
}

/* A fast computer turn: the ticks do not wait for the frame time. With "slow_ai_in_view" (item 139) they do again
 * while a computer unit moves or fires where the player can see it, so that the player watches that move at the speed
 * of the game; the turn runs fast again as soon as no such unit is left.
 */
static bool GameManager_IsFastComputerTurn() {
    if (!GameManager_IsFastComputerTurnPhase()) {
        return false;
    }

    /* the player's own end-turn attacks play at normal speed for Watch, unless they are asked to be quick */
    if (GameManager_WatchPlayerEndTurnAttack() && !GameManager_IsQuickOwnEndTurn() &&
        !(GameManager_PlayMode != PLAY_MODE_TURN_BASED &&
          ResourceManager_GetSettings()->GetNumericValue("fast_own_end_turn", 0))) {
        return false;
    }

    /* the Watch button and key switch both off and on again (item 200) */
    const bool watch = AiButtons_IsWatchOn();
    const bool slow_in_view = watch && ResourceManager_GetSettings()->GetNumericValue("slow_ai_in_view", 1) != 0;
    const bool slow_in_scan = watch && ResourceManager_GetSettings()->GetNumericValue("slow_ai_in_scan", 0) != 0;

    if (!slow_in_view && !slow_in_scan) {
        return true;
    }

    return !GameManager_IsComputerActionInView(slow_in_view, slow_in_scan);
}

/* While the computer turns run fast the screen is drawn and the input processed once per frame of the normal speed. */
static bool GameManager_IsFastTurnFrameDue() {
    return timer_elapsed_time(GameManager_FastTurnFrameTimestamp) >= TIMER_FPS_TO_MS(24);
}

void GameManager_ProgressTurn() {
    /* the human team of a test game plays itself (its helpers), see Autoplay_ProcessHumanTeam() */
    if (Autoplay_IsOn()) {
        Autoplay_ProcessHumanTeam();
    }

    (void)GameManager_WatchPlayerEndTurnAttack();

    if (!GameManager_IsFastComputerTurn() || GameManager_IsFastTurnFrameDue()) {
        do {
            GameManager_Progress2 = true;
            GameManager_ProcessInput();
        } while (GameManager_Progress1 && GameManager_Progress2);
    }

    BuildWait_Process(GameManager_ProcessTick(false));

    SaveQueue_Process();
}

void GameManager_ResetRenderState() {
    if (GameManager_RenderState) {
        GameManager_UpdateDrawBounds();
    }

    GameManager_RenderState = 0;
    GameManager_RenderEnable = false;
    GameManager_DeinitPopupButtons(false);
    Checklist_ClosePanel();
    CycleFilter_ClosePanel();
    Behavior_ClosePanel();
    GameManager_ManagePlayerAction();
    MessageManager_ClearMessageBox();
}

bool GameManager_IsPopupMenuAvailable() {
    // the keys of the popup work where the popup opens
    if (GameManager_SelectedUnit == nullptr ||
        UnitsManager_TeamInfo[GameManager_SelectedUnit->team].team_type != TEAM_TYPE_PLAYER ||
        !GameManager_IsPopupAdmitted(&*GameManager_SelectedUnit) || GameManager_GameState == GAME_STATE_7_SITE_SELECT ||
        QuickBuild_MenuActive) {
        return false;
    }

    return true;
}

bool GameManager_ProcessPopupMenuInput(int32_t key) {
    if (key > 255 || key < 0 || !GameManager_IsPopupMenuAvailable()) {
        return false;
    }

    {
        bool flag;
        bool result;

        flag = false;

        if (GameManager_PopupButtons.popup_count == 0) {
            flag = true;

            UnitsManager_InitPopup(&*GameManager_SelectedUnit, &GameManager_PopupButtons);
        }

        if (GameManager_PopupButtons.popup_count) {
            int32_t button_index;

            key = toupper(key);

            for (button_index = 0; button_index < GameManager_PopupButtons.popup_count; ++button_index) {
                if (toupper(GameManager_PopupButtons.position[button_index]) == key) {
                    break;
                }

                if (toupper(GameManager_PopupButtons.caption[button_index][0]) == key) {
                    break;
                }
            }

            result = button_index < GameManager_PopupButtons.popup_count;

            if (flag) {
                GameManager_PopupButtons.popup_count = 0;
            }

            if (result) {
                ResourceManager_GetSoundManager().PlaySfx(KCARG0);
                GameManager_PopupButtons.r_func[button_index](
                    0, reinterpret_cast<intptr_t>(GameManager_SelectedUnit.Get()));
            }

        } else {
            result = false;
        }

        return result;
    }
}

void GameManager_PunishCheater() {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetOrder() == ORDER_EXPLODE) {
            return;
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetOrder() == ORDER_EXPLODE) {
            return;
        }
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetOrder() == ORDER_EXPLODE) {
            return;
        }
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == GameManager_CheaterTeam &&
            OrderGate_AdmitRequest(it->Get(), ORDER_REQUEST_DEATH, ORDER_EXPLODE, ORDER_STATE_EXPLODE)) {
            (*it).FollowUnit();
            UnitsManager_SetNewOrder(it->Get(), ORDER_REQUEST_DEATH, ORDER_EXPLODE, ORDER_STATE_EXPLODE);
            return;
        }
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == GameManager_CheaterTeam &&
            OrderGate_AdmitRequest(it->Get(), ORDER_REQUEST_DEATH, ORDER_EXPLODE, ORDER_STATE_EXPLODE)) {
            (*it).FollowUnit();
            UnitsManager_SetNewOrder(it->Get(), ORDER_REQUEST_DEATH, ORDER_EXPLODE, ORDER_STATE_EXPLODE);
            return;
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == GameManager_CheaterTeam &&
            OrderGate_AdmitRequest(it->Get(), ORDER_REQUEST_DEATH, ORDER_EXPLODE, ORDER_STATE_EXPLODE)) {
            (*it).FollowUnit();
            UnitsManager_SetNewOrder(it->Get(), ORDER_REQUEST_DEATH, ORDER_EXPLODE, ORDER_STATE_EXPLODE);
            return;
        }
    }

    GameManager_IsCheater = false;
}

void GameManager_ProcessCheatCodes() {
    int32_t cheat_index;
    bool is_multiplayer_game;

    for (cheat_index = 0; cheat_index < CHEAT_CODE_COUNT; ++cheat_index) {
        if (GameManager_TextInput.IsEqual(GameManager_CheatCodes[cheat_index])) {
            break;
        }
    }

    if (cheat_index >= CHEAT_CODE_COUNT) {
        return;
    }

    is_multiplayer_game = Remote_IsNetworkGame;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER && team != GameManager_PlayerTeam) {
            is_multiplayer_game = true;
        }
    }

    if (is_multiplayer_game) {
        if (Remote_IsNetworkGame && GameManager_PlayMode != PLAY_MODE_TURN_BASED) {
            MessageManager_DrawMessage(_(f47b), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);

        } else {
            MessageManager_DrawMessage(_(abd7), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);
            GameManager_IsCheater = true;
            GameManager_CheaterTeam = GameManager_PlayerTeam;
        }

    } else if (!GameManager_IsCheater) {
        switch (cheat_index) {
            case CHEAT_CODE_MAXSPY: {
                GameManager_MaxSpy = !GameManager_MaxSpy;

                GameManager_UpdateDrawBounds();

                if (GameManager_SelectedUnit != nullptr) {
                    GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);
                }
            } break;

            case CHEAT_CODE_MAXSURVEY: {
                GameManager_MaxSurvey = !GameManager_MaxSurvey;

                GameManager_MenuClickSurveyButton(true);
            } break;

            case CHEAT_CODE_MAXSTORAGE: {
                for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == GameManager_PlayerTeam &&
                        ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() >=
                            Unit::CargoType::CARGO_TYPE_RAW &&
                        ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() <=
                            Unit::CargoType::CARGO_TYPE_GOLD) {
                        (*it).storage = (*it).GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
                    }
                }

                for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == GameManager_PlayerTeam &&
                        ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() >=
                            Unit::CargoType::CARGO_TYPE_RAW &&
                        ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() <=
                            Unit::CargoType::CARGO_TYPE_GOLD) {
                        (*it).storage = (*it).GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
                    }
                }

                GameManager_MenuUnitSelect(&*GameManager_SelectedUnit);
            } break;

            case CHEAT_CODE_MAXAMMO: {
                for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == GameManager_PlayerTeam) {
                        (*it).ammo = (*it).GetBaseValues()->GetAttribute(ATTRIB_AMMO);
                    }
                }

                for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == GameManager_PlayerTeam) {
                        (*it).ammo = (*it).GetBaseValues()->GetAttribute(ATTRIB_AMMO);
                    }
                }

                for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == GameManager_PlayerTeam) {
                        (*it).ammo = (*it).GetBaseValues()->GetAttribute(ATTRIB_AMMO);
                    }
                }

                GameManager_MenuUnitSelect(&*GameManager_SelectedUnit);
            } break;

            case CHEAT_CODE_MAXSUPER: {
                if (GameManager_SelectedUnit != nullptr) {
                    SmartPointer<UnitValues> unit_values(GameManager_SelectedUnit->GetBaseValues());
                    SmartPointer<UnitValues> new_unit_values(new (std::nothrow) UnitValues(*unit_values));
                    UnitValues* selected_unit_values;

                    selected_unit_values =
                        UnitsManager_TeamInfo[GameManager_SelectedUnit->team].team_units->GetBaseUnitValues(
                            GameManager_SelectedUnit->GetUnitType());

                    do {
                        new_unit_values->UpdateVersion();
                        new_unit_values->MarkAsInUse();
                    } while (new_unit_values->GetVersion() < 30);

                    if (new_unit_values->GetAttribute(ATTRIB_ATTACK) <
                        2 * selected_unit_values->GetAttribute(ATTRIB_ATTACK)) {
                        new_unit_values->SetAttribute(ATTRIB_ATTACK,
                                                      2 * selected_unit_values->GetAttribute(ATTRIB_ATTACK));
                    }

                    if (new_unit_values->GetAttribute(ATTRIB_ARMOR) <
                        2 * selected_unit_values->GetAttribute(ATTRIB_ARMOR)) {
                        new_unit_values->SetAttribute(ATTRIB_ARMOR,
                                                      2 * selected_unit_values->GetAttribute(ATTRIB_ARMOR));
                    }

                    if (new_unit_values->GetAttribute(ATTRIB_HITS) <
                        2 * selected_unit_values->GetAttribute(ATTRIB_HITS)) {
                        new_unit_values->SetAttribute(
                            ATTRIB_HITS, std::min(2 * selected_unit_values->GetAttribute(ATTRIB_HITS), UINT16_MAX));
                    }

                    if (new_unit_values->GetAttribute(ATTRIB_SCAN) <
                        2 * selected_unit_values->GetAttribute(ATTRIB_SCAN)) {
                        new_unit_values->SetAttribute(ATTRIB_SCAN, 2 * selected_unit_values->GetAttribute(ATTRIB_SCAN));
                    }

                    if (new_unit_values->GetAttribute(ATTRIB_RANGE) <
                        2 * selected_unit_values->GetAttribute(ATTRIB_RANGE)) {
                        new_unit_values->SetAttribute(ATTRIB_RANGE,
                                                      2 * selected_unit_values->GetAttribute(ATTRIB_RANGE));
                    }

                    if (new_unit_values->GetAttribute(ATTRIB_SPEED) <
                        2 * selected_unit_values->GetAttribute(ATTRIB_SPEED)) {
                        new_unit_values->SetAttribute(
                            ATTRIB_SPEED, std::min(2 * selected_unit_values->GetAttribute(ATTRIB_SPEED), UINT16_MAX));
                    }

                    if (new_unit_values->GetAttribute(ATTRIB_ROUNDS) <
                        2 * selected_unit_values->GetAttribute(ATTRIB_ROUNDS)) {
                        new_unit_values->SetAttribute(ATTRIB_ROUNDS,
                                                      2 * selected_unit_values->GetAttribute(ATTRIB_ROUNDS));
                    }

                    GameManager_SelectedUnit->hits = new_unit_values->GetAttribute(ATTRIB_HITS);

                    if (unit_values->GetAttribute(ATTRIB_ATTACK) != new_unit_values->GetAttribute(ATTRIB_ATTACK) ||
                        unit_values->GetAttribute(ATTRIB_ARMOR) != new_unit_values->GetAttribute(ATTRIB_ARMOR) ||
                        unit_values->GetAttribute(ATTRIB_HITS) != new_unit_values->GetAttribute(ATTRIB_HITS) ||
                        unit_values->GetAttribute(ATTRIB_SCAN) != new_unit_values->GetAttribute(ATTRIB_SCAN) ||
                        unit_values->GetAttribute(ATTRIB_RANGE) != new_unit_values->GetAttribute(ATTRIB_RANGE) ||
                        unit_values->GetAttribute(ATTRIB_SPEED) != new_unit_values->GetAttribute(ATTRIB_SPEED) ||
                        unit_values->GetAttribute(ATTRIB_ROUNDS) != new_unit_values->GetAttribute(ATTRIB_ROUNDS)) {
                        SmartPointer<UnitInfo> new_unit = GameManager_SelectedUnit->MakeCopy();

                        GameManager_SelectedUnit->SetBaseValues(&*new_unit_values);

                        DrawMap_InvalidateUpgradeMarkers();

                        Access_UpdateMapStatus(&*GameManager_SelectedUnit, true);
                        Access_UpdateMapStatus(&*new_unit, false);

                        GameManager_RenderMinimapDisplay = true;

                        GameManager_MenuUnitSelect(&*GameManager_SelectedUnit);

                        if (unit_values->GetAttribute(ATTRIB_SCAN) != new_unit_values->GetAttribute(ATTRIB_SCAN) ||
                            unit_values->GetAttribute(ATTRIB_RANGE) != new_unit_values->GetAttribute(ATTRIB_RANGE)) {
                            int32_t radius = std::max(new_unit_values->GetAttribute(ATTRIB_SCAN),
                                                      new_unit_values->GetAttribute(ATTRIB_RANGE)) *
                                             GFX_MAP_TILE_SIZE;
                            Rect bounds;
                            int32_t unit_size;

                            if (GameManager_SelectedUnit->flags & BUILDING) {
                                unit_size = GFX_MAP_TILE_SIZE;

                            } else {
                                unit_size = GFX_MAP_TILE_SIZE / 2;
                            }

                            bounds.ulx = (GameManager_SelectedUnit->grid_x * GFX_MAP_TILE_SIZE) + unit_size;
                            bounds.uly = (GameManager_SelectedUnit->grid_y * GFX_MAP_TILE_SIZE) + unit_size;

                            bounds.lrx = bounds.ulx + radius + 1;
                            bounds.lry = bounds.uly + radius + 1;
                            bounds.ulx -= radius + 1;
                            bounds.uly -= radius + 1;

                            GameManager_AddDrawBounds(&bounds);
                        }
                    }
                }
            } break;
        }
    }
}

void GameManager_InitUnitsAndGameState() {
    GameManager_IsCheater = false;

    ResourceManager_FreeResources();
    WindowManager_ScaleResources();
    WindowManager_LoadPalette(FRAMEPIC);

    UnitsManager_InitPopupMenus();

    /* teams with a random clan draw it here, before the seed of the game is set below: a test game (autoplay) draws
     * them from its own seed too, so that the same seed plays the same game */
    if (Autoplay_IsOn()) {
        Randomizer_SetSeed(Autoplay_GetSeed());
    }

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX; ++i) {
        ResourceManager_InitClanUnitValues(i);
    }

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        GameManager_MultiChatTargets[i] = 1;
    }

    for (uint32_t i = 0; i < sizeof(GameManager_MenuItems) / sizeof(struct MenuGuiItem); ++i) {
        GameManager_MenuItems[i].disabled = false;
    }

    if (Remote_IsNetworkGame) {
        Randomizer_SetSeed(time(nullptr));
    } else {
        Remote_RngSeed = Autoplay_IsOn() ? Autoplay_GetSeed() : time(nullptr);
        Randomizer_SetSeed(Remote_RngSeed);
    }

    Gfx_MapBrightness = 0xFF;
    Remote_UpdatePauseTimer = 0;

    GameManager_DisableMapRendering = false;

    GameManager_DisplayButtonLock = false;
    GameManager_DisplayButtonScan = false;
    GameManager_DisplayButtonRange = false;
    GameManager_DisplayButtonGrid = false;
    GameManager_DisplayButtonSurvey = false;
    GameManager_DisplayButtonStatus = false;
    GameManager_DisplayButtonColors = false;
    GameManager_DisplayButtonHits = false;
    GameManager_DisplayButtonAmmo = false;
    GameManager_DisplayButtonPaths = false;
    GameManager_DisplayButtonMinimap2x = false;
    GameManager_DisplayButtonMinimapTnt = false;

    /* the display buttons are reset by a new game and a load, then set again (item 132): nothing is remembered from
     * what is reset here */
    GameManager_IsDisplayMemoryArmed = false;
    DisplayMemory_ClearPending();

    TacticalOverlay_Init();

    GameManager_HumanPlayerCount = 0;
    GameManager_RequestMenuExit = false;

    GameManager_SiteSelectReleaseEvent = false;
    GameManager_WrapUpGame = false;
    GameManager_IsTurnTimerActive = true;
    GameManager_RenderState = 0;
    GameManager_RenderEnable = false;
    MessageManager_MessageBox_IsActive = false;
    GameManager_PlayFlic = false;
    GameManager_Progress1 = false;

    GameManager_MaxSurvey = false;
    GameManager_MaxSpy = false;

    QuickBuild_MenuActive = false;

    GameManager_AllVisible = ResourceManager_GetSettings()->GetNumericValue("all_visible");
    GameManager_RealTime = ResourceManager_GetSettings()->GetNumericValue("real_time");
    GameManager_PlayMode = ResourceManager_GetSettings()->GetNumericValue("play_mode");
    GameManager_FastMovement = ResourceManager_GetSettings()->GetNumericValue("fast_movement");

#if !defined(NDEBUG)
    GameManager_TimerMode = ResourceManager_GetSettings()->GetNumericValue("timer_mode");
#endif /* !defined(NDEBUG) */

    GameManager_ArrowKeyFlags = 0;

    GameManager_TurnCounter = 1;

    GameManager_MapViewCenter.x = 0;
    GameManager_MapViewCenter.y = 0;

    GameManager_SelectedUnit = nullptr;

    GameManager_PopupButtons.popup_count = 0;

    GameManager_TurnTimerImageNormal = nullptr;
    GameManager_TurnTimerImageScaled = nullptr;
    GameManager_TurnTimerValue = 0;

    GameManager_SpottedEnemyPosition.x = -1;
    GameManager_SpottedEnemyPosition.y = -1;

    GameManager_LockedUnits.Clear();

    SaveLoadMenu_SaveSlot = 10;
}

bool GameManager_InitGame() {
    GameManager_IsMapInitialized = false;

    /* a save that waited belongs to the game before */
    SaveQueue_Cancel();

    if (Remote_IsNetworkGame) {
        Randomizer_SetSeed(time(nullptr));
    } else {
        ResourceManager_InitTeamInfo();
    }

    ResourceManager_InitInGameAssets(ResourceManager_GetSettings()->GetNumericValue("world"));

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        UnitsManager_TeamInfo[i].team_type =
            ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[i]);

        if (UnitsManager_TeamInfo[i].team_type != TEAM_TYPE_REMOTE) {
            UnitsManager_TeamInfo[i].enemy_halt = ResourceManager_GetSettings()->GetNumericValue("enemy_halt") != 0;
        }

        ResourceManager_InitHeatMaps(i);
    }

    ResourceManager_InitHeatMaps(PLAYER_TEAM_ALIEN);
    UnitsManager_InitDelayedReactionsTeam();
    GameManager_UpdateHumanPlayerCount();

    GameManager_PlayerTeam = PLAYER_TEAM_ALIEN;

    for (int32_t i = PLAYER_TEAM_MAX - 1; i >= PLAYER_TEAM_RED; --i) {
        if (UnitsManager_TeamInfo[i].team_type == TEAM_TYPE_PLAYER && !GameManager_PlayerMissionSetup(i)) {
            return false;
        }
    }

    if (GameManager_HumanPlayerCount && !GameManager_HandleProximityOverlaps()) {
        return false;
    }

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (UnitsManager_TeamInfo[i].team_type == TEAM_TYPE_COMPUTER) {
            if (GameManager_PlayerTeam == PLAYER_TEAM_ALIEN) {
                GameManager_PlayerTeam = i;
            }

            if (!GameManager_IsMapInitialized) {
                GameManager_InitMap();
            }

            /* "choose_computer_sites": the player picks where this computer team lands */
            if (Ai_IsCustomGameSetup() && ResourceManager_GetSettings()->GetNumericValue("choose_computer_sites") &&
                GameManager_PlayerTeam < PLAYER_TEAM_ALIEN &&
                UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_PLAYER) {
                if (GameManager_SelectComputerSite(i) == COMPUTER_SITE_ABORT) {
                    return false;
                }
            }

            if (Ai_SetupStrategy(i)) {
                if (Remote_IsNetworkGame) {
                    Remote_SendNetPacket_12(i);
                }
            }
        }
    }

    GameManager_PopulateMapWithResources();
    GameManager_PopulateMapWithAlienUnits(ResourceManager_GetSettings()->GetNumericValue("alien_seperation"),
                                          ResourceManager_GetSettings()->GetNumericValue("alien_unit_value"));

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (UnitsManager_TeamInfo[i].team_type != TEAM_TYPE_NONE) {
            if (!GameManager_IsMapInitialized) {
                GameManager_InitMap();
            }

            GameManager_ProcessTeamMissionSupplyUnits(i);
        }
    }

    GameManager_MapViewCenter = UnitsManager_TeamMissionSupplies[GameManager_PlayerTeam].starting_position;
    UnitsManager_TeamInfo[GameManager_PlayerTeam].camera_position = GameManager_MapViewCenter;

    return true;
}

Color* GameManager_MenuFadeOut(int32_t time_limit) {
    Color* palette;

    palette = new (std::nothrow) Color[PALETTE_STRIDE * PALETTE_SIZE];
    memcpy(palette, WindowManager_ColorPalette, PALETTE_STRIDE * PALETTE_SIZE);
    GameManager_MenuDeinitDisplayControls();
    WindowManager_FadeOut(time_limit);
    GameManager_FillOrRestoreWindow(WINDOW_MAIN_WINDOW, COLOR_BLACK, true);

    return palette;
}

void GameManager_InitLandingSequenceMenu(bool enable_controls) { GameManager_LandingSequence.Init(enable_controls); }

UnitInfo* GameManager_GetFirstRelevantUnit(uint16_t team) {
    UnitInfo* unit;

    unit = Access_GetFirstMiningStation(team);

    if (!unit) {
        unit = Access_GetFirstActiveUnit(GameManager_PlayerTeam, UnitsManager_MobileLandSeaUnits);
    }

    if (!unit) {
        unit = Access_GetFirstActiveUnit(GameManager_PlayerTeam, UnitsManager_MobileAirUnits);
    }

    if (!unit) {
        unit = Access_GetFirstActiveUnit(GameManager_PlayerTeam, UnitsManager_StationaryUnits);
    }

    return unit;
}

bool GameManager_IsUnitNextToPosition(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    return Access_IsNextToUnit(unit, grid_x, grid_y);
}

bool GameManager_IsInteractable(UnitInfo* unit) {
    bool result;

    if (unit->IsOnSentry() || unit->GetOrder() == ORDER_IDLE || unit->IsDisabled() ||
        unit->GetOrder() == ORDER_EXPLODE || unit->GetOrderState() == ORDER_STATE_DESTROY ||
        unit->GetOrderState() == ORDER_STATE_READY_TO_EXECUTE_ORDER) {
        result = false;

    } else if (unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_CLEAR) {
        result = unit->GetOrderState() == ORDER_STATE_SELECT_SITE;

    } else if (unit->speed) {
        result = true;

    } else {
        ResourceID unit_type = unit->GetUnitType();
        int16_t grid_x = unit->grid_x;
        int16_t grid_y = unit->grid_y;
        SmartPointer<UnitValues> unit_values(unit->GetBaseValues());

        if (unit->shots > 0 && Access_FindReachableSpot(unit_type, unit, &grid_x, &grid_y,
                                                        unit_values->GetAttribute(ATTRIB_RANGE), 0, 1)) {
            result = true;

        } else if ((unit_type == SPLYTRCK || unit_type == CARGOSHP || unit_type == FUELTRCK || unit_type == GOLDTRCK ||
                    unit_type == REPAIR) &&
                   unit->storage && GameManager_IsUnitNextToPosition(unit, grid_x, grid_y)) {
            result = true;

        } else {
            result = false;
        }
    }

    return result;
}

void GameManager_UpdateHumanPlayerCount() {
    GameManager_HumanPlayerCount = 0;

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (UnitsManager_TeamInfo[i].team_type == TEAM_TYPE_PLAYER) {
            ++GameManager_HumanPlayerCount;
        }
    }

    if (GameManager_HumanPlayerCount > 1) {
        GameManager_PlayMode = PLAY_MODE_TURN_BASED;

    } else {
        GameManager_HumanPlayerCount = 0;
    }
}

void GameManager_MenuAnimateDisplayControls() {
    WindowInfo* top_window;
    WindowInfo* bottom_window;
    uint64_t time_stamp;

    top_window = WindowManager_GetWindow(WINDOW_TOP_INSTRUMENTS_WINDOW);
    bottom_window = WindowManager_GetWindow(WINDOW_BOTTOM_INSTRUMENTS_WINDOW);

    for (int32_t i = 0; i < 5; ++i) {
        time_stamp = timer_get();
        WindowManager_LoadSimpleImage(static_cast<ResourceID>(PNLSEQ_1 + i), top_window->window.ulx,
                                      top_window->window.uly, true);
        win_draw_rect(top_window->id, &top_window->window);

        if (static_cast<ResourceID>(BPNLSQ_1 + i) <= BPNLSQ_4) {
            WindowManager_LoadSimpleImage(static_cast<ResourceID>(BPNLSQ_1 + i), bottom_window->window.ulx,
                                          bottom_window->window.uly, true);
            win_draw_rect(bottom_window->id, &bottom_window->window);
        }

        process_bk();

        while ((timer_get() - time_stamp) < TIMER_FPS_TO_MS(24)) {
            SDL_Delay(1);
        }
    }
}

bool GameManager_LoadGame(int32_t save_slot, Color* palette_buffer) {
    WindowInfo* window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    bool load_successful;

    WindowManager_FadeOut(0);
    GameManager_FillOrRestoreWindow(WINDOW_MAIN_WINDOW, COLOR_BLACK, true);
    memcpy(WindowManager_ColorPalette, palette_buffer, PALETTE_STRIDE * PALETTE_SIZE);
    delete[] palette_buffer;

    load_successful = false;

    /* a save whose checksum does not match is refused before the running game is cleared, the game goes on as after
     * Cancel
     */
    bool damaged_file{false};

    if (save_slot && SaveLoad_IsFileDamaged(ResourceManager_GetMissionManager()->GetMission()->GetMission())) {
        SDL_Log("The save file of slot %i is damaged, it is not loaded.", save_slot);

        damaged_file = true;
        save_slot = 0;
    }
    if (save_slot) {
        // cheats active in the game left behind do not carry over into the loaded one
        GameManager_MaxSpy = false;
        GameManager_MaxSurvey = false;

        if (GameManager_SelectedUnit != nullptr) {
            ResourceManager_GetSoundManager().PlaySfx(&*GameManager_SelectedUnit, Unit::SFX_TYPE_INVALID);
        }

        MessageManager_ClearMessageBox();

        GameManager_PlayFlic = false;
        GameManager_GameState = GAME_STATE_10_LOAD_GAME;

        ORDER_LOG_GAME_END();
        GameRecord_GameEnd();

        UnitsManager_GroundCoverUnits.Clear();
        UnitsManager_MobileLandSeaUnits.Clear();
        UnitsManager_ParticleUnits.Clear();
        UnitsManager_StationaryUnits.Clear();
        UnitsManager_MobileAirUnits.Clear();

        Hash_UnitHash.Clear();
        Hash_MapHash.Clear();

        Ai_Init();

        ResourceManager_GetPathsManager().Clear();

        GameManager_LockedUnits.Clear();
        GameManager_TempTape = nullptr;

        {
            const auto mission = ResourceManager_GetMissionManager()->GetMission();
            const auto mission_category = mission->GetCategory();
            const auto filepath = mission->GetMission();

            if (mission_category != MISSION_CATEGORY_CAMPAIGN) {
                SaveLoadMenu_SaveSlot = save_slot;
            }

            if (SaveLoad_Load(filepath, mission_category, true, Remote_IsNetworkGame)) {
                GameManager_UpdateDrawBounds();
                Access_UpdateVisibilityStatus(GameManager_AllVisible, false);

                load_successful = true;

                // Update human player count to properly detect hot-seat and multi-player games
                GameManager_UpdateHumanPlayerCount();

                if (GameManager_IsCheater) {
                    bool is_multiplayer_game = Remote_IsNetworkGame;

                    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
                        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER &&
                            team != GameManager_PlayerTeam) {
                            is_multiplayer_game = true;
                            break;
                        }
                    }

                    if (is_multiplayer_game) {
                        MessageManager_DrawMessage(_(abd7), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);
                    }
                }

            } else {
                load_successful = false;

                /* the running game was cleared for the load, it cannot go on */
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;
            }
        }

        if (load_successful) {
            GameManager_LogGameStart();

            if (Remote_IsNetworkGame) {
                Remote_WaitBeginTurnAcknowledge();
            }

            GameManager_LandingSequence.OpenPanel();
        }
    }

    if (!load_successful) {
        WindowManager_LoadBigImage(FRAMEPIC, window, window->width, false, true, -1, -1, false, true);
        GameManager_MenuInitButtons(false);
        GameManager_MenuDeinitButtons();
        win_draw(window->id);
    }

    if (load_successful) {
        GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, 4, 0);

    } else {
        GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, Gfx_ZoomLevel, 0);
    }

    GameManager_ProcessTick(true);

    WindowManager_FadeIn(0);

    if (damaged_file) {
        MessageManager_DrawMessage(_(d897), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);
    }

    ResourceManager_GetSoundManager().PlayMusic(
        static_cast<ResourceID>(CustomMaps_GetWorldType(ResourceManager_GetSettings()->GetNumericValue("world")) +
                                SNOW_MSC),
        true);

    GameManager_MenuAnimateDisplayControls();
    GameManager_MenuInitDisplayControls();

    if (load_successful) {
        GameManager_UpdatePanelButtons(GameManager_PlayerTeam);
        GameManager_ArmDisplayMemory();
    }

    if (GameManager_SelectedUnit != nullptr) {
        GameManager_EnableMainMenu(&*GameManager_SelectedUnit);

    } else {
        GameManager_EnableMainMenu(nullptr);
    }

    GameManager_DrawTurnCounter(GameManager_TurnCounter);
    GameManager_DrawTurnTimer(GameManager_TurnTimerValue);

    return load_successful;
}

void GameManager_NotifyEvent(UnitInfo* unit, int32_t event) {
    const char* const GameManager_EventStrings_EnemySpotted[] = {_(a2a6), _(7ccc), _(1f7a)};
    ResourceID resource_id1;
    ResourceID resource_id2;
    char text[300];

    resource_id1 = INVALID_ID;

    GameManager_UnknownUnit3 = unit;

    GameManager_SpottedEnemyPosition.x = unit->grid_x;
    GameManager_SpottedEnemyPosition.y = unit->grid_y;

    switch (event) {
        case 0: {
            sprintf(text,
                    GameManager_EventStrings_EnemySpotted[ResourceManager_GetUnit(unit->GetUnitType()).GetGender()],
                    ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

            if (!GameManager_IsInsideMapView(unit) && timer_elapsed_time(GameManager_NotifyTimeout) > 5000) {
                resource_id1 = V_M070;
                resource_id2 = V_F071;
            }

            GameManager_NotifyTimeout = timer_get();

        } break;

        case 1: {
            sprintf(text, unit->hits ? _(fd20) : _(73cc),
                    ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

            if (unit->hits && !GameManager_IsInsideMapView(unit)) {
                resource_id1 = V_M229;
                resource_id2 = V_F232;

            } else if (!GameManager_IsInsideMapView(unit)) {
                GameManager_UnknownUnit3 = nullptr;

                resource_id1 = V_M234;
                resource_id2 = V_F236;
            }
        } break;

        case 2: {
            sprintf(text, _(3206), ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

            resource_id1 = V_M243;
            resource_id2 = V_F243;
        } break;

        case 3: {
            sprintf(text, _(20c3), ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

            resource_id1 = V_M249;
            resource_id2 = V_F249;
        } break;

        case 4: {
            sprintf(text, _(f900), ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

            resource_id1 = V_M012;
            resource_id2 = V_F012;
        } break;

        case 5: {
            sprintf(text, _(eb6c), ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

            resource_id1 = V_M012;
            resource_id2 = V_F012;
        } break;
    }

    if (GameManager_UnknownUnit3 != nullptr) {
        Text_AppendUtf8(text, _(c719), sizeof(text));
    }

    /* item 264: an enemy that comes into sight is radar, the rest of these events combat */
    MessageManager_DrawMessage(text, MESSAGE_BOX_NOTICE, unit, GameManager_SpottedEnemyPosition,
                               event == 0 ? MESSAGE_KIND_RADAR : MESSAGE_KIND_COMBAT);

    if (resource_id1 != INVALID_ID) {
        ResourceManager_GetSoundManager().PlayVoice(resource_id1, resource_id2);
    }
}

void GameManager_SelectBuildSite(UnitInfo* unit) {
    while (unit->GetOrderState() == ORDER_STATE_IN_TRANSITION) {
        GameManager_ProcessTick(false);
    }

    MessageManager_ClearMessageBox();

    if (unit->GetOrderState() == ORDER_STATE_SELECT_SITE) {
        ResourceManager_GetSoundManager().PlayVoice(V_M049, V_F050, -1);

        SDL_assert(GameManager_TempTape != nullptr);

        UnitsManager_DestroyUnit(&*GameManager_TempTape, false);
        GameManager_TempTape = nullptr;
        GameManager_SquareBuild = false;
        GameManager_SetSeriesMode(0);

        unit->GetBuildList().Clear();
        unit->RestoreOrders();

    } else {
        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_BUILD, ORDER_STATE_BUILD_CANCEL,
                                 {.move_to = Point(unit->grid_x, unit->grid_y)});

        if (GameManager_SelectedUnit == unit) {
            ResourceManager_GetSoundManager().PlaySfx(unit, Unit::SFX_TYPE_POWER_CONSUMPTION_END);
        }
    }

    GameManager_MenuUnitSelect(unit);
}

/* Ends the build site selection under way, whichever unit is selected. The selection of a dying unit, beneath its
 * explosion and then on top until the removal, loses its tape and its list.
 */
void GameManager_ManagePlayerAction() {
    if (GameManager_TempTape != nullptr) {
        SmartPointer<UnitInfo> unit(GameManager_TempTape->GetParent());

        if (unit->GetOrderState() == ORDER_STATE_SELECT_SITE) {
            GameManager_SelectBuildSite(&*unit);

        } else {
#if !defined(NDEBUG)
            SDL_assert(OrderGate_GetPhase(&*unit) == ORDER_PHASE_DYING);
#endif /* !defined(NDEBUG) */

            UnitsManager_DestroyUnit(&*GameManager_TempTape, false);
            GameManager_TempTape = nullptr;

            unit->GetBuildList().Clear();
        }
    }
}

static UnitMenuStyle GameManager_GetUnitMenuStyle() {
    return static_cast<UnitMenuStyle>(
        std::clamp<int32_t>(ResourceManager_GetSettings()->GetNumericValue("unit_menu_style"), UNITMENU_STYLE_PLAIN,
                            UNITMENU_STYLE_COUNT - 1));
}

/* the open menu is under the mouse; the room beside its shorter column belongs to the map */
static bool GameManager_IsOverPopupMenu() {
    return GameManager_PopupColumns.empty() ||
           std::any_of(GameManager_PopupColumns.begin(), GameManager_PopupColumns.end(), [](const Rect& column) {
               return GameManager_MouseX >= column.ulx && GameManager_MouseX <= column.lrx &&
                      GameManager_MouseY >= column.uly && GameManager_MouseY <= column.lry;
           });
}

static std::vector<UnitMenuEntry> GameManager_GetPopupEntries(UnitInfo* unit, const struct PopupButtons* menu) {
    std::vector<UnitMenuEntry> entries;

    for (int32_t i = 0; i < menu->popup_count; ++i) {
        entries.push_back(UnitsManager_GetPopupEntry(unit, menu, i));
    }

    return entries;
}

static const char* GameManager_GetPopupGroupCaption(UnitMenuGroup group) {
    switch (group) {
        case UNITMENU_GROUP_CARGO: {
            return _(e2d3);
        }

        case UNITMENU_GROUP_JOIN: {
            return _(e2d4);
        }

        default: {
            return _(7fef);
        }
    }
}

static bool GameManager_BuildPopupButtonsWindow(UnitInfo* unit);

/* opens the sub-menu of a group beside the menu of the unit, or closes it when it is open */
template <UnitMenuGroup Group>
static void GameManager_PopupMenu_OnClick_Group(ButtonID bid, UnitInfo* unit) {
    const bool is_open = GameManager_PopupOpenGroup == Group;

    GameManager_DeinitPopupButtons(false);
    GameManager_UpdateDrawBounds();

    UnitsManager_InitPopup(unit, &GameManager_PopupButtons);
    GameManager_PopupOpenGroup = is_open ? UNITMENU_GROUP_COUNT : Group;

    if (GameManager_BuildPopupButtonsWindow(unit)) {
        GameManager_RenderState = 1;
        GameManager_RenderEnable = false;
    }
}

static ButtonFunc GameManager_GetPopupGroupFunction(UnitMenuGroup group) {
    switch (group) {
        case UNITMENU_GROUP_CARGO: {
            return reinterpret_cast<ButtonFunc>(&GameManager_PopupMenu_OnClick_Group<UNITMENU_GROUP_CARGO>);
        }

        case UNITMENU_GROUP_JOIN: {
            return reinterpret_cast<ButtonFunc>(&GameManager_PopupMenu_OnClick_Group<UNITMENU_GROUP_JOIN>);
        }

        default: {
            return reinterpret_cast<ButtonFunc>(&GameManager_PopupMenu_OnClick_Group<UNITMENU_GROUP_UPGRADE>);
        }
    }
}

/* the captions and arrows of the colored menus */
static constexpr uint8_t PopupMenu_White{0xFF};

/* The picture of a button in the color of its group. With an arrow, on the shadow at its right edge where no caption
 * reaches, it opens a sub-menu.
 */
static std::vector<uint8_t> GameManager_GetPopupButtonImage(ResourceID id, UnitMenuGroup group, bool has_arrow) {
    const auto source = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(id));
    const int32_t width = source->width;
    const int32_t height = source->height;
    const uint8_t* const data = &source->transparent_color;
    std::vector<uint8_t> image(data, data + width * height);

    for (auto& color : image) {
        color = UnitMenu_GetColor(group, color);
    }

    if (has_arrow) {
        constexpr int32_t arrow_width{4};

        for (int32_t x = 0; x < arrow_width; ++x) {
            const int32_t half_height = arrow_width - 1 - x;

            for (int32_t y = -half_height; y <= half_height; ++y) {
                image[(height / 2 + y) * width + width - arrow_width - 2 + x] = PopupMenu_White;
            }
        }
    }

    return image;
}

static void GameManager_AddPopupColumn(UnitInfo* unit, const struct PopupButtons* menu,
                                       const std::vector<UnitMenuEntry>& entries,
                                       const std::vector<UnitMenuItem>& items, int32_t ulx, int32_t uly,
                                       UnitMenuStyle style) {
    const WindowInfo* const main_map_window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const auto source = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UNTBTN_U));
    const int32_t width = source->width;
    const int32_t height = source->height;

    for (const auto& item : items) {
        const bool is_group = item.entry < 0;
        const bool opens_menu =
            style == UNITMENU_STYLE_SUBMENUS && (is_group || entries[item.entry].opens_menu);
        /* a button that is switched on, or whose sub-menu is open, has the pressed picture */
        const bool is_on =
            is_group ? GameManager_PopupOpenGroup == item.group
                     : menu->state[item.entry] || (menu == &GameManager_PopupMainMenu &&
                                                   menu->r_func[item.entry] == GameManager_PopupOpener);
        const ResourceID image_up = is_on ? UNTBTN_D : UNTBTN_U;
        const ResourceID image_down = is_on ? UNTBTN_U : UNTBTN_D;
        std::unique_ptr<Button> button;

        if (style == UNITMENU_STYLE_PLAIN) {
            button = std::make_unique<Button>(image_up, image_down, ulx + UNITMENU_SPACE, uly + item.offset);

        } else {
            button = std::make_unique<Button>(ulx + UNITMENU_SPACE, uly + item.offset, width, height);
            button->CopyUp(GameManager_GetPopupButtonImage(image_up, item.group, opens_menu).data());
            button->CopyDown(GameManager_GetPopupButtonImage(image_down, item.group, opens_menu).data());
        }

        button->SetFlags(0x20);

        if (style == UNITMENU_STYLE_PLAIN) {
            button->SetCaption(menu->caption[item.entry], -1, 2);

        } else {
            const FontColor color(PopupMenu_White, 0xA3, 0xCF);
            /* the caption makes room for the arrow */
            const int16_t caption_x = opens_menu ? 4 : -1;

            button->SetCaption(is_group ? GameManager_GetPopupGroupCaption(item.group)
                                        : UnitsManager_GetPopupCaption(unit, menu, item.entry, style),
                               caption_x, 2, color, color);
        }

        button->SetRFunc(is_group ? GameManager_GetPopupGroupFunction(item.group) : menu->r_func[item.entry],
                         reinterpret_cast<intptr_t>(unit));
        button->RegisterButton(main_map_window->id);
        button->Enable();

        GameManager_PopupMenuButtons.push_back({std::move(button), menu, item.entry});
    }
}

static bool GameManager_BuildPopupButtonsWindow(UnitInfo* unit) {
    WindowInfo* const main_map_window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    WindowInfo* const popups_window = WindowManager_GetWindow(WINDOW_POPUP_BUTTONS);

    if (!GameManager_PopupButtons.popup_count) {
        return false;
    }

    struct ImageSimpleHeader* const image =
        reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UNTBTN_U));
    const Rect& area = main_map_window->window;
    const UnitMenuStyle style = GameManager_GetUnitMenuStyle();
    const bool has_main_menu = GameManager_PopupMainMenu.popup_count > 0;
    const struct PopupButtons* const menu = has_main_menu ? &GameManager_PopupMainMenu : &GameManager_PopupButtons;
    std::vector<UnitMenuEntry> entries = GameManager_GetPopupEntries(unit, menu);

    /* Auto and Sentry show their choices in their own color, also where these take the place of the menu */
    if (!has_main_menu && GameManager_PopupOpener != nullptr) {
        for (auto& entry : entries) {
            entry = {GameManager_PopupOpenGroup, false, false};
        }
    }

    const std::vector<UnitMenuItem> items = UnitMenu_GetItems(entries, style, image->height);
    const int32_t width = image->width + 2 * UNITMENU_SPACE;
    int32_t height = UnitMenu_GetHeight(items, image->height);
    bool is_left{false};

    int32_t ulx = (((unit->x + 32) * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
    int32_t uly = ((unit->y * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly - (height / 2);

    ulx += area.ulx;

    if ((width + ulx) > area.lrx) {
        ulx -= width + Gfx_ZoomLevel;
        is_left = true;
    }

    uly += area.uly;

    if (uly < area.uly) {
        uly = area.uly;

    } else if ((height + uly) > area.lry) {
        uly = area.lry - height;
    }

    Rect bounds{ulx, uly, ulx + width, uly + height};

    GameManager_PopupColumns.push_back(bounds);

    Text_SetFont(GNW_TEXT_FONT_2);

    GameManager_AddPopupColumn(unit, menu, entries, items, ulx, uly, style);

    if (style == UNITMENU_STYLE_SUBMENUS) {
        const auto opener = std::find_if(items.begin(), items.end(), [&](const UnitMenuItem& item) {
            return has_main_menu ? item.entry >= 0 && menu->r_func[item.entry] == GameManager_PopupOpener
                                 : item.entry < 0 && item.group == GameManager_PopupOpenGroup;
        });

        if (opener != items.end()) {
            std::vector<UnitMenuItem> sub_items;

            if (has_main_menu) {
                entries.assign(GameManager_PopupButtons.popup_count, {opener->group, false, false});
                sub_items = UnitMenu_GetItems(entries, style, image->height);

            } else {
                sub_items = UnitMenu_GetSubMenu(entries, opener->group, image->height);
            }

            height = UnitMenu_GetHeight(sub_items, image->height);

            const int32_t sub_ulx = UnitMenu_GetSubMenuUlx(ulx, width, area.ulx, area.lrx, is_left);
            const int32_t sub_uly = UnitMenu_GetSubMenuUly(uly + opener->offset, height, area.uly, area.lry);
            const Rect column{sub_ulx, sub_uly, sub_ulx + width, sub_uly + height};

            GameManager_PopupColumns.push_back(column);
            GameManager_AddPopupColumn(unit, &GameManager_PopupButtons, entries, sub_items, sub_ulx, sub_uly, style);

            bounds = {std::min(bounds.ulx, column.ulx), std::min(bounds.uly, column.uly),
                      std::max(bounds.lrx, column.lrx), std::max(bounds.lry, column.lry)};
        }
    }

    popups_window->window = bounds;

    GameManager_PopupButtons.ulx = bounds.ulx;
    GameManager_PopupButtons.uly = bounds.uly;
    GameManager_PopupButtons.width = bounds.lrx - bounds.ulx;
    GameManager_PopupButtons.height = bounds.lry - bounds.uly;

    win_draw_rect(main_map_window->id, &popups_window->window);

    return true;
}

void GameManager_OpenPopupSubMenu(UnitInfo* unit, void (*populate)(UnitInfo* unit, struct PopupButtons* buttons),
                                  ButtonFunc opener) {
    const bool is_open = GameManager_PopupMainMenu.popup_count > 0 && GameManager_PopupOpener == opener;

    GameManager_DeinitPopupButtons(false);
    GameManager_UpdateDrawBounds();

    if (!unit || !populate) {
        return;
    }

    struct PopupButtons menu;

    menu.popup_count = 0;
    UnitsManager_InitPopup(unit, &menu);

    const auto functions_end = &menu.r_func[menu.popup_count];
    const auto function = std::find(&menu.r_func[0], functions_end, opener);

    GameManager_PopupButtons.popup_count = 0;

    if (is_open) {
        GameManager_PopupButtons = menu;

    } else {
        populate(unit, &GameManager_PopupButtons);

        GameManager_PopupOpener = opener;
        GameManager_PopupOpenGroup =
            function != functions_end
                ? UnitsManager_GetPopupEntry(unit, &menu, static_cast<int32_t>(function - &menu.r_func[0])).group
                : UNITMENU_GROUP_WORK;

        if (GameManager_GetUnitMenuStyle() == UNITMENU_STYLE_SUBMENUS && function != functions_end) {
            GameManager_PopupMainMenu = menu;
            /* no group of the menu has its sub-menu open */
            GameManager_PopupOpenGroup = UNITMENU_GROUP_COUNT;
        }
    }

    if (GameManager_BuildPopupButtonsWindow(unit)) {
        GameManager_RenderState = 1;
        GameManager_RenderEnable = false;
    }
}

bool GameManager_InitPopupButtons(UnitInfo* unit) {
    bool result;

    if (GameManager_IsPopupAdmitted(unit) && GameManager_IsInsideMapView(unit)) {
        GameManager_PopupButtons.popup_count = 0;
        UnitsManager_InitPopup(unit, &GameManager_PopupButtons);

        if (GameManager_BuildPopupButtonsWindow(unit)) {
            result = true;

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

void GameManager_DeinitPopupButtons(bool clear_mouse_events) {
    if (GameManager_PopupButtons.popup_count) {
        WindowInfo* popups;
        WindowInfo* main_map;
        WindowInfo* main_window;
        Image* image;
        Rect bounds;

        main_window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
        image = new (std::nothrow) Image(GameManager_PopupButtons.ulx, GameManager_PopupButtons.uly,
                                         GameManager_PopupButtons.width, GameManager_PopupButtons.height);

        image->Copy(main_window);

        GameManager_PopupMenuButtons.clear();

        image->Write(main_window);
        delete image;

        main_map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
        popups = WindowManager_GetWindow(WINDOW_POPUP_BUTTONS);

        bounds.ulx = (((popups->window.ulx - main_map->window.ulx) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                     GameManager_MapWindowDrawBounds.ulx;
        bounds.uly = (((popups->window.uly - main_map->window.uly) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                     GameManager_MapWindowDrawBounds.uly;
        bounds.lrx =
            (((popups->window.lrx - main_map->window.ulx) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) + bounds.ulx;
        bounds.lry =
            (((popups->window.lry - main_map->window.uly) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) + bounds.uly;

        GameManager_AddDrawBounds(&bounds);

        popups->window.ulx = -1;
        popups->window.uly = -1;
        popups->window.lrx = -1;
        popups->window.lry = -1;

        GameManager_PopupButtons.popup_count = 0;
        GameManager_PopupMainMenu.popup_count = 0;
        GameManager_PopupOpener = nullptr;
        GameManager_PopupOpenGroup = UNITMENU_GROUP_COUNT;
        GameManager_PopupColumns.clear();

        if (clear_mouse_events) {
            MouseEvent::Clear();
        }
    }
}

void GameManager_UpdateGridCenterOffset(bool minimap_zoom_state) {
    if (minimap_zoom_state) {
        if (GameManager_MapViewCenter.x <= GameManager_GridCenterOffset.x) {
            GameManager_GridCenterOffset.x -= 4;

        } else if (GameManager_MapViewCenter.x >=
                   GameManager_GridCenterOffset.x + (ResourceManager_MapSize.x / 2 - 1)) {
            GameManager_GridCenterOffset.x += 4;
        }

        if (GameManager_MapViewCenter.y <= GameManager_GridCenterOffset.y) {
            GameManager_GridCenterOffset.y -= 4;

        } else if (GameManager_MapViewCenter.y >=
                   GameManager_GridCenterOffset.y + (ResourceManager_MapSize.y / 2 - 1)) {
            GameManager_GridCenterOffset.y += 4;
        }

    } else {
        GameManager_GridCenterOffset.x = GameManager_MapViewCenter.x - (ResourceManager_MapSize.x / 4);
        GameManager_GridCenterOffset.y = GameManager_MapViewCenter.y - (ResourceManager_MapSize.y / 4);
    }

    GameManager_GridCenterOffset.x =
        std::min((ResourceManager_MapSize.x / 2), std::max(0, static_cast<int32_t>(GameManager_GridCenterOffset.x)));

    GameManager_GridCenterOffset.y =
        std::min((ResourceManager_MapSize.y / 2), std::max(0, static_cast<int32_t>(GameManager_GridCenterOffset.y)));
}

/* The display buttons are on in the bits of \p buttons (DisplayMemoryButton) and off otherwise. */
void GameManager_ApplyDisplayButtons(int32_t buttons) {
    GameManager_MenuClickSurveyButton((buttons & DISPLAY_MEMORY_SURVEY) != 0);
    GameManager_MenuClickStatusButton((buttons & DISPLAY_MEMORY_STATUS) != 0);
    GameManager_MenuClickColorsButton((buttons & DISPLAY_MEMORY_COLORS) != 0);
    GameManager_MenuClickHitsButton((buttons & DISPLAY_MEMORY_HITS) != 0);
    GameManager_MenuClickAmmoButton((buttons & DISPLAY_MEMORY_AMMO) != 0);
    GameManager_MenuClickPathsButton((buttons & DISPLAY_MEMORY_PATHS) != 0);
    GameManager_MenuClickRangeButton((buttons & DISPLAY_MEMORY_RANGE) != 0);
    GameManager_MenuClickScanButton((buttons & DISPLAY_MEMORY_SCAN) != 0);
    GameManager_MenuClickGridButton((buttons & DISPLAY_MEMORY_GRID) != 0);
    GameManager_MenuClickMinimap2xButton((buttons & DISPLAY_MEMORY_MINIMAP_2X) != 0);
    GameManager_MenuClickMinimapTntButton((buttons & DISPLAY_MEMORY_MINIMAP_TNT) != 0);
    GameManager_MenuClickLockButton((buttons & DISPLAY_MEMORY_LOCK) != 0);
}

DisplayMemoryState GameManager_GetDisplayState() {
    DisplayMemoryState state;

    state.buttons = (GameManager_DisplayButtonSurvey ? DISPLAY_MEMORY_SURVEY : 0) |
                    (GameManager_DisplayButtonHits ? DISPLAY_MEMORY_HITS : 0) |
                    (GameManager_DisplayButtonScan ? DISPLAY_MEMORY_SCAN : 0) |
                    (GameManager_DisplayButtonStatus ? DISPLAY_MEMORY_STATUS : 0) |
                    (GameManager_DisplayButtonAmmo ? DISPLAY_MEMORY_AMMO : 0) |
                    (GameManager_DisplayButtonGrid ? DISPLAY_MEMORY_GRID : 0) |
                    (GameManager_DisplayButtonColors ? DISPLAY_MEMORY_COLORS : 0) |
                    (GameManager_DisplayButtonRange ? DISPLAY_MEMORY_RANGE : 0) |
                    (GameManager_DisplayButtonPaths ? DISPLAY_MEMORY_PATHS : 0) |
                    (GameManager_DisplayButtonMinimap2x ? DISPLAY_MEMORY_MINIMAP_2X : 0) |
                    (GameManager_DisplayButtonMinimapTnt ? DISPLAY_MEMORY_MINIMAP_TNT : 0) |
                    (GameManager_DisplayButtonLock ? DISPLAY_MEMORY_LOCK : 0);
    state.zoom = Gfx_ZoomLevel;

    return DisplayMemory_Clamp(state);
}

/* item 132: the display buttons and the zoom are remembered while the switch is on, for the human player of this
 * machine (not in a test game with computer players only) */
bool GameManager_IsDisplayMemoryOn() {
    return !Autoplay_IsOn() && ResourceManager_GetSettings()->GetNumericValue("remember_display_buttons") != 0;
}

DisplayMemoryState GameManager_GetRememberedDisplayState() {
    return DisplayMemory_Clamp({ResourceManager_GetSettings()->GetNumericValue("display_buttons"),
                                ResourceManager_GetSettings()->GetNumericValue("display_zoom")});
}

/* The remembered states are changed when the player changes a button or the zoom: the settings in memory at once, the
 * file once the player has been done with it for a second (a zoom with the wheel changes it many times a second), and
 * when the game ends.
 */
void GameManager_ArmDisplayMemory() {
    /* the state the game starts or loads with is remembered too: the first update takes it as a change */
    GameManager_LastDisplayState = {-1, -1};
    GameManager_IsDisplayMemoryArmed = GameManager_IsDisplayMemoryOn();
    GameManager_IsDisplayMemoryDirty = false;
}

void GameManager_FlushDisplayMemory() {
    if (GameManager_IsDisplayMemoryDirty) {
        GameManager_IsDisplayMemoryDirty = false;

        (void)ResourceManager_GetSettings()->Save();
    }
}

void GameManager_UpdateDisplayMemory() {
    if (!GameManager_IsDisplayMemoryArmed) {
        return;
    }

    if (!GameManager_IsDisplayMemoryOn() || !GameManager_DisplayControlsInitialized) {
        GameManager_IsDisplayMemoryArmed = GameManager_IsDisplayMemoryOn() && GameManager_IsDisplayMemoryArmed;

        return;
    }

    const DisplayMemoryState state = GameManager_GetDisplayState();

    if (!(state == GameManager_LastDisplayState)) {
        GameManager_LastDisplayState = state;
        GameManager_DisplayMemoryChanged = SDL_GetTicks();
        GameManager_IsDisplayMemoryDirty = true;

        ResourceManager_GetSettings()->SetNumericValue("display_buttons", state.buttons);
        ResourceManager_GetSettings()->SetNumericValue("display_zoom", state.zoom);

    } else if (GameManager_IsDisplayMemoryDirty && SDL_GetTicks() - GameManager_DisplayMemoryChanged >= 1000) {
        GameManager_FlushDisplayMemory();
    }
}

void GameManager_UpdatePanelButtons(uint16_t team) {
    CTInfo* team_info;

    team_info = &UnitsManager_TeamInfo[team];

    /* item 132: a load with the remembered display states takes them from the save, or from the settings when the save
     * has none (SaveLoad_LoadExtensions) */
    const auto remembered = DisplayMemory_TakePending();
    const bool use_remembered = remembered && GameManager_IsDisplayMemoryOn();

    Gfx_ZoomLevel = (use_remembered && remembered->zoom > 0) ? remembered->zoom : team_info->zoom_level;

    GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, Gfx_ZoomLevel, 0);
    GameManager_UpdateMainMapView(MAP_VIEW_CENTER, team_info->camera_position.x, team_info->camera_position.y);

    if (team_info->selected_unit != nullptr && team_info->selected_unit->hits) {
        GameManager_MenuUnitSelect(&*team_info->selected_unit);

    } else {
        GameManager_SelectNextUnit(1);
    }

    GameManager_MenuClickSurveyButton(team_info->display_button_survey);
    GameManager_MenuClickStatusButton(team_info->display_button_status);
    GameManager_MenuClickColorsButton(team_info->display_button_colors);
    GameManager_MenuClickHitsButton(team_info->display_button_hits);
    GameManager_MenuClickAmmoButton(team_info->display_button_ammo);
    GameManager_MenuClickPathsButton(team_info->display_button_paths);
    GameManager_MenuClickRangeButton(team_info->display_button_range);
    GameManager_MenuClickScanButton(team_info->display_button_scan);
    GameManager_MenuClickGridButton(team_info->display_button_grid);
    GameManager_MenuClickMinimap2xButton(team_info->display_button_minimap_2x);
    GameManager_MenuClickMinimapTntButton(team_info->display_button_minimap_tnt);
    GameManager_MenuClickLockButton(GameManager_DisplayButtonLock);

    if (use_remembered) {
        GameManager_ApplyDisplayButtons(remembered->buttons);
    }
}

void GameManager_MenuClickLockButton(bool rest_state) {
    GameManager_DisplayButtonLock = rest_state;

    GameManager_MenuItems[MENU_GUI_ITEM_LOCK_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_LOCK_BUTTON].button->SetRestState(rest_state);

    if (rest_state && GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->team != GameManager_PlayerTeam &&
        GameManager_LockedUnits.Find(*GameManager_SelectedUnit) == GameManager_LockedUnits.End()) {
        GameManager_LockedUnits.PushBack(*GameManager_SelectedUnit);
    }

    if (GameManager_DisplayButtonLock && !GameManager_DisplayButtonScan && !GameManager_DisplayButtonRange) {
        GameManager_MenuClickScanButton(true);
        GameManager_MenuClickRangeButton(true);
    }

    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickReportButton() {
    GameManager_MenuItems[MENU_GUI_ITEM_REPORTS_BUTTON].button->SetRestState(false);
    /* another unit can be selected there */
    GameManager_DeinitPopupButtons(false);
    GameManager_DisableMainMenu();
    ReportMenu_Menu();
    Text_SetFont(GNW_TEXT_FONT_5);
    GameManager_EnableMainMenu(&*GameManager_SelectedUnit);
}

void GameManager_MenuClickStatusButton(bool rest_state) {
    GameManager_DisplayButtonStatus = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_STATUS_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_STATUS_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickRangeButton(bool rest_state) {
    GameManager_DisplayButtonRange = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_RANGE_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_RANGE_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickColorsButton(bool rest_state) {
    GameManager_DisplayButtonColors = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_COLORS_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_COLORS_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickHitsButton(bool rest_state) {
    GameManager_DisplayButtonHits = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_HITS_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_HITS_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickPathsButton(bool rest_state) {
    GameManager_DisplayButtonPaths = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_PATHS_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_PATHS_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickAmmoButton(bool rest_state) {
    GameManager_DisplayButtonAmmo = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_AMMO_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_AMMO_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickMinimap2xButton(bool rest_state) {
    GameManager_DisplayButtonMinimap2x = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_2X_MINIMAP_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_2X_MINIMAP_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickMinimapTntButton(bool rest_state) {
    GameManager_DisplayButtonMinimapTnt = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_TNT_MINIMAP_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_TNT_MINIMAP_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickHelpButton() {
    if (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
        HelpMenu_Menu("SITE_SELECT_SETUP", WINDOW_MAIN_MAP);
    } else {
        GameManager_MenuItems[MENU_GUI_ITEM_HELP_BUTTON].button->SetRestState(false);

        HelpMenu_Menu("GAME_SCREEN_SETUP", WINDOW_MAIN_MAP);
    }
}

void GameManager_MenuClickPlayFlicButton() {
    GameManager_PlayFlic = true;
    GameManager_MenuItems[MENU_GUI_ITEM_PLAY_BUTTON].button->SetRestState(false);
}

void GameManager_MenuClickPauseFlicButton() {
    GameManager_PlayFlic = false;
    GameManager_MenuItems[MENU_GUI_ITEM_PAUSE_BUTTON].button->SetRestState(false);
}

void GameManager_MenuClickFindButton() {
    /* the key works while the landing site is chosen, the buttons are not there yet */
    if (!GameManager_MenuItems[MENU_GUI_ITEM_CENTER_BUTTON].button) {
        return;
    }

    GameManager_MenuItems[MENU_GUI_ITEM_CENTER_BUTTON].button->SetRestState(false);

    if (GameManager_SelectedUnit != nullptr) {
        GameManager_UpdateMainMapView(MAP_VIEW_CENTER, GameManager_SelectedUnit->grid_x,
                                      GameManager_SelectedUnit->grid_y);
    } else {
        GameManager_SelectNextUnit(1);
    }

    if (GameManager_DisplayButtonMinimap2x) {
        GameManager_UpdateGridCenterOffset(false);
    }
}

void GameManager_MenuClickScanButton(bool rest_state) {
    GameManager_DisplayButtonScan = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_SCAN_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_SCAN_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_MenuClickChatGoalButton() {
    GameManager_MenuItems[MENU_GUI_ITEM_CHAT_BUTTON].button->SetRestState(false);

    if (Remote_IsNetworkGame) {
        GameManager_DisableMainMenu();
        ChatMenu_Menu(GameManager_PlayerTeam);
        GameManager_EnableMainMenu(&*GameManager_SelectedUnit);

    } else {
        const auto mission = ResourceManager_GetMissionManager().get()->GetMission();
        const auto mission_category = mission->GetCategory();

        if (mission->GetDescription().length()) {
            const auto mission_goal = std::format("{}\n\n{}", mission->GetTitle(), mission->GetDescription());

            MessageManager_DrawMessage(mission_goal.c_str(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL);
        }
    }
}

void GameManager_MenuClickPreferencesButton() {
    GameManager_MenuItems[MENU_GUI_ITEM_PREFS_BUTTON].button->SetRestState(false);

    GameManager_DisableMainMenu();

    ResourceManager_GetSettings()->SetNumericValue("enemy_halt",
                                                   UnitsManager_TeamInfo[GameManager_PlayerTeam].enemy_halt);

    menu_preferences_window(GameManager_PlayerTeam);

    /* the switch remember_display_buttons may have been changed (item 132) */
    GameManager_ArmDisplayMemory();

    const bool enemy_halt = ResourceManager_GetSettings()->GetNumericValue("enemy_halt") != 0;

    if (UnitsManager_TeamInfo[GameManager_PlayerTeam].enemy_halt != enemy_halt) {
        UnitsManager_TeamInfo[GameManager_PlayerTeam].enemy_halt = enemy_halt;

        if (Remote_IsNetworkGame) {
            Remote_SendNetPacket_09(GameManager_PlayerTeam);
        }
    }

    GameManager_RealTime = ResourceManager_GetSettings()->GetNumericValue("real_time");
    GameManager_FastMovement = ResourceManager_GetSettings()->GetNumericValue("fast_movement");
    GameManager_QuickScroll =
        (ResourceManager_GetSettings()->GetNumericValue("quick_scroll") * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;

    if (Remote_IsNetworkGame) {
        GameManager_PlayMode = ResourceManager_GetSettings()->GetNumericValue("play_mode");

        Remote_SendNetPacket_17();
    }

    if (GameManager_AllVisible != ResourceManager_GetSettings()->GetNumericValue("all_visible")) {
        Access_UpdateVisibilityStatus(ResourceManager_GetSettings()->GetNumericValue("all_visible"));
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        UnitsManager_TeamInfo[team].team_type =
            ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[team]);
    }

    /* the Controls dialog may have switched the cycle buttons on or off */
    GameManager_UpdateCycleButtons();

    /* the same for the end of turn checklist button (item 50) */
    Checklist_UpdateButton();

    /* and the Move Units button (item 43) */
    MoveUnits_UpdateButton();

    /* and the Watch and Fast buttons (items 200 and 201) */
    AiButtons_UpdateButtons();

    /* and the Behavior button (item 229) */
    Behavior_UpdateButton();

    /* and the Events button */
    EventsButton_Update();

    GameManager_EnableMainMenu(&*GameManager_SelectedUnit);
}

void GameManager_MenuClickFileButton(bool is_saving_allowed) {
    if (QuickBuild_MenuActive) {
        UnitsManager_DestroyUnit(&*QuickBuild_PreviewUnit, false);
        QuickBuild_MenuActive = false;
    }

    GameManager_DeinitPopupButtons(false);
    GameManager_ManagePlayerAction();

    GameManager_MenuItems[MENU_GUI_ITEM_FILES_BUTTON].button->SetRestState(false);

    auto palette_buffer = GameManager_MenuFadeOut();

    Cursor_SetCursor(CURSOR_HAND);

    const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

    auto save_slot = SaveLoadMenu_MenuLoop(mission_category, is_saving_allowed);

    GameManager_LoadGame(save_slot, palette_buffer);
}

void GameManager_MenuClickGridButton(bool rest_state) {
    /* the key works while the landing site is chosen, the buttons are not there yet */
    if (!GameManager_MenuItems[MENU_GUI_ITEM_GRID_BUTTON].button) {
        return;
    }

    GameManager_DisplayButtonGrid = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_GRID_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_GRID_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

/* Pressed End Turn images of the teams 5 to 8, made from the image of the red team before its caption is drawn, with
 * the caption in the colour of the team. The 4 original teams have images of their own.
 */
static std::vector<uint8_t> GameManager_EndTurnBlankImage;
static std::vector<uint8_t> GameManager_EndTurnTeamImages[PLAYER_TEAM_ALIEN - PLAYER_TEAM_LEGACY_COUNT];

void GameManager_MenuClickEndTurnButton(bool rest_state) {
    Button* button = GameManager_MenuItems[MENU_GUI_ITEM_ENDTURN_BUTTON].button;

    /* the game goes on behind a full screen menu (Files, a dialog in it) with the main buttons taken down, a computer
     * player can end its turn meanwhile; the button is set up again with the game screen
     */
    if (button == nullptr) {
        return;
    }

    if (GameManager_ActiveTurnTeam < PLAYER_TEAM_LEGACY_COUNT) {
        button->CopyDown(static_cast<ResourceID>(GameManager_ActiveTurnTeam + R_ENDT_D));

    } else if (GameManager_ActiveTurnTeam < PLAYER_TEAM_ALIEN &&
               !GameManager_EndTurnTeamImages[GameManager_ActiveTurnTeam - PLAYER_TEAM_LEGACY_COUNT].empty()) {
        button->CopyDown(GameManager_EndTurnTeamImages[GameManager_ActiveTurnTeam - PLAYER_TEAM_LEGACY_COUNT].data());

    } else {
        button->CopyDown(W_ENDT_D);
    }

    button->Disable();
    button->Enable();
    button->SetRestState(!rest_state);
}

void GameManager_MenuClickSurveyButton(bool rest_state) {
    GameManager_DisplayButtonSurvey = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_SURVEY_BUTTON].disabled = rest_state;
    GameManager_MenuItems[MENU_GUI_ITEM_SURVEY_BUTTON].button->SetRestState(rest_state);
    GameManager_UpdateDrawBounds();
}

void GameManager_FlicButtonRFunction(ButtonID bid, intptr_t value) {
    if (!GameManager_TextEditUnitName && GameManager_SelectedUnit != nullptr &&
        GameManager_SelectedUnit->team == GameManager_PlayerTeam &&
        UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_PLAYER) {
        WindowInfo* window;
        Rect bounds;
        char text[40];

        window = WindowManager_GetWindow(WINDOW_CORNER_FLIC);
        GameManager_SelectedUnit->GetName(GameManager_UnitName, sizeof(GameManager_UnitName));
        GameManager_SelectedUnit->GetDisplayName(text, sizeof(text));

        Text_SetFont(GNW_TEXT_FONT_2);

        bounds.ulx = Text_GetWidth(text) - Text_GetWidth(GameManager_UnitName);
        bounds.uly = 0;
        bounds.lrx = window->window.lrx - window->window.ulx;
        bounds.lry = Text_GetHeight();

        GameManager_MenuDisplayControls[MENU_DISPLAY_CONTROL_CORNER_FLIC].image->Write(window, &bounds);
        GameManager_TextEditUnitName =
            new (std::nothrow) TextEdit(window, GameManager_UnitName, 30, bounds.ulx, 0, bounds.lrx - bounds.ulx,
                                        Text_GetHeight(), 2, GNW_TEXT_FONT_2);

        GameManager_TextEditUnitName->LoadBgImage();

        Text_Blit(&window->buffer[bounds.ulx], GameManager_UnitName, bounds.lrx - bounds.ulx, window->width,
                  COLOR_GREEN);

        GameManager_TextEditUnitName->EnterTextEditField();

        bounds.ulx += window->window.ulx;
        bounds.uly += window->window.uly;
        bounds.lrx += window->window.ulx;
        bounds.lry += window->window.uly;

        win_draw_rect(window->id, &bounds);
    }
}

void GameManager_SaveLoadGame(bool save_load_mode) {
    if (SaveLoadMenu_SaveSlot == -1) {
        SaveLoadMenu_SaveSlot = 10;
    }

    if (SaveLoadMenu_SaveSlot != -1) {
        SaveFileInfo save_file_info;
        SmartString string;

        const auto mission_category = ResourceManager_GetMissionManager().get()->GetMission()->GetCategory();
        const auto save_file_category = SaveLoad_GetSaveFileCategory(mission_category);

        const auto file_name = SaveLoad_GetSaveFileName(save_file_category, SaveLoadMenu_SaveSlot);

        if (SaveLoad_GetSaveFileInfo(save_file_category, SaveLoadMenu_SaveSlot, save_file_info)) {
            string.Sprintf(200, save_load_mode ? _(e285) : _(470e), file_name.c_str(),
                           save_file_info.save_name.c_str());

            if (OKCancelMenu_Menu(string.GetCStr())) {
                if (save_load_mode) {
                    if (Remote_IsNetworkGame) {
                        Remote_SendNetPacket_16(file_name.c_str(), save_file_info.save_name.c_str());
                    }

                    if (SaveQueue_Save(file_name.c_str(), save_file_info.save_name.c_str(), true)) {
                        MessageManager_DrawMessage(_(f640), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
                    }

                } else if (RecordChoiceMenu_AskForSave(save_file_info)) {
                    Color* palette_buffer;

                    palette_buffer = GameManager_MenuFadeOut();

                    if (SaveLoad_LoadSlotMission(save_file_category, SaveLoadMenu_SaveSlot)) {
                        GameManager_LoadGame(SaveLoadMenu_SaveSlot, palette_buffer);

                    } else {
                        GameManager_LoadGame(0, palette_buffer);
                    }
                }
            }

        } else {
            // Save file doesn't exist in this slot, open the menu instead
            GameManager_MenuClickFileButton(save_load_mode);
        }

    } else {
        GameManager_MenuClickFileButton(save_load_mode);
    }
}

void GameManager_MenuInitDisplayControls() {
    WindowInfo* window;
    int32_t width;
    int32_t height;

    /* the images are captured from the current window content: a loaded save has a valid summary at once, so the
     * first render already drew the turn overview into the corner and it would be baked into the background
     * restored by every FillOrRestoreWindow afterwards (item 57) */
    for (uint8_t id : {WINDOW_CORNER_FLIC, WINDOW_STAT_WINDOW}) {
        window = WindowManager_GetWindow(id);
        buf_fill(window->buffer, window->window.lrx - window->window.ulx, window->window.lry - window->window.uly,
                 window->width, COLOR_BLACK);
    }

    window = WindowManager_GetWindow(WINDOW_CORNER_FLIC);

    Gamemanager_FlicButton =
        new (std::nothrow) Button(window->window.ulx, window->window.uly, window->window.lrx - window->window.ulx, 14);
    Gamemanager_FlicButton->SetRFunc(GameManager_FlicButtonRFunction,
                                     reinterpret_cast<intptr_t>(Gamemanager_FlicButton));
    Gamemanager_FlicButton->RegisterButton(window->id);
    GameManager_MenuInitButtons(true);

    for (auto& control : GameManager_MenuDisplayControls) {
        window = WindowManager_GetWindow(control.window_id);
        width = window->window.lrx - window->window.ulx + 1;
        height = window->window.lry - window->window.uly + 1;
        control.image = new (std::nothrow) Image(0, 0, width, height);
        control.image->Copy(window);

        if (control.resource_id == INVALID_ID) {
            control.button = nullptr;
        } else {
            control.button = new (std::nothrow)
                Button(control.resource_id, control.resource_id, window->window.ulx, window->window.uly);
            control.button->SetFlags(0x20);
            control.button->RegisterButton(window->id);
            control.button->Enable();
        }
    }

    GameManager_DisplayControlsInitialized = true;

    /* the panel was drawn anew, without the count */
    GameManager_DrawCycleCount(true);
}

void GameManager_DrawMouseCoordinates(int32_t x, int32_t y) {
    char text[32];

    snprintf(text, sizeof(text), "%3.3i-%3.3i", x, y);
    GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_COORDINATES, text, 0xA2, 21);
}

/* Draws a box in the team colour around each landing site in \p sites: the exclusion zone that another landing site
 * must stay out of, with the site itself filled in. Drawn on top of the map after every frame.
 */
static void GameManager_DrawLandingSiteMarkers(const std::vector<std::pair<uint16_t, Point>>& sites) {
    WindowInfo* const window = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t exclude_range = ResourceManager_GetSettings()->GetNumericValue("exclude_range");
    const int32_t window_width = window->window.lrx - window->window.ulx;
    const int32_t window_height = window->window.lry - window->window.uly;

    auto to_screen_x = [](int32_t grid) {
        return static_cast<int32_t>((static_cast<int64_t>(grid) * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) /
                                    Gfx_MapScalingFactor) -
               Gfx_MapWindowUlx;
    };
    auto to_screen_y = [](int32_t grid) {
        return static_cast<int32_t>((static_cast<int64_t>(grid) * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) /
                                    Gfx_MapScalingFactor) -
               Gfx_MapWindowUly;
    };

    for (const auto& [team, site] : sites) {
        const int32_t color = ResourceManager_GetTeamDisplayColor(team);
        const int32_t ulx = std::max(0, to_screen_x(site.x - exclude_range));
        const int32_t uly = std::max(0, to_screen_y(site.y - exclude_range));
        const int32_t lrx = std::min(window_width - 1, to_screen_x(site.x + exclude_range + 1) - 1);
        const int32_t lry = std::min(window_height - 1, to_screen_y(site.y + exclude_range + 1) - 1);

        if (lrx - ulx < 4 || lry - uly < 4) {
            continue;
        }

        draw_box(window->buffer, window->width, ulx, uly, lrx, lry, color);
        draw_box(window->buffer, window->width, ulx + 1, uly + 1, lrx - 1, lry - 1, color);

        const int32_t site_ulx = std::clamp(to_screen_x(site.x), 0, window_width - 1);
        const int32_t site_uly = std::clamp(to_screen_y(site.y), 0, window_height - 1);
        const int32_t site_size = std::max(2, to_screen_x(site.x + 1) - to_screen_x(site.x));

        buf_fill(&window->buffer[site_uly * window->width + site_ulx], std::min(site_size, window_width - site_ulx),
                 std::min(site_size, window_height - site_uly), window->width, color);
    }

    win_draw_rect(window->id, &window->window);
}

/* Lets the human player pick the landing site of computer team \p team on the site selection map. The landing sites
 * chosen so far are marked with a box in their team colour and must stay out of each other's exclusion zone.
 * Escape leaves the choice to the computer.
 */
GameManager_ComputerSiteChoice GameManager_SelectComputerSite(uint16_t team) {
    const auto saved_active_turn_team = GameManager_ActiveTurnTeam;
    const int32_t exclude_range = ResourceManager_GetSettings()->GetNumericValue("exclude_range");
    const auto menu_team_names = menu_get_team_names();
    std::vector<std::pair<uint16_t, Point>> sites;
    GameManager_ComputerSiteChoice result = COMPUTER_SITE_AUTOMATIC;

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (i != team && UnitsManager_TeamInfo[i].team_type != TEAM_TYPE_NONE &&
            UnitsManager_TeamMissionSupplies[i].units.GetCount() > 0) {
            sites.emplace_back(static_cast<uint16_t>(i), UnitsManager_TeamMissionSupplies[i].starting_position);
        }
    }

    GameManager_ActiveTurnTeam = team;
    GameManager_ComputerSiteSelection = true;

    GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, 4, 0, false);
    GameManager_ProcessTick(true);
    GameManager_DrawLandingSiteMarkers(sites);

    {
        char message[400];

        snprintf(message, sizeof(message), _(d7f2), menu_team_names[team]);
        MessageManager_DrawMessage(message, MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL, true);
    }

    for (;;) {
        MouseEvent::Clear();
        GameManager_GameState = GAME_STATE_7_SITE_SELECT;
        Cursor_SetCursor(CURSOR_HAND);

        while (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
            GameManager_ProgressTurn();
            GameManager_DrawLandingSiteMarkers(sites);
        }

        if (GameManager_GameState == GAME_STATE_13_SITE_SELECTED) {
            const Point site = UnitsManager_TeamMissionSupplies[team].starting_position;
            bool overlap = false;

            for (const auto& other : sites) {
                overlap = overlap || (labs(site.x - other.second.x) <= exclude_range &&
                                      labs(site.y - other.second.y) <= exclude_range);
            }

            if (overlap) {
                MessageManager_DrawMessage(_(3a97), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);
                continue;
            }

            Ai_SetManualStartingPosition(team, site);
            result = COMPUTER_SITE_PICKED;

        } else if (GameManager_GameState == GAME_STATE_14_EXIT_SITE_SELECT) {
            SDL_Log("Site select: the computer chooses the landing site of team %i.", team);

            GameManager_GameState = GAME_STATE_13_SITE_SELECTED;

        } else {
            result = COMPUTER_SITE_ABORT;
        }

        break;
    }

    MessageManager_ClearMessageBox();

    GameManager_ComputerSiteSelection = false;
    GameManager_ActiveTurnTeam = saved_active_turn_team;
    GameManager_UpdateDrawBounds();

    return result;
}

bool GameManager_HandleProximityOverlaps() {
    bool flag;

    do {
        flag = false;

        for (int32_t team = PLAYER_TEAM_MAX - 1; team >= PLAYER_TEAM_RED; --team) {
            if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER &&
                (UnitsManager_TeamMissionSupplies[team].proximity_alert_ack == 2 ||
                 UnitsManager_TeamMissionSupplies[team].proximity_alert_ack == 3)) {
                flag = true;

                GameManager_PlayerTeam = team;
                GameManager_ActiveTurnTeam = team;

                GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, 4, 0, false);
                GameManager_ProcessTick(true);
                GameManager_DrawSelectSiteMessage(team);

                if (!GameManager_SelectSite(team)) {
                    return false;
                }
            }
        }
    } while (flag);

    return true;
}

void GameManager_SetUnitOrder(const UnitOrderType order, const UnitOrderStateType state, UnitInfo* unit, int32_t grid_x,
                              int32_t grid_y, const UnitInfo::OrderContext& context) {
    UnitInfo::OrderContext order_context = context;

    GameManager_DeinitPopupButtons(false);

    /* an order of the player ends the chained Path builds of an engineer (item 205) */
    PathChain_End(unit);

    /* the unit is on sentry, or attacks and was on sentry before (turrets, item 144) */
    const bool from_sentry = SentryFire_IsAttackFromSentry(unit);

    if (order == ORDER_MOVE_TO_ATTACK) {
        UnitInfo* target = Access_GetAttackTarget(unit, grid_x, grid_y);

        if (target) {
            order_context.enemy = target;

        } else {
            if (unit->shots > 0) {
                UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_FIRE, ORDER_STATE_INIT,
                                         {.fire_on = Point(grid_x, grid_y)});
            }

            return;
        }
    }

    order_context.move_to = Point(grid_x, grid_y);

    // a unit that does not take the order keeps its group, its auto modes and its tasks
    if (OrderGate_AdmitRequest(unit, ORDER_REQUEST_COMMAND, order, state)) {
        if (order == ORDER_MOVE_TO_UNIT) {
            unit->ClearUnitList();
        }

        unit->auto_survey = false;
        AutoBulldozer_Stop(unit);
        AutoRepair_Stop(unit);
        AutoSupply_Stop(unit);
        AutoScout_Stop(unit);
        Follow_Stop(unit);
        unit->RemoveTasks();

        /* items 144 to 147: a new order ends the BLD ATK mode, an attack of a unit that was on sentry remembers it */
        SentryFire_OrderGiven(unit, order == ORDER_MOVE_TO_ATTACK && from_sentry);

        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, order, state, order_context);
    }

    if (GameManager_SelectedUnit == unit) {
        GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);
    }
}

void GameManager_OrderAttack(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    unit->move_to_grid_x = grid_x;
    unit->move_to_grid_y = grid_y;

    GameManager_SetUnitOrder(ORDER_MOVE_TO_ATTACK, ORDER_STATE_EXECUTING_ORDER, unit, grid_x, grid_y);
}

bool GameManager_IsValidStartingPosition(int32_t grid_x, int32_t grid_y) {
    Point point;

    if (grid_x < 1 || grid_y < 1 || (grid_x + 3) > ResourceManager_MapSize.x ||
        (grid_y + 3) > ResourceManager_MapSize.y) {
        return false;
    }

    for (point.x = grid_x - 1; point.x < grid_x + 3; ++point.x) {
        for (point.y = grid_y - 1; point.y < grid_y + 3; ++point.y) {
            if (Access_GetModifiedSurfaceType(point.x, point.y) != SURFACE_TYPE_LAND) {
                return false;
            }
        }
    }

    return true;
}

/* The "start_site_parity_button" and "start_site_parity" preferences (item 133): while a landing site is picked, 1 only
 * lets the sites through whose mining station lines up with the emphasized grid lines of "grid_emphasis" 1 (Even), 2
 * those of 2 (Odd). The emphasis marks the lines at the left and top edge of the squares whose column or row is of the
 * parity (0-based, as the map is indexed: line x is the left edge of square x); the mining station takes the squares
 * x and x + 1, so both of its outer edges are emphasized lines (x and x + 2) when its upper left square x, y is of that
 * parity in both directions. The label shows the squares from 1, so the sites of Even show odd numbers.
 */
int32_t GameManager_GetSiteParity() {
    const auto settings = ResourceManager_GetSettings();

    if (!settings->GetNumericValue("start_site_parity_button", 1)) {
        return 0;
    }

    return std::clamp<int32_t>(settings->GetNumericValue("start_site_parity", 0), 0, 2);
}

bool GameManager_IsPickableStartingPosition(int32_t grid_x, int32_t grid_y) {
    const int32_t parity = GameManager_GetSiteParity();

    return GameManager_IsValidStartingPosition(grid_x, grid_y) &&
           (parity == 0 || ((grid_x & 1) == parity - 1 && (grid_y & 1) == parity - 1));
}

/* The button of the site screen cycles All, Even, Odd; Even and Odd also set the grid lines that are emphasized, All
 * leaves them as they were.
 */
static void GameManager_CycleSiteParity() {
    const auto settings = ResourceManager_GetSettings();
    const int32_t parity = (GameManager_GetSiteParity() + 1) % 3;

    settings->SetNumericValue("start_site_parity", parity);

    if (parity != 0) {
        settings->SetNumericValue("grid_emphasis", parity);
    }

    (void)settings->Save();

    GameManager_LandingSequence.UpdateParityButton();
}

/* The site under the mouse moved to the nearest one that the parity allows (item 133): a square of the wrong parity in
 * a direction goes to the neighbor on the side of the mouse, or to the other one if that is no site. Without a site the
 * square stays, the cursor says so.
 */
static Point GameManager_SnapSite(int32_t grid_x, int32_t grid_y, bool is_right_half, bool is_lower_half) {
    const int32_t parity = GameManager_GetSiteParity();

    if (parity == 0 || GameManager_IsPickableStartingPosition(grid_x, grid_y)) {
        return Point(grid_x, grid_y);
    }

    const auto options = [parity](int32_t position, bool is_far_half, int32_t* values) {
        if ((position & 1) == parity - 1) {
            values[0] = position;

            return 1;
        }

        values[0] = position + (is_far_half ? 1 : -1);
        values[1] = position + (is_far_half ? -1 : 1);

        return 2;
    };

    int32_t xs[2];
    int32_t ys[2];
    const int32_t x_count = options(grid_x, is_right_half, xs);
    const int32_t y_count = options(grid_y, is_lower_half, ys);

    /* the nearest first: the preferred neighbor in both directions, then in one of them, then the far ones */
    for (int32_t rank = 0; rank <= 2; ++rank) {
        for (int32_t i = 0; i < x_count; ++i) {
            for (int32_t j = 0; j < y_count; ++j) {
                if (i + j == rank && GameManager_IsPickableStartingPosition(xs[i], ys[j])) {
                    return Point(xs[i], ys[j]);
                }
            }
        }
    }

    return Point(grid_x, grid_y);
}

/* the name line of a remembered building or mine: what it is and when it was last seen, empty for none */
static std::string GameManager_GetFogMarkText(int32_t grid_x, int32_t grid_y) {
    const FogMark* const mark = DrawMap_FindFogMark(Point(grid_x, grid_y));
    char text[100];

    if (!mark) {
        return {};
    }

    const char* const name = ResourceManager_GetUnit(mark->unit_type).GetSingularName().data();
    const ResourceID panel = GameManager_MenuDisplayControls[MENU_DISPLAY_CONTROL_UNIT_DESCRIPTION].resource_id;
    const auto* const image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(panel));

    if (mark->turn >= GameManager_TurnCounter) {
        SDL_snprintf(text, sizeof(text), _(e29e), name);

    } else {
        SDL_snprintf(text, sizeof(text), _(e29f), name, mark->turn);
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    /* the panel has one line, and some names are long in some languages */
    if (image && Text_GetWidth(text) > image->width - 8) {
        SDL_snprintf(text, sizeof(text), "%s (%d)", name, mark->turn);
    }

    return text;
}

uint8_t GameManager_GetWindowCursor(int32_t grid_x, int32_t grid_y) {
    UnitInfo* team_unit =
        Access_GetCellTeamUnit(GameManager_SelectedUnit.Get(), grid_x, grid_y, GameManager_PlayerTeam);
    UnitInfo* unit_under_cursor = team_unit;

    if (!unit_under_cursor) {
        unit_under_cursor = Access_GetEnemyUnit(GameManager_PlayerTeam, grid_x, grid_y, SELECTABLE);
    }

    /* item 356: "(+1)" after the name tells that another click goes on to one more unit of the square */
    const int32_t unit_count =
        unit_under_cursor ? Access_GetCellSelectionCount(grid_x, grid_y, GameManager_PlayerTeam) : 0;

    /* items 322 and 357: a building or mine that the player only remembers */
    static std::string last_memory_text;
    const std::string memory_text = unit_under_cursor ? std::string() : GameManager_GetFogMarkText(grid_x, grid_y);

    if (GameManager_UnitUnderMouseCursor != unit_under_cursor || GameManager_UnitsUnderMouseCursor != unit_count ||
        memory_text != last_memory_text) {
        char text[100];

        last_memory_text = memory_text;
        SDL_utf8strlcpy(text, memory_text.c_str(), sizeof(text));

        if (unit_under_cursor) {
            unit_under_cursor->GetDisplayName(text, sizeof(text));

            if (unit_count > 1) {
                Text_AppendUtf8(text, std::format(" (+{})", unit_count - 1).c_str(), sizeof(text));
            }
        }

        GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_UNIT_DESCRIPTION, text, 0xA2);

        GameManager_UnitUnderMouseCursor = unit_under_cursor;
        GameManager_UnitsUnderMouseCursor = unit_count;
    }

    GameManager_MousePosition.x = grid_x;
    GameManager_MousePosition.y = grid_y;

    if (GameManager_MousePosition.x >= ResourceManager_MapSize.x ||
        GameManager_MousePosition.y >= ResourceManager_MapSize.y) {
        return CURSOR_HAND;
    }

    if (!GameManager_IsPlayerTurn() && !GameManager_ComputerSiteSelection) {
        uint8_t result;

        if (team_unit) {
            result = CURSOR_FRIEND;

        } else {
            result = CURSOR_UNIT_NO_GO;
        }

        return result;
    }

    if (QuickBuild_MenuActive) {
        return CURSOR_HAND;
    }

    if (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
        uint8_t result;

        if (GameManager_IsPickableStartingPosition(grid_x, grid_y)) {
            result = CURSOR_UNIT_GO;

        } else if (GameManager_MousePosition.x >= ResourceManager_MapSize.x ||
                   GameManager_MousePosition.y >= ResourceManager_MapSize.y) {
            result = CURSOR_HAND;

        } else {
            result = CURSOR_UNIT_NO_GO;
        }

        return result;
    }

    if (GameManager_RenderState != 0) {
        if (GameManager_MousePosition2.x != GameManager_MouseX || GameManager_MousePosition2.y != GameManager_MouseY) {
            if (GameManager_RenderState == 1) {
                if ((labs(GameManager_MousePosition2.x - GameManager_MouseX) > 16) ||
                    (labs(GameManager_MousePosition2.y - GameManager_MouseY) > 16)) {
                    GameManager_RenderState = 2;
                }
            }

            if (GameManager_RenderState == 2) {
                GameManager_MousePosition2.x = GameManager_MouseX;
                GameManager_MousePosition2.y = GameManager_MouseY;

                GameManager_RenderEnable = true;
                GameManager_RenderFlag1 = true;

                GameManager_ManagePlayerAction();
            }
        }

        if (GameManager_RenderState == 2) {
            return CURSOR_HAND;
        }
    }

    /* item 118: the player picks the rally point of the selected factory, every square of the map is one */
    if (FactoryRally_IsPicking(GameManager_SelectedUnit.Get())) {
        return FactoryRally_GetPickCursor(&*GameManager_SelectedUnit, grid_x, grid_y);
    }

    /* item 241: the player picks more lines for the series of the selected builder */
    if (SeriesCont_IsPicking(GameManager_SelectedUnit.Get())) {
        return SeriesCont_GetPickCursor(&*GameManager_SelectedUnit, grid_x, grid_y);
    }

    /* item 42: the player picks the unit to follow, only an own mobile unit is a choice */
    if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->follow_pick) {
        return Follow_GetPickCursor(&*GameManager_SelectedUnit, grid_x, grid_y);
    }

    /* item 54: the player picks the corners of the work area of the selected unit, every square is one */
    if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->area_mode) {
        return CURSOR_WAY;
    }

    if (GameManager_SelectedUnit == nullptr ||
        !OrderGate_Admit(&*GameManager_SelectedUnit, ORDER_ISSUER_PLAYER, GameManager_PlayerTeam)) {
        uint8_t result;

        if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit == team_unit &&
            !GameManager_SelectedUnit->IsDisabled()) {
            result = CURSOR_UNIT_NO_GO;

        } else if (GameManager_SelectedUnit != nullptr && team_unit && GameManager_SelectedUnit->GetUnitList() &&
                   GameManager_SelectedUnit->GetUnitList() == team_unit->GetUnitList()) {
            result = CURSOR_UNIT_NO_GO;

        } else if (team_unit && !(team_unit->flags & GROUND_COVER)) {
            result = CURSOR_FRIEND;

        } else {
            result = CURSOR_UNIT_NO_GO;
        }

        return result;
    }

    if (Access_IsGroupOrderInterrupted(&*GameManager_SelectedUnit)) {
        uint8_t result;

        if (team_unit && team_unit->GetUnitList() == GameManager_SelectedUnit->GetUnitList()) {
            result = CURSOR_UNIT_NO_GO;

        } else if (team_unit && !(team_unit->flags & GROUND_COVER)) {
            result = CURSOR_FRIEND;

        } else {
            result = CURSOR_UNIT_NO_GO;
        }

        return result;
    }

    if ((GameManager_SelectedUnit->GetOrder() == ORDER_BUILD ||
         GameManager_SelectedUnit->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING) &&
        (GameManager_SelectedUnit->flags & MOBILE_LAND_UNIT)) {
        return GameManager_GetBuilderUnitCursor(&*GameManager_SelectedUnit, grid_x, grid_y, team_unit);
    }

    if (GameManager_SelectedUnit->GetOrder() == ORDER_IDLE && !(GameManager_SelectedUnit->flags & STATIONARY)) {
        return GameManager_GetAirUnitCursor(&*GameManager_SelectedUnit, grid_x, grid_y, team_unit);
    }

    if (GameManager_SelectedUnit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER) {
        UnitInfo* enemy;

        enemy = Access_GetEnemyUnit(GameManager_PlayerTeam, grid_x, grid_y, SELECTABLE);

        if (enemy && !Access_IsValidAttackTarget(GameManager_SelectedUnit.Get(), enemy, Point(grid_x, grid_y))) {
            enemy = Access_GetAttackTarget(GameManager_SelectedUnit.Get(), grid_x, grid_y);
        }

        if (enemy && enemy->GetUnitType() != CNCT_4W &&
            (!(enemy->flags & GROUND_COVER) || enemy->GetUnitType() == LANDMINE || enemy->GetUnitType() == SEAMINE) &&
            Access_IsValidAttackTarget(GameManager_SelectedUnit.Get(), enemy, Point(grid_x, grid_y))) {
            uint8_t result;

            result = GameManager_GetMilitaryCursor(enemy, grid_x, grid_y);

            if (result != CURSOR_UNIT_NO_GO || !team_unit) {
                return result;
            }
        }
    }

    if (GameManager_SelectedUnit->targeting_mode) {
        uint8_t result;

        if (GameManager_SelectedUnit == team_unit) {
            result = CURSOR_FRIEND;

        } else if (GameManager_SelectedUnit->shots == 0) {
            result = CURSOR_UNIT_NO_GO;

        } else if (!Access_IsWithinAttackRange(&*GameManager_SelectedUnit, grid_x, grid_y,
                                               GameManager_SelectedUnit->GetBaseValues()->GetAttribute(ATTRIB_RANGE))) {
            result = CURSOR_UNIT_NO_GO;

        } else if (team_unit &&
                   !Access_IsValidAttackTarget(&*GameManager_SelectedUnit, team_unit, Point(grid_x, grid_y))) {
            result = CURSOR_UNIT_NO_GO;

        } else {
            unit_under_cursor = team_unit;

            if (!unit_under_cursor) {
                unit_under_cursor = Access_GetAttackTarget(&*GameManager_SelectedUnit, grid_x, grid_y);

                if (!unit_under_cursor) {
                    unit_under_cursor = Access_GetEnemyUnit(GameManager_PlayerTeam, grid_x, grid_y, SELECTABLE);
                }
            }

            Cursor_DrawAttackPowerCursor(&*GameManager_SelectedUnit, unit_under_cursor, CURSOR_ENEMY);

            result = CURSOR_ENEMY;
        }

        return result;
    }

    if (GameManager_SelectedUnit->enter_mode) {
        uint8_t result;

        if (GameManager_SelectedUnit == team_unit) {
            result = CURSOR_FRIEND;

        } else {
            if (Access_GetReceiverUnit(&*GameManager_SelectedUnit, grid_x, grid_y)) {
                result = CURSOR_UNIT_GO;

            } else {
                result = CURSOR_UNIT_NO_GO;
            }
        }

        return result;
    }

    {
        uint32_t flags;
        uint8_t result;

        flags = GameManager_SelectedUnit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT | STATIONARY);

        switch (flags) {
            case MOBILE_AIR_UNIT: {
                if (GameManager_SelectedUnit->cursor == CURSOR_ARROW_SW &&
                    GameManager_SelectedUnit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER) {
                    if (GameManager_SelectedUnit->storage <
                        GameManager_SelectedUnit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE)) {
                        GameManager_Unit = Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, MOBILE_LAND_UNIT);

                        if (GameManager_Unit &&
                            UnitsManager_IsWaitingPassenger(&*GameManager_SelectedUnit, GameManager_Unit) &&
                            !Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, MOBILE_AIR_UNIT)) {
                            return CURSOR_LOAD;
                        }

                        /* an air transport lands on the square of a builder that waits in its finished building */
                        UnitInfo* const builder =
                            GameManager_SelectedUnit->GetUnitType() == AIRTRANS
                                ? BuilderPickup_GetWaitingBuilder(grid_x, grid_y, GameManager_PlayerTeam)
                                : nullptr;

                        if (builder && !Access_GetTeamUnit(builder->grid_x, builder->grid_y, GameManager_PlayerTeam,
                                                           MOBILE_AIR_UNIT)) {
                            GameManager_Unit = builder;

                            return CURSOR_LOAD;
                        }
                    }
                }

                if (team_unit && team_unit->GetUnitType() != LANDPAD && !(team_unit->flags & GROUND_COVER)) {
                    result = CURSOR_FRIEND;

                } else if (GameManager_IsShiftKeyPressed) {
                    result = CURSOR_WAY;

                } else {
                    result = CURSOR_UNIT_GO;
                }
            } break;

            case MOBILE_LAND_UNIT:
            case MOBILE_SEA_UNIT:
            case (MOBILE_SEA_UNIT | MOBILE_LAND_UNIT): {
                result = GameManager_GetUnitActionCursor(&*GameManager_SelectedUnit, grid_x, grid_y, team_unit);
            } break;

            case STATIONARY: {
                if (GameManager_SelectedUnit->cursor == CURSOR_ARROW_SW) {
                    if (GameManager_SelectedUnit->storage <
                        GameManager_SelectedUnit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE)) {
                        switch (GameManager_SelectedUnit->GetUnitType()) {
                            case DEPOT: {
                                GameManager_Unit =
                                    Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, MOBILE_LAND_UNIT);

                                if (GameManager_Unit &&
                                    UnitsManager_IsWaitingPassenger(&*GameManager_SelectedUnit, GameManager_Unit) &&
                                    GameManager_Unit->GetUnitType() != COMMANDO &&
                                    GameManager_Unit->GetUnitType() != INFANTRY) {
                                    return CURSOR_LOAD;
                                }
                            } break;

                            case HANGAR: {
                                GameManager_Unit =
                                    Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, MOBILE_AIR_UNIT);

                                if (GameManager_Unit &&
                                    UnitsManager_IsWaitingPassenger(&*GameManager_SelectedUnit, GameManager_Unit)) {
                                    return CURSOR_LOAD;
                                }
                            } break;

                            case DOCK: {
                                GameManager_Unit =
                                    Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, MOBILE_SEA_UNIT);

                                if (GameManager_Unit && !(GameManager_Unit->flags & MOBILE_LAND_UNIT) &&
                                    UnitsManager_IsWaitingPassenger(&*GameManager_SelectedUnit, GameManager_Unit)) {
                                    return CURSOR_LOAD;
                                }
                            } break;

                            case BARRACKS: {
                                GameManager_Unit =
                                    Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, MOBILE_LAND_UNIT);

                                if (GameManager_Unit &&
                                    UnitsManager_IsWaitingPassenger(&*GameManager_SelectedUnit, GameManager_Unit) &&
                                    (GameManager_Unit->GetUnitType() == COMMANDO ||
                                     GameManager_Unit->GetUnitType() == INFANTRY)) {
                                    return CURSOR_LOAD;
                                }
                            } break;
                        }
                    }
                }

                if (GameManager_SelectedUnit->cursor != CURSOR_HIDDEN) {
                    GameManager_Unit = Access_GetUnit2(grid_x, grid_y, GameManager_PlayerTeam);

                    if (GameManager_Unit &&
                        (GameManager_IsValidTransferTarget(GameManager_Unit, &*GameManager_SelectedUnit) ||
                         (GameManager_SelectedUnit->cursor == CURSOR_ARROW_NE &&
                          TransferProxy_Reaches(&*GameManager_SelectedUnit, GameManager_Unit)))) {
                        switch (GameManager_SelectedUnit->cursor) {
                            case CURSOR_ARROW_NE: {
                                if (GameManager_GetTransferPartner(&*GameManager_SelectedUnit, GameManager_Unit) ||
                                    UnitsManager_IsOfferedPartner(&*GameManager_SelectedUnit, GameManager_Unit,
                                                                  ORDER_TRANSFER)) {
                                    return CURSOR_TRANSFER;
                                }
                            } break;

                            case CURSOR_ARROW_S: {
                                if (UnitsManager_IsOfferedPartner(&*GameManager_SelectedUnit, GameManager_Unit,
                                                                  ORDER_RELOAD)) {
                                    return CURSOR_RELOAD;
                                }
                            } break;
                        }
                    }
                }

                if (team_unit) {
                    return CURSOR_FRIEND;
                } else {
                    return CURSOR_UNIT_NO_GO;
                }
            } break;

            default: {
                result = CURSOR_UNIT_NO_GO;
            } break;
        }

        return result;
    }
}

/* Checks if none of the squares around the site is free for the builder to leave to. Units that can move away do not
 * count (AccessModifier_NoModifiers), terrain and stationary units do. Buildings that are under construction are
 * units of their own and block as well. \p blocked is a site about to be built on that blocks too (lrx/lry exclusive).
 */
bool GameManager_IsBuilderTrapped(UnitInfo* unit, int32_t grid_x, int32_t grid_y, ResourceID unit_type,
                                  const Rect* blocked) {
    const int32_t size = (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) ? 2 : 1;

    for (int32_t y = grid_y - 1; y <= grid_y + size; ++y) {
        for (int32_t x = grid_x - 1; x <= grid_x + size; ++x) {
            const bool is_site = x >= grid_x && x < grid_x + size && y >= grid_y && y < grid_y + size;
            const bool is_blocked =
                blocked && x >= blocked->ulx && x < blocked->lrx && y >= blocked->uly && y < blocked->lry;

            if (!is_site && !is_blocked && x >= 0 && x < ResourceManager_MapSize.x && y >= 0 &&
                y < ResourceManager_MapSize.y &&
                Access_IsAccessible(unit->GetUnitType(), unit->team, x, y, AccessModifier_NoModifiers)) {
                return false;
            }
        }
    }

    return true;
}

/* The upper left square of the building that \p builder builds or has finished. A constructor at work on a 2x2
 * building stands on whichever of its four squares it came from (grid_x/grid_y), with its center on the corner that
 * the four squares share, so the site comes from that position; a finished building gives it directly.
 */
static Point GameManager_GetBuilderSiteOrigin(UnitInfo* builder, int32_t size) {
    if (size > 1) {
        if (UnitInfo* const parent = builder->GetParent(); parent && (parent->flags & BUILDING)) {
            return Point(parent->grid_x, parent->grid_y);
        }

        for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
             it != it_end; ++it) {
            if ((*it).GetUnitType() == LRGTAPE && (*it).GetParent() == builder) {
                return Point((*it).grid_x, (*it).grid_y);
            }
        }

        if (UnitInfo* const building = Access_GetTeamBuilding(builder->team, builder->grid_x, builder->grid_y);
            building && (building->flags & BUILDING)) {
            return Point(building->grid_x, building->grid_y);
        }

        return Point(builder->x / GFX_MAP_TILE_SIZE - 1, builder->y / GFX_MAP_TILE_SIZE - 1);
    }

    return Point(builder->grid_x, builder->grid_y);
}

/* A constructor or engineer of the team of \p unit that is building next to the site of a new \p unit_type at
 * \p grid_x, \p grid_y and that still has a way out now but none once the new building stands, or nullptr.
 */
UnitInfo* GameManager_FindBuilderTrappedBy(UnitInfo* unit, int32_t grid_x, int32_t grid_y, ResourceID unit_type,
                                           ResourceID* built_type_out) {
    const int32_t size = (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) ? 2 : 1;
    Rect site;

    rect_init(&site, grid_x, grid_y, grid_x + size, grid_y + size);

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* builder = it->Get();

        if (builder == unit || builder->team != unit->team ||
            (builder->GetUnitType() != CONSTRCT && builder->GetUnitType() != ENGINEER)) {
            continue;
        }

        const bool is_building_or_ready =
            builder->GetOrder() == ORDER_BUILD && (builder->GetOrderState() == ORDER_STATE_BUILD_IN_PROGRESS ||
                                                   builder->GetOrderState() == ORDER_STATE_UNIT_READY);
        const bool is_entering_tape =
            builder->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING && builder->GetBuildList()->GetCount() > 0;

        if ((!is_building_or_ready && !is_entering_tape) || ConstructorBlocks_IsWaitingInBlock(builder)) {
            continue;
        }

        /* A builder whose building is finished (it waits to be moved off) has an empty build list; its parent is the
         * ORDER_IDLE / ORDER_STATE_BUILDING_READY building it finished (which Access_GetTeamBuilding skips, item 249).
         */
        ResourceID built_type = INVALID_ID;

        if (builder->GetBuildList()->GetCount() > 0) {
            built_type = builder->GetConstructedUnitType();

        } else if (UnitInfo* const parent = builder->GetParent();
                   parent && (parent->flags & STATIONARY) &&
                   !ConstructorBlocks_IsBlockUnitType(parent->GetUnitType())) {
            built_type = parent->GetUnitType();

        } else if (UnitInfo* const building = Access_GetTeamBuilding(builder->team, builder->grid_x, builder->grid_y);
                   building && !(building->flags & (GROUND_COVER | CONNECTOR_UNIT))) {
            built_type = building->GetUnitType();
        }

        /* ground covers and 2x2 road/bridge/platform blocks leave the builder free to drive across them */
        if (built_type == INVALID_ID || ConstructorBlocks_IsBlock(builder, built_type) ||
            (ResourceManager_GetUnit(built_type).GetFlags() & (GROUND_COVER | CONNECTOR_UNIT))) {
            continue;
        }

        const int32_t built_size = (ResourceManager_GetUnit(built_type).GetFlags() & BUILDING) ? 2 : 1;
        const Point origin = GameManager_GetBuilderSiteOrigin(builder, built_size);

        /* only builders right next to the new site */
        if (origin.x + built_size < site.ulx || origin.x > site.lrx || origin.y + built_size < site.uly ||
            origin.y > site.lry) {
            continue;
        }

        if (!GameManager_IsBuilderTrapped(builder, origin.x, origin.y, built_type) &&
            GameManager_IsBuilderTrapped(builder, origin.x, origin.y, built_type, &site)) {
            *built_type_out = built_type;

            return builder;
        }
    }

    return nullptr;
}

bool GameManager_ConfirmTrappedBuilders(UnitInfo* unit, int32_t grid_x, int32_t grid_y, ResourceID unit_type,
                                        const Rect* square) {
    if (unit->team != GameManager_PlayerTeam ||
        !ResourceManager_GetSettings()->GetNumericValue("warn_trapped_builder")) {
        return true;
    }

    char message[300];

    if (GameManager_IsBuilderTrapped(unit, grid_x, grid_y, unit_type, square)) {
        snprintf(message, sizeof(message), _(d774),
                 ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(),
                 ResourceManager_GetUnit(unit_type).GetSingularName().data());

        return OKCancelMenu_Menu(message);
    }

    /* The new building can also take the last way out of a builder at work next to it. A tape lies on the site while
     * it is chosen and must not count as already blocking the builder's way out there.
     */
    ResourceID trapped_type = INVALID_ID;
    UnitInfo* trapped;

    {
        const MapHashIgnore ignore{GameManager_TempTape ? &*GameManager_TempTape : nullptr};

        trapped = GameManager_FindBuilderTrappedBy(unit, grid_x, grid_y, unit_type, &trapped_type);
    }

    if (trapped) {
        snprintf(message, sizeof(message), _(d8a6),
                 ResourceManager_GetUnit(trapped->GetUnitType()).GetSingularName().data(),
                 ResourceManager_GetUnit(trapped_type).GetSingularName().data(),
                 ResourceManager_GetUnit(unit_type).GetSingularName().data());

        return OKCancelMenu_Menu(message);
    }

    return true;
}

void GameManager_SetSquareBuild(bool square_build) { GameManager_SquareBuild = square_build; }

void GameManager_SetSeriesMode(int32_t mode) {
    GameManager_SeriesMode = mode;
    GameManager_SeriesSites.clear();
    GameManager_SeriesSitesFree = false;
    GameManager_SeriesChainSites.clear();
    GameManager_SeriesChainCounts.clear();
}

/* The site selection of \p unit is for a series of buildings of a constructor (item 150). */
static bool GameManager_IsSeriesBuild(UnitInfo* unit) {
    return GameManager_SeriesMode != 0 && unit->GetUnitType() == CONSTRCT && GameManager_TempTape != nullptr &&
           GameManager_TempTape->GetUnitType() == LRGTAPE;
}

/* The cursor of the site selection of a series: the sites that the mouse reaches from the constructor are kept for the
 * preview and the order, the cursor is the no-go cursor when the mouse is beside them or one of them is blocked.
 */
static int32_t GameManager_GetSeriesCursor(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    const ResourceID unit_type = unit->GetConstructedUnitType();

    /* item 205b: the next line of a chain starts next to the last site picked so far */
    if (!GameManager_SeriesChainSites.empty() && GameManager_SeriesMode == 1) {
        const std::vector<SeriesSite> chained =
            BuilderSeries_GetChainLine(GameManager_SeriesChainSites.back(), grid_x, grid_y);
        const bool is_on_line = !chained.empty() && BuilderSeries_Covers(chained, grid_x, grid_y);

        if (!chained.empty()) {
            UnitsManager_MoveUnit(&*GameManager_TempTape, chained.back().x, chained.back().y);
        }

        /* the tape does not block the sites, as for the first line */
        bool is_free;

        {
            const MapHashIgnore ignore{&*GameManager_TempTape};

            is_free = ConstructorSeries_AreSitesFree(unit, unit_type, chained, true);
        }

        GameManager_SeriesSites = chained;
        GameManager_SeriesSitesFree =
            is_on_line && is_free &&
            (ConstructorSeries_HasWork(unit, unit_type, chained) ||
             ConstructorSeries_HasWork(unit, unit_type, GameManager_SeriesChainSites)) &&
            std::none_of(chained.begin(), chained.end(), [](const SeriesSite& site) {
                return std::find(GameManager_SeriesChainSites.begin(), GameManager_SeriesChainSites.end(), site) !=
                       GameManager_SeriesChainSites.end();
            });

        return GameManager_SeriesSitesFree ? CURSOR_MAP2 : CURSOR_UNIT_NO_GO;
    }

    std::vector<SeriesSite> sites = GameManager_SeriesMode == 2
                                        ? BuilderSeries_GetSquare(unit->grid_x, unit->grid_y, grid_x, grid_y)
                                        : BuilderSeries_GetLine(unit->grid_x, unit->grid_y, grid_x, grid_y);
    const bool is_on_sites = BuilderSeries_Covers(sites, grid_x, grid_y);

    if (sites.empty() || !is_on_sites) {
        /* beside the line: the first site only, nothing to pick */
        sites = BuilderSeries_GetLine(unit->grid_x, unit->grid_y, unit->grid_x, unit->grid_y);
    }

    UnitsManager_MoveUnit(&*GameManager_TempTape, sites[0].x, sites[0].y);

    bool is_free;

    {
        const MapHashIgnore ignore{&*GameManager_TempTape};

        is_free = ConstructorSeries_AreSitesFree(unit, unit_type, sites, true);
    }

    GameManager_SeriesSites = sites;
    /* item 244: sites that need nothing are passed over, but not all of them */
    GameManager_SeriesSitesFree = is_free && is_on_sites && ConstructorSeries_HasWork(unit, unit_type, sites);

    return GameManager_SeriesSitesFree ? CURSOR_MAP2 : CURSOR_UNIT_NO_GO;
}

/* The site selection of \p unit is for a 2x2 square around the engineer. */
bool GameManager_IsSquareBuild(UnitInfo* unit) {
    return GameManager_SquareBuild &&
           (unit->GetUnitType() == ENGINEER ||
            (unit->GetUnitType() == CONSTRCT && unit->GetBuildList()->GetCount() > 0 &&
             !ConstructorBlocks_IsLargeSite(unit, unit->GetConstructedUnitType()))) &&
           GameManager_TempTape != nullptr && GameManager_TempTape->GetUnitType() == LRGTAPE;
}

/* The squares of a 2x2 square are judged one by one like the square of the path tape of an engineer, see
 * UnitsManager_MoveUnitAndParent(). The tape and the engineer do not block themselves. A square with the item to be
 * built already on it is not accessible, as in a path.
 */
bool GameManager_IsSquareBuildAccessible(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    const ResourceID unit_type = unit->GetConstructedUnitType();
    bool result = true;
    const MapHashIgnore ignore{&*GameManager_TempTape, unit};

    const bool auto_rb = AutoRoadBridge_IsActive(unit);
    int32_t buildable = 0;

    for (int32_t y = grid_y; y <= grid_y + 1 && result; ++y) {
        for (int32_t x = grid_x; x <= grid_x + 1 && result; ++x) {
            if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                Access_GetModifiedSurfaceType(x, y) == SURFACE_TYPE_AIR) {
                result = false;

            } else if (auto_rb ? AutoRoadBridge_IsSquareAccessible(unit->team, x, y)
                               : Access_IsAccessible(unit_type, unit->team, x, y, AccessModifier_SameClassBlocks)) {
                ++buildable;

            } else if (!TerrainSkip_IsSkippable(unit->team, unit_type, auto_rb, x, y)) {
                /* item 244: a square that already has the item (or is land under a water platform) is skipped */
                result = false;
            }
        }
    }

    return result && buildable > 0;
}

/* Item 244: a line of roads, bridges, water platforms or connectors of an engineer, from \p origin to \p end (without
 * \p origin when it is the end of the line before), has a square to build on: the squares that already have the item,
 * or are land under a water platform, are skipped, a line of only such squares is nothing to build. Other items are not
 * judged here (the original game).
 */
static bool GameManager_IsPathLineBuildable(UnitInfo* unit, Point origin, Point end, bool skip_origin) {
    const ResourceID unit_type = unit->GetConstructedUnitType();
    const bool auto_rb = AutoRoadBridge_IsActive(unit);

    if (!auto_rb && !TerrainSkip_IsLineType(unit_type)) {
        return true;
    }

    const int32_t dx = (end.x > origin.x) - (end.x < origin.x);
    const int32_t dy = (end.y > origin.y) - (end.y < origin.y);
    Point square = origin;
    bool result = false;

    if (skip_origin) {
        if (origin == end) {
            return false;
        }

        square.x += dx;
        square.y += dy;
    }

    const MapHashIgnore ignore{&*GameManager_TempTape, unit};

    while (!result) {
        result = square.x >= 0 && square.y >= 0 && square.x < ResourceManager_MapSize.x &&
                 square.y < ResourceManager_MapSize.y &&
                 (auto_rb ? AutoRoadBridge_IsSquareAccessible(unit->team, square.x, square.y)
                          : Access_IsAccessible(unit_type, unit->team, square.x, square.y,
                                                AccessModifier_SameClassBlocks));

        if (square == end) {
            break;
        }

        square.x += dx;
        square.y += dy;
    }

    return result;
}

/* item 242: clicking again on the end square of the last chained segment removes that segment instead of aborting */
static bool GameManager_PopLastChainSegment(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    if (!unit || unit->GetOrderState() != ORDER_STATE_SELECT_SITE || GameManager_TempTape == nullptr) {
        return false;
    }

    if (!GameManager_PathChainEnds.empty() && unit->GetUnitType() == ENGINEER && !GameManager_IsSquareBuild(unit) &&
        !GameManager_IsSeriesBuild(unit) && grid_x == GameManager_PathChainEnds.back().x &&
        grid_y == GameManager_PathChainEnds.back().y) {
        GameManager_PathChainEnds.pop_back();

        const Point origin =
            GameManager_PathChainEnds.empty() ? Point(unit->grid_x, unit->grid_y) : GameManager_PathChainEnds.back();

        UnitsManager_MoveUnit(&*GameManager_TempTape, origin.x, origin.y);
        ResourceManager_GetSoundManager().PlaySfx(KCARG0);
        GameManager_UpdateDrawBounds();

        return true;
    }

    if (!GameManager_SeriesChainSites.empty() && GameManager_IsSeriesBuild(unit) && GameManager_SeriesMode == 1 &&
        BuilderSeries_Covers({GameManager_SeriesChainSites.back()}, grid_x, grid_y)) {
        const size_t count = GameManager_SeriesChainCounts.empty()
                                 ? 1
                                 : std::min(GameManager_SeriesChainCounts.back(), GameManager_SeriesChainSites.size());

        if (!GameManager_SeriesChainCounts.empty()) {
            GameManager_SeriesChainCounts.pop_back();
        }

        GameManager_SeriesChainSites.resize(GameManager_SeriesChainSites.size() - count);

        if (!GameManager_SeriesChainSites.empty()) {
            UnitsManager_MoveUnit(&*GameManager_TempTape, GameManager_SeriesChainSites.back().x,
                                  GameManager_SeriesChainSites.back().y);
        } else {
            const std::vector<SeriesSite> first =
                BuilderSeries_GetLine(unit->grid_x, unit->grid_y, unit->grid_x, unit->grid_y);

            if (!first.empty()) {
                UnitsManager_MoveUnit(&*GameManager_TempTape, first[0].x, first[0].y);
            }
        }

        ResourceManager_GetSoundManager().PlaySfx(KCARG0);
        GameManager_UpdateDrawBounds();

        return true;
    }

    return false;
}

void GameManager_PathBuild(UnitInfo* unit, bool finish_chain) {
    SDL_assert(GameManager_TempTape != nullptr);

    if (!finish_chain &&
        GameManager_PopLastChainSegment(unit, GameManager_MousePosition.x, GameManager_MousePosition.y)) {
        return;
    }

    /* Item 205: Shift + click adds the line to the chain and the next line starts at its end; the click without Shift
     * picks the last end, and the engineer builds the first line now, the others after it. Item 242: a right click
     * ends the set with the lines marked so far (finish_chain).
     */
    std::vector<Point> chain_ends;

    /* Item 205b: the same for the lines of a constructor series; the constructor builds the sites of all the lines
     * one after the other, each site shares a side with the one before
     */
    if (GameManager_IsSeriesBuild(unit) && GameManager_SeriesMode == 1 && GameManager_IsSeriesChainAvailable(unit) &&
        (finish_chain ? !GameManager_SeriesChainSites.empty() : GameManager_SeriesSitesFree)) {
        if (finish_chain) {
            GameManager_SeriesSites = GameManager_SeriesChainSites;
            GameManager_SeriesChainSites.clear();
            GameManager_SeriesChainCounts.clear();

            UnitsManager_MoveUnit(&*GameManager_TempTape, GameManager_SeriesSites[0].x, GameManager_SeriesSites[0].y);

        } else if ((SDL_GetModState() & SDL_KMOD_SHIFT) != 0) {
            GameManager_SeriesChainCounts.push_back(GameManager_SeriesSites.size());
            GameManager_SeriesChainSites.insert(GameManager_SeriesChainSites.end(), GameManager_SeriesSites.begin(),
                                                GameManager_SeriesSites.end());
            ResourceManager_GetSoundManager().PlaySfx(KCARG0);
            GameManager_UpdateDrawBounds();

            return;

        } else if (!GameManager_SeriesChainSites.empty()) {
            std::vector<SeriesSite> all = GameManager_SeriesChainSites;

            all.insert(all.end(), GameManager_SeriesSites.begin(), GameManager_SeriesSites.end());
            GameManager_SeriesSites = all;
            GameManager_SeriesChainSites.clear();
            GameManager_SeriesChainCounts.clear();

            /* the first site is built now */
            UnitsManager_MoveUnit(&*GameManager_TempTape, all[0].x, all[0].y);
        }
    }

    if (PathChain_IsAvailable(unit) && !GameManager_IsSquareBuild(unit) && !GameManager_IsSeriesBuild(unit)) {
        const Point end(GameManager_TempTape->grid_x, GameManager_TempTape->grid_y);
        const Point origin =
            GameManager_PathChainEnds.empty() ? Point(unit->grid_x, unit->grid_y) : GameManager_PathChainEnds.back();

        if (finish_chain && !GameManager_PathChainEnds.empty()) {
            chain_ends = GameManager_PathChainEnds;
            GameManager_PathChainEnds.clear();

            UnitsManager_MoveUnit(&*GameManager_TempTape, chain_ends[0].x, chain_ends[0].y);

        } else if ((SDL_GetModState() & SDL_KMOD_SHIFT) != 0) {
            if (end != origin) {
                GameManager_PathChainEnds.push_back(end);
                ResourceManager_GetSoundManager().PlaySfx(KCARG0);
                GameManager_UpdateDrawBounds();
            }

            return;

        } else if (!GameManager_PathChainEnds.empty()) {
            chain_ends = GameManager_PathChainEnds;

            if (end != origin) {
                chain_ends.push_back(end);
            }

            GameManager_PathChainEnds.clear();

            /* the first line is built now */
            UnitsManager_MoveUnit(&*GameManager_TempTape, chain_ends[0].x, chain_ends[0].y);
        }
    }

    /* a square starts at the engineer and goes round it: the first square, the one next to it along x, the one
     * diagonally and the one next to the first along y, the last one is the end of the path; the other way round
     * (along y first) when the engineer could not leave that last square
     */
    const bool square_build = GameManager_IsSquareBuild(unit);
    const bool series_build = GameManager_IsSeriesBuild(unit);
    const int32_t step_x = (GameManager_TempTape->grid_x == unit->grid_x) ? 1 : -1;
    const int32_t step_y = (GameManager_TempTape->grid_y == unit->grid_y) ? 1 : -1;
    const ResourceID unit_type = unit->GetConstructedUnitType();
    /* ground covers and mines leave the square of the engineer free */
    const bool is_blocking = unit_type != ROAD && unit_type != BRIDGE && unit_type != WTRPLTFM &&
                             unit_type != CNCT_4W && unit_type != LANDMINE && unit_type != SEAMINE &&
                             !(ResourceManager_GetUnit(unit_type).GetFlags() & (GROUND_COVER | CONNECTOR_UNIT));
    Rect square;
    bool y_first = false;

    if (square_build) {
        const int32_t ulx = std::min<int32_t>(unit->grid_x, unit->grid_x + step_x);
        const int32_t uly = std::min<int32_t>(unit->grid_y, unit->grid_y + step_y);

        rect_init(&square, ulx, uly, ulx + 2, uly + 2);

        /* The engineer can go round the square either way and ends next to its first square, along y or along x.
         * By then the other three squares are built on, so it takes the way whose last square it can leave.
         */
        if (is_blocking &&
            GameManager_IsBuilderTrapped(unit, unit->grid_x, unit->grid_y + step_y, unit_type, &square) &&
            !GameManager_IsBuilderTrapped(unit, unit->grid_x + step_x, unit->grid_y, unit_type, &square)) {
            y_first = true;
        }
    }

    const int32_t end_x =
        square_build ? (y_first ? unit->grid_x + step_x : unit->grid_x) : GameManager_TempTape->grid_x;
    const int32_t end_y =
        square_build ? (y_first ? unit->grid_y : unit->grid_y + step_y) : GameManager_TempTape->grid_y;

    /* the other squares of a square are built on by the time the engineer stands on the last one */
    if (is_blocking &&
        !GameManager_ConfirmTrappedBuilders(unit, end_x, end_y, unit_type, square_build ? &square : nullptr)) {
        GameManager_SelectBuildSite(unit);

        return;
    }

    ResourceManager_GetSoundManager().PlayVoice(V_M049, V_F050, -1);

    unit->move_to_grid_x = end_x;
    unit->move_to_grid_y = end_y;

    UnitsManager_DestroyUnit(&*GameManager_TempTape, false);
    GameManager_TempTape = nullptr;
    GameManager_SquareBuild = false;

    /* item 150: the constructor builds the first building now and the others one after the other */
    if (series_build) {
        ConstructorSeries_Begin(unit, unit_type, unit->GetBuildRate(), GameManager_SeriesSites);
    }

    GameManager_SetSeriesMode(0);

    unit->path = nullptr;

    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_38(unit);
    }

    if ((unit->GetUnitType() == ENGINEER ||
         (unit->GetUnitType() == CONSTRCT && !series_build && !ConstructorBlocks_IsLargeSite(unit, unit_type))) &&
        (unit->grid_x != unit->move_to_grid_x || unit->grid_y != unit->move_to_grid_y)) {
        unit->path = new (std::nothrow) GroundPath(unit->move_to_grid_x, unit->move_to_grid_y);

        if (square_build && y_first) {
            unit->path->AppendLinearSteps(0, step_y);
            unit->path->AppendLinearSteps(step_x, 0);
            unit->path->AppendLinearSteps(0, -step_y);

        } else if (square_build) {
            unit->path->AppendLinearSteps(step_x, 0);
            unit->path->AppendLinearSteps(0, step_y);
            unit->path->AppendLinearSteps(-step_x, 0);

        } else {
            unit->path->AppendLinearSteps(unit->move_to_grid_x - unit->grid_x, unit->move_to_grid_y - unit->grid_y);
        }

        if (Remote_IsNetworkGame) {
            Remote_SendNetPacket_38(unit);
        }

        GameManager_UpdateDrawBounds();
    }

    UnitsManager_StartBuild(unit);

    if (chain_ends.size() > 1) {
        PathChain_Begin(unit, unit_type, unit->GetBuildRate(), chain_ends[0],
                        std::vector<Point>(chain_ends.begin() + 1, chain_ends.end()));
    }

    GameManager_AutoSelectNext(unit);
}

void GameManager_ReloadUnit(UnitInfo* unit1, UnitInfo* unit2) {
    if (unit2->IsDisabled()) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        MessageManager_DrawMessage(_(d984), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);

    } else if (!UnitsManager_IsValidPartner(unit1, unit2, ORDER_RELOAD)) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);

    } else if (unit1->storage) {
        if (UnitsManager_SetNewOrder(unit1, ORDER_REQUEST_COMMAND, ORDER_RELOAD, ORDER_STATE_INIT, {.parent = unit2})) {
            MessageManager_DrawMessage(_(1fd7), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
            Follow_Stop(unit1);
            ResourceManager_GetSoundManager().PlayVoice(V_M085, V_F085);
        }

    } else {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        MessageManager_DrawMessage(_(930a), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
    }
}

void GameManager_RepairUnit(UnitInfo* unit1, UnitInfo* unit2) {
    if (unit1->cursor == CURSOR_ARROW_SE && unit1->GetUnitType() == REPAIR) {
        /* upgrade mode: the same order a depot gives, the repair unit pays from its cargo */
        if (!UnitsManager_IsValidPartner(unit1, unit2, ORDER_UPGRADE)) {
            ResourceManager_GetSoundManager().PlaySfx(NCANC0);

        } else if (unit1->storage < unit2->GetUpgradeCost()) {
            SmartString message;

            ResourceManager_GetSoundManager().PlaySfx(NCANC0);
            MessageManager_DrawMessage(message.Sprintf(80, _(e3e0), unit2->GetUpgradeCost()).GetCStr(),
                                       MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);

        } else if (UnitsManager_SetNewOrder(unit1, ORDER_REQUEST_COMMAND, ORDER_UPGRADE, ORDER_STATE_INIT,
                                            {.parent = unit2})) {
            Follow_Stop(unit1);
        }

        return;
    }

    if (unit2->IsDisabled()) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        MessageManager_DrawMessage(_(7c90), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);

    } else if (!UnitsManager_IsValidPartner(unit1, unit2, ORDER_REPAIR)) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);

    } else if (unit1->storage) {
        if (UnitsManager_SetNewOrder(unit1, ORDER_REQUEST_COMMAND, ORDER_REPAIR, ORDER_STATE_INIT, {.parent = unit2})) {
            MessageManager_DrawMessage(_(5ae3), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
            Follow_Stop(unit1);
            ResourceManager_GetSoundManager().PlayVoice(V_M210, V_F210);
        }

    } else {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        MessageManager_DrawMessage(_(c65e), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
    }
}

void GameManager_TransferCargo(UnitInfo* unit1, UnitInfo* unit2) {
    UnitInfo* const partner = GameManager_GetTransferPartner(unit1, unit2);

    if (UnitInfo* const source = GameManager_GetTransferSource(unit1, unit2)) {
        unit1 = source;
    }

    if (unit2->IsDisabled()) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        MessageManager_DrawMessage(_(42b7), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);

    } else if (partner == nullptr) {
        ResourceManager_GetSoundManager().PlaySfx(NCANC0);

    } else if (unit1->IsTransferringBuilder()) {
        /* a builder at work keeps its build order, the other unit carries out the transfer */
        if (UnitsManager_IsValidPartner(partner, unit1, ORDER_TRANSFER) &&
            OrderGate_AdmitRequest(partner, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT)) {
            /* the dialog shows the builder as the giving side, its build order and parent stay untouched */
            GameManager_StartTransfer(partner, unit1, -TransferMenu_Menu(unit1, partner));

        } else {
            ResourceManager_GetSoundManager().PlaySfx(NCANC0);
        }

    } else {
        GameManager_StartTransfer(unit1, partner, TransferMenu_Menu(unit1, partner));
    }
}

void GameManager_StartTransfer(UnitInfo* unit, UnitInfo* partner, int32_t cargo_transferred) {
    // the amount goes with a transfer that the unit takes
    if (cargo_transferred && OrderGate_AdmitRequest(unit, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT)) {
        char message[200];

        /* a transfer of the player ends Auto of a bulldozer, of a repair unit and of a supply truck */
        AutoBulldozer_Stop(unit);
        AutoRepair_Stop(unit);
        AutoSupply_Stop(unit);
        Follow_Stop(unit);

        unit->transfer_cargo = cargo_transferred;

        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT, {.parent = partner});

        cargo_transferred = labs(cargo_transferred);

        switch (ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType()) {
            case Unit::CargoType::CARGO_TYPE_RAW: {
                sprintf(message, _(ea89), cargo_transferred);
            } break;

            case Unit::CargoType::CARGO_TYPE_FUEL: {
                sprintf(message, _(311d), cargo_transferred);
            } break;

            case Unit::CargoType::CARGO_TYPE_GOLD: {
                sprintf(message, _(9880), cargo_transferred);
            } break;
        }

        MessageManager_DrawMessage(message, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        ResourceManager_GetSoundManager().PlayVoice(V_M224, V_F224);
    }
}

bool GameManager_IsFillEmptyUnit(UnitInfo* unit) {
    const auto cargo_type = ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType();

    return unit->team == GameManager_PlayerTeam &&
           (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) &&
           cargo_type >= Unit::CargoType::CARGO_TYPE_RAW && cargo_type <= Unit::CargoType::CARGO_TYPE_GOLD;
}

/* finds the storage building to transfer with: it belongs to the complex next to the unit that has the most cargo
 * (fill) or the most free capacity (empty), amount is how much the unit can take or give there */
static UnitInfo* GameManager_FindFillEmptyStorage(UnitInfo* unit, bool fill, int32_t& amount,
                                                  const std::vector<Footprint>& areas) {
    const auto cargo_type = ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType();
    std::vector<Complex*> complexes;
    UnitInfo* result = nullptr;
    int32_t best = -1;

    amount = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        Complex* complex = (*it).GetComplex();

        /* a factory at work is part of its complex too, the transfer goes through the storage */
        if (complex && (*it).team == unit->team && (*it).GetOrder() != ORDER_CLEAR &&
            std::any_of(areas.begin(), areas.end(),
                        [building = Access_GetUnitFootprint(it->Get())](const Footprint& area) {
                            return Footprint_AreNext(building, area);
                        }) &&
            std::find(complexes.begin(), complexes.end(), complex) == complexes.end()) {
            UnitInfo* storage = nullptr;
            Cargo materials;
            Cargo capacity;
            int32_t held;
            int32_t size;

            complexes.push_back(complex);

            for (auto it2 = UnitsManager_StationaryUnits.Begin(), it2_end = UnitsManager_StationaryUnits.End();
                 it2 != it2_end; ++it2) {
                if ((*it2).GetComplex() == complex && !(*it2).IsDisabled() &&
                    ResourceManager_GetUnit((*it2).GetUnitType()).GetCargoType() == cargo_type) {
                    storage = it2->Get();
                    break;
                }
            }

            complex->GetCargoInfo(materials, capacity);

            switch (cargo_type) {
                case Unit::CargoType::CARGO_TYPE_RAW: {
                    held = materials.raw;
                    size = capacity.raw;
                } break;

                case Unit::CargoType::CARGO_TYPE_FUEL: {
                    held = materials.fuel;
                    size = capacity.fuel;
                } break;

                default: {
                    held = materials.gold;
                    size = capacity.gold;
                } break;
            }

            if (storage && size > 0) {
                const int32_t value = fill ? held : size - held;

                if (value > best) {
                    best = value;
                    result = storage;

                    if (fill) {
                        amount = std::min(value, unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE) - unit->storage);

                    } else {
                        amount = std::min<int32_t>(value, unit->storage);
                    }
                }
            }
        }
    }

    return result;
}

UnitInfo* GameManager_GetFillEmptyStorage(UnitInfo* unit, bool fill, int32_t& amount, const Footprint* area) {
    std::vector<Footprint> areas{Access_GetUnitFootprint(unit)};

    if (area) {
        areas.push_back(*area);
    }

    return GameManager_FindFillEmptyStorage(unit, fill, amount, areas);
}

UnitInfo* GameManager_GetFillEmptyPartner(UnitInfo* unit, bool fill, int32_t& amount) {
    UnitInfo* const storage = GameManager_GetFillEmptyStorage(unit, fill, amount);

    if (storage && amount > 0) {
        return storage;
    }

    std::vector<Footprint> areas;

    for (const UnitInfo* const proxy :
         TransferProxy_GetChain(unit, ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType())) {
        areas.push_back(Access_GetUnitFootprint(proxy));
    }

    int32_t far_amount;
    UnitInfo* const far_storage = GameManager_FindFillEmptyStorage(unit, fill, far_amount, areas);

    if (far_storage && (!storage || far_amount > 0)) {
        amount = far_amount;

        return far_storage;
    }

    return storage;
}

bool GameManager_CanFillEmpty(UnitInfo* unit) {
    int32_t amount;

    return GameManager_IsFillEmptyUnit(unit) && unit->GetOrder() != ORDER_CLEAR && unit->GetOrder() != ORDER_BUILD &&
           GameManager_GetFillEmptyPartner(unit, true, amount) != nullptr;
}

void GameManager_FillEmpty(UnitInfo* unit, bool fill) {
    if (unit && unit == GameManager_SelectedUnit.Get() && GameManager_IsFillEmptyUnit(unit) &&
        UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER && GameManager_IsMainMenuEnabled &&
        GameManager_IsPopupMenuAvailable() && unit->GetOrder() != ORDER_CLEAR && unit->GetOrder() != ORDER_BUILD) {
        int32_t amount;
        UnitInfo* storage = GameManager_GetFillEmptyPartner(unit, fill, amount);

        GameManager_DeinitPopupButtons(true);

        if (storage == nullptr) {
            ResourceManager_GetSoundManager().PlaySfx(NCANC0);
            MessageManager_DrawMessage(_(d77b), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        } else if (amount <= 0) {
            ResourceManager_GetSoundManager().PlaySfx(NCANC0);
            MessageManager_DrawMessage(_(d77c), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        } else {
            GameManager_StartTransfer(unit, storage, fill ? -amount : amount);
        }
    }
}

/* A quick action key is 0 (no key) or a character code, compared without regard to case. */
static bool GameManager_IsQuickKey(int32_t key, const char* setting) {
    const int32_t quick_key = ResourceManager_GetSettings()->GetNumericValue(setting);

    return quick_key > 0 && quick_key < 256 && toupper(key) == toupper(quick_key);
}

bool GameManager_ProcessFillEmptyKey(int32_t key) {
    UnitInfo* unit = GameManager_SelectedUnit.Get();

    if (key > 0 && key < 256 && unit && ResourceManager_GetSettings()->GetNumericValue("quick_fill_empty") &&
        GameManager_IsFillEmptyUnit(unit)) {
        if (GameManager_IsQuickKey(key, "key_fill")) {
            GameManager_FillEmpty(unit, true);

            return true;
        }

        if (GameManager_IsQuickKey(key, "key_empty")) {
            GameManager_FillEmpty(unit, false);

            return true;
        }
    }

    return false;
}

bool GameManager_ProcessRepeatBuildKey(int32_t key) {
    if (key > 0 && key < 256 && ResourceManager_GetSettings()->GetNumericValue("quick_repeat_build") &&
        GameManager_IsQuickKey(key, "key_repeat_build")) {
        GameManager_RepeatLastBuild();

        return true;
    }

    return false;
}

/* item 262: marks the selected unit or building of the player as ignored, or takes the mark away */
static void GameManager_ToggleIgnoreSelected() {
    UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!unit || unit->team != GameManager_PlayerTeam || (unit->flags & GROUND_COVER)) {
        MessageManager_DrawMessage(_(e26e), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        return;
    }

    const bool ignored = IgnoredUnits_Toggle(unit);
    char name[100];
    char text[200];

    unit->GetDisplayName(name, sizeof(name));
    SDL_snprintf(text, sizeof(text), ignored ? _(e266) : _(e267), name);

    MessageManager_DrawMessage(text, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

    Checklist_RefreshCounts();
    GameManager_UpdateDrawBounds();
}

static bool GameManager_ProcessIgnoreKey(int32_t key) {
    if (key > 0 && key < 256 && GameManager_IsQuickKey(key, "key_ignore")) {
        GameManager_ToggleIgnoreSelected();

        return true;
    }

    return false;
}

bool GameManager_IsQuickKeyAvailable(int32_t key) {
    key = toupper(key);

    /* the digits belong to the popup menu buttons, the letters F and G to the map (see GameManager_ProcessKey) */
    if (key < 'A' || key > 'Z' || key == 'F' || key == 'G') {
        return false;
    }

    return !UnitsManager_IsPopupShortcutKey(key);
}

void GameManager_StealUnit(UnitInfo* unit1, UnitInfo* unit2) {
    unit2 = Access_GetAttackTarget(unit1, unit2->grid_x, unit2->grid_y);

    if (unit2) {
        if (unit1->shots == 0) {
            MessageManager_DrawMessage(_(f37a), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        } else if (OrderGate_AdmitRequest(unit1, ORDER_REQUEST_COMMAND, ORDER_AWAIT_STEAL_UNIT, ORDER_STATE_INIT)) {
            // the dice are rolled for a steal that the unit takes
            unit1->stealth_dice_roll = Randomizer_Generate(101);

            Follow_Stop(unit1);
            UnitsManager_SetNewOrder(unit1, ORDER_REQUEST_COMMAND, ORDER_AWAIT_STEAL_UNIT, ORDER_STATE_INIT,
                                     {.parent = unit2});
        }
    }
}

void GameManager_DisableUnit(UnitInfo* unit1, UnitInfo* unit2) {
    unit2 = Access_GetAttackTarget(unit1, unit2->grid_x, unit2->grid_y);

    if (unit2) {
        if (unit1->shots == 0) {
            MessageManager_DrawMessage(_(3e56), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        } else if (OrderGate_AdmitRequest(unit1, ORDER_REQUEST_COMMAND, ORDER_AWAIT_DISABLE_UNIT, ORDER_STATE_INIT)) {
            // the dice are rolled for a disable that the unit takes
            unit1->stealth_dice_roll = Randomizer_Generate(101);

            Follow_Stop(unit1);
            UnitsManager_SetNewOrder(unit1, ORDER_REQUEST_COMMAND, ORDER_AWAIT_DISABLE_UNIT, ORDER_STATE_INIT,
                                     {.parent = unit2});
        }
    }
}

void GameManager_FindValidStartingPosition(Point* position) {
    if (!GameManager_IsValidStartingPosition(position->x, position->y)) {
        for (int32_t range = 2;; range += 2) {
            --position->x;
            ++position->y;

            for (int32_t direction = 0; direction < 8; direction += 2) {
                for (int32_t i = 0; i < range; ++i) {
                    *position += DIRECTION_OFFSETS[direction];
                    if (GameManager_IsValidStartingPosition(position->x, position->y)) {
                        return;
                    }
                }
            }
        }
    }
}

void GameManager_PopulateMapWithResources() {
    ResourceAllocator allocator_materials(CARGO_MATERIALS);
    ResourceAllocator allocator_fuel(CARGO_FUEL);
    ResourceAllocator allocator_gold(CARGO_GOLD);

    const int32_t max_resources{ResourceManager_GetSettings()->GetNumericValue("max_resources")};
    const int32_t minimum_fuel{(max_resources * 8 + 10) / 20};
    const int32_t minimum_materials{(max_resources * 12 + 10) / 20};

    Randomizer_SetSeed(Remote_RngSeed);

    allocator_materials.PopulateCargoMap();
    allocator_fuel.PopulateCargoMap();
    allocator_gold.PopulateCargoMap();

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
            GameManager_FindValidStartingPosition(&UnitsManager_TeamMissionSupplies[team].starting_position);
            allocator_materials.Optimize(UnitsManager_TeamMissionSupplies[team].starting_position, minimum_materials,
                                         100);
            allocator_fuel.Optimize(UnitsManager_TeamMissionSupplies[team].starting_position, minimum_fuel, 100);
        }
    }

    allocator_materials.SeparateResources(&allocator_fuel);

    allocator_materials.ConcentrateResources();
    allocator_fuel.ConcentrateResources();
    allocator_gold.ConcentrateResources();

    ResourceAllocator::SettleMinimumResourceLevels(ResourceManager_GetSettings()->GetNumericValue("min_resources"));
}

void GameManager_FindSpot(Point* point) {
    for (int32_t range = 2;; range += 2) {
        --point->x;
        ++point->y;

        for (int32_t direction = 0; direction < 8; direction += 2) {
            for (int32_t i = 0; i < range; ++i) {
                *point += DIRECTION_OFFSETS[direction];

                if (point->x >= 1 && point->y >= 1 && point->x + 3 < ResourceManager_MapSize.x &&
                    point->y + 3 < ResourceManager_MapSize.y) {
                    bool is_found;

                    is_found = true;

                    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
                        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
                            if (Access_GetSquaredDistance(
                                    UnitsManager_TeamMissionSupplies[team].starting_position.x - point->x,
                                    UnitsManager_TeamMissionSupplies[team].starting_position.y - point->y) < 256) {
                                is_found = false;
                            }
                        }
                    }

                    for (int32_t grid_x = point->x; grid_x < point->x + 2 && is_found; ++grid_x) {
                        for (int32_t grid_y = point->y; grid_y < point->y + 2 && is_found; ++grid_y) {
                            if (Access_GetModifiedSurfaceType(grid_x, grid_y) == SURFACE_TYPE_AIR) {
                                is_found = false;
                            }
                        }
                    }

                    if (is_found) {
                        return;
                    }
                }
            }
        }
    }
}

void GameManager_SpawnAlienDerelicts(Point point, int32_t alien_unit_value) {
    SmartPointer<UnitInfo> unit;
    Rect bounds;
    Point position;
    int32_t surface_type;

    rect_init(&bounds, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    GameManager_FindSpot(&point);

    unit = UnitsManager_DeployUnit(LRGSLAB, PLAYER_TEAM_ALIEN, nullptr, point.x, point.y, 0, false, true);

    unit =
        UnitsManager_DeployUnit(GameManager_AlienBuildings[Randomizer_Generate(std::size(GameManager_AlienBuildings))],
                                PLAYER_TEAM_ALIEN, nullptr, point.x, point.y, 0, false, true);

    position.x = point.x - 1;
    position.y = point.y + 2;

    for (int32_t direction = 0; direction < 8; direction += 2) {
        for (int32_t step_count = 0; step_count < 3; ++step_count) {
            position += DIRECTION_OFFSETS[direction];
            if (Access_IsInsideBounds(&bounds, &position)) {
                surface_type = Access_GetSurfaceType(position.x, position.y);

                if (surface_type == SURFACE_TYPE_WATER || surface_type == SURFACE_TYPE_COAST) {
                    unit = UnitsManager_DeployUnit(BRIDGE, PLAYER_TEAM_ALIEN, nullptr, position.x, position.y, 0, false,
                                                   true);
                }
            }
        }
    }

    {
        ObjectArray<Point> land_tiles;
        ObjectArray<Point> water_tiles;
        int32_t cost;
        int32_t value;
        uint32_t index;

        cost = UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[PLAYER_TEAM_ALIEN], ALNTANK)
                   ->GetAttribute(ATTRIB_TURNS);

        for (int32_t offset = 2; alien_unit_value >= cost && offset > 0; --offset) {
            land_tiles.Clear();
            water_tiles.Clear();

            position.x = point.x - offset;
            position.y = point.y + offset + 1;

            for (int32_t direction = 0; direction < 8; direction += 2) {
                for (int32_t step_count = 0; step_count < 2 * offset + 1; ++step_count) {
                    position += DIRECTION_OFFSETS[direction];

                    if (Access_IsInsideBounds(&bounds, &position)) {
                        surface_type = Access_GetModifiedSurfaceType(position.x, position.y);

                        if (surface_type == SURFACE_TYPE_WATER) {
                            water_tiles.Append(&position);

                        } else if (surface_type == SURFACE_TYPE_LAND) {
                            land_tiles.Append(&position);
                        }
                    }
                }
            }

            if (alien_unit_value < UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[PLAYER_TEAM_ALIEN], JUGGRNT)
                                       ->GetAttribute(ATTRIB_TURNS)) {
                value = 1;

            } else {
                value = 0;
            }

            if (alien_unit_value < value) {
                water_tiles.Clear();
            }

            while (alien_unit_value >= cost && (land_tiles.GetCount() + water_tiles.GetCount()) > 0) {
                if ((Randomizer_Generate(land_tiles.GetCount() + water_tiles.GetCount())) + 1 <=
                    water_tiles.GetCount()) {
                    SDL_assert(water_tiles.GetCount() > 0);

                    index = Randomizer_Generate(water_tiles.GetCount());

                    SDL_assert(index < water_tiles.GetCount());

                    position = *water_tiles[index];

                    water_tiles.Remove(index);

                    unit = UnitsManager_DeployUnit(JUGGRNT, PLAYER_TEAM_ALIEN, nullptr, position.x, position.y, 0,
                                                   false, true);

                } else {
                    int32_t alien_unit_index;

                    SDL_assert(land_tiles.GetCount() > 0);

                    index = Randomizer_Generate(land_tiles.GetCount());

                    SDL_assert(index < land_tiles.GetCount());

                    position = *land_tiles[index];

                    land_tiles.Remove(index);

                    do {
                        alien_unit_index = Randomizer_Generate(std::size(GameManager_AlienUnits));
                    } while (UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[PLAYER_TEAM_ALIEN],
                                                               GameManager_AlienUnits[alien_unit_index])
                                 ->GetAttribute(ATTRIB_TURNS) > alien_unit_value);

                    unit = UnitsManager_DeployUnit(GameManager_AlienUnits[alien_unit_index], PLAYER_TEAM_ALIEN, nullptr,
                                                   position.x, position.y, 0, false, true);
                }

                alien_unit_value -= unit->GetBaseValues()->GetAttribute(ATTRIB_TURNS);

                if (alien_unit_value <
                    UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[PLAYER_TEAM_ALIEN], JUGGRNT)
                        ->GetAttribute(ATTRIB_TURNS)) {
                    value = 1;

                } else {
                    value = 0;
                }

                if (alien_unit_value < value) {
                    water_tiles.Clear();
                }
            }
        }
    }
}

void GameManager_PopulateMapWithAlienUnits(int32_t alien_seperation, int32_t alien_unit_value) {
    if (alien_unit_value > 0) {
        Point point1;
        Point point2;
        bool flag = false;

        point1.x = Randomizer_Generate((alien_seperation * 4) / 5 + 1);
        point1.y = Randomizer_Generate(alien_seperation / 2 + 1);

        for (int32_t i = point1.x; i < ResourceManager_MapSize.x; i += (alien_seperation * 4) / 5) {
            for (int32_t j = flag ? (alien_seperation / 2 + point1.y) : point1.y; j < ResourceManager_MapSize.y;
                 j += alien_seperation) {
                point2.x = Randomizer_Generate(((alien_seperation / 5) - ((-alien_seperation) / 5)) + 1) +
                           ((-alien_seperation) / 5) + i;
                point2.y = Randomizer_Generate(((alien_seperation / 5) - ((-alien_seperation) / 5)) + 1) +
                           ((-alien_seperation) / 5) + j;

                GameManager_SpawnAlienDerelicts(point2, alien_unit_value);
            }

            flag = !flag;
        }
    }
}

void GameManager_ProcessTeamMissionSupplyUnits(uint16_t team) {
    TeamMissionSupplies* supplies = &UnitsManager_TeamMissionSupplies[team];
    SmartObjectArray<ResourceID> units(supplies->units);
    SmartObjectArray<uint16_t> cargos(supplies->cargos);
    SmartPointer<UnitInfo> mining_station;
    SmartPointer<UnitInfo> power_generator;
    SmartPointer<UnitInfo> team_unit;
    UnitInfo unit;
    Point mining_station_location;
    Point power_generator_location;
    ResourceID unit_type;
    int16_t grid_x;
    int16_t grid_y;

    GameManager_GameState = GAME_STATE_12_DEPLOYING_UNITS;

    UnitsManager_TeamInfo[team].team_units->SetGold(supplies->team_gold);
    UnitsManager_TeamInfo[team].stats_units_built += units.GetCount();

    mining_station_location = GameManager_GetStartPositionMiningStation(team);

    mining_station =
        UnitsManager_DeployUnit(MININGST, team, nullptr, mining_station_location.x, mining_station_location.y, 0);

    mining_station->storage = 0;

    ++UnitsManager_TeamInfo[team].stats_mines_built;
    ++UnitsManager_TeamInfo[team].stats_buildings_built;

    UnitsManager_DeployUnit(LRGSLAB, team, nullptr, mining_station_location.x, mining_station_location.y,
                            Randomizer_Generate(ResourceManager_GetUnit(LRGSLAB).GetFrameInfo().image_count));

    UnitsManager_SetInitialMining(&*mining_station, mining_station_location.x, mining_station_location.y);

    power_generator_location = GameManager_GetStartingPositionPowerGenerator(mining_station_location, team);

    power_generator = UnitsManager_DeployUnit(POWGEN, team, mining_station->GetComplex(), power_generator_location.x,
                                              power_generator_location.y, 0);

    power_generator->SetOrder(ORDER_POWER_ON);
    power_generator->SetOrderState(ORDER_STATE_INIT);

    UnitsManager_DeployUnit(SMLSLAB, team, nullptr, power_generator_location.x, power_generator_location.y,
                            Randomizer_Generate(ResourceManager_GetUnit(SMLSLAB).GetFrameInfo().image_count));

    UnitsManager_UpdateConnectors(&*power_generator);

    /* the start buildings work from the first turn start on, which comes before any tick */
    UnitsManager_ProcessEconomyOrders(team);

    for (uint32_t i = 0; i < units->GetCount(); ++i) {
        unit_type = *units[i];

        unit.team = team;
        unit.SetUnitType(unit_type);

        grid_x = mining_station_location.x;
        grid_y = mining_station_location.y;

        Access_FindReachableSpot(unit_type, &unit, &grid_x, &grid_y, ResourceManager_MapSize.x, 0, 0);

        team_unit = UnitsManager_DeployUnit(unit_type, team, nullptr, grid_x, grid_y, 0);

        team_unit->storage = *cargos[i];
    }

    GameManager_GameState = GAME_STATE_7_SITE_SELECT;
}

bool GameManager_SyncTurnTimer() {
    bool result;

    if (Remote_UpdatePauseTimer) {
        uint64_t time_stamp;
        int32_t seconds_elapsed;

        time_stamp = timer_get();

        seconds_elapsed = (time_stamp - Remote_PauseTimeStamp) / TIMER_FPS_TO_MS(1);

        /* autoplay (computer-only test games) counts the turn time in ticks, 24 ticks a second as a normal game runs,
         * so that a turn is cut off after the same work in every run of a game and a stalled turn does not wait for
         * minutes of real time
         */
        if (Autoplay_IsOn()) {
            static uint32_t autoplay_ticks;

            seconds_elapsed = (++autoplay_ticks >= 24) ? 1 : 0;

            if (seconds_elapsed) {
                autoplay_ticks = 0;
            }
        }

        if (seconds_elapsed) {
            Remote_PauseTimeStamp += seconds_elapsed * TIMER_FPS_TO_MS(1);
            GameManager_TurnTimerValue -= seconds_elapsed;

            if (GameManager_TurnTimerValue <= 0) {
#if !defined(NDEBUG)
                GameManager_LogTurnTimeout();
#endif /* !defined(NDEBUG) */

                GameManager_UpdateTurnTimer(false, 0);
                GameManager_RequestMenuExit = true;
            }

            result = true;

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

void GameManager_ProcessState(bool process_tick, bool clear_mouse_events) {
    if (!process_tick || GameManager_IsMapCovered || GameManager_GameState == GAME_STATE_3_MAIN_MENU ||
        GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
        if (GameManager_SyncTurnTimer()) {
            GameManager_DrawTurnTimer(GameManager_TurnTimerValue, true);
        }

        if (Remote_IsNetworkGame) {
            if (Remote_UiProcessTick()) {
                UnitsManager_ProcessOrders();
            }

        } else {
            TickTimer_SetLastTimeStamp(timer_get());
            TickTimer_RequestTimeLimitUpdate();
        }

        ResourceManager_GetPathsManager().PollResults();
        TickTimer_UpdateTimeLimit();
        ResourceManager_GetPathsManager().DispatchJobs();
        Ai_CheckReactions();

    } else {
        GameManager_ProcessTick(false);
    }

    if (Remote_IsNetworkGame) {
        if (GameManager_AreTeamsFinishedTurn()) {
            GameManager_RequestMenuExit = true;
        }
    }

    if (clear_mouse_events) {
        MouseEvent::Clear();
    }
}

bool GameManager_IsTickDue() {
    if (!TickTimer_HaveTimeToThink(TIMER_FPS_TO_MS(24))) {
        return true;
    }

#if !defined(NDEBUG)
    if (!GameManager_TimerMode && !Remote_IsNetworkGame && !ResourceManager_GetPathsManager().HasDispatchedJobs()) {
        return true;
    }
#endif /* !defined(NDEBUG) */

    return false;
}

bool GameManager_IsTickRenderDue() {
#if !defined(NDEBUG)
    if (!GameManager_TimerMode && !Remote_IsNetworkGame) {
        const uint64_t time_stamp = timer_get();

        if (time_stamp - GameManager_TimerModeRenderTimeStamp < TIMER_FPS_TO_MS(Svga_GetScreenRefreshRate())) {
            return false;
        }

        GameManager_TimerModeRenderTimeStamp = time_stamp;
    }
#endif /* !defined(NDEBUG) */

    return true;
}

#if !defined(NDEBUG)
void GameManager_ToggleTimerMode() {
    if (!Remote_IsNetworkGame) {
        GameManager_TimerMode = !GameManager_TimerMode;

        MessageManager_DrawMessage(GameManager_TimerMode ? "Timer mode now ON." : "Timer mode now OFF.",
                                   MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
    }
}

/* Logs why a turn of computers alone ran out of time without the timer mode.
 */
void GameManager_LogTurnTimeout() {
    if (!GameManager_TimerMode && !Remote_IsNetworkGame && AiPlayer::IsDemoMode() &&
        (GameManager_GameState == GAME_STATE_8_IN_GAME || GameManager_GameState == GAME_STATE_9_END_TURN)) {
        Ai_LogTurnTimeout();
    }
}
#endif /* !defined(NDEBUG) */

bool GameManager_ProcessTick(bool render_screen) {
    uint64_t time_stamp;
    bool result;

    if (render_screen) {
        GameManager_UpdateDrawBounds();
    }

    GameManager_UpdateHeldCircles();
    MoveUnits_ProcessStartOfTurn();
    FactoryRally_Tick();
    ConstructorSeries_Tick();
    PathChain_Tick();
    LineUnits_Tick();

    GameManager_TickCycleCount();
    BuildingSets_Tick();
    FillOnArrival_Tick();

    /* the picked lines of a chain are dropped when the player stops picking (items 205, 205b) */
    if (!GameManager_SeriesChainSites.empty() &&
        (GameManager_SelectedUnit == nullptr || GameManager_SelectedUnit->GetOrderState() != ORDER_STATE_SELECT_SITE ||
         GameManager_TempTape == nullptr)) {
        GameManager_SeriesChainSites.clear();
        GameManager_SeriesChainCounts.clear();
        GameManager_UpdateDrawBounds();
    }

    if (!GameManager_PathChainEnds.empty() &&
        (GameManager_SelectedUnit == nullptr || GameManager_SelectedUnit->GetOrderState() != ORDER_STATE_SELECT_SITE ||
         GameManager_TempTape == nullptr)) {
        GameManager_PathChainEnds.clear();
        GameManager_UpdateDrawBounds();
    }
    Waypoints_Tick();
    AutoHistory_Tick();

    if (GameManager_SyncTurnTimer()) {
        GameManager_DrawTurnTimer(GameManager_TurnTimerValue);
    }

    GameManager_AdvanceFlic();

    time_stamp = timer_get();

    if (World* world = ResourceManager_GetActiveWorld(); world && world->IsFullyLoaded()) {
        world->UpdateColorAnimations(time_stamp);
    }

    time_stamp = timer_get();

    // Always poll path results regardless of frame budget
    ResourceManager_GetPathsManager().PollResults();

    const bool is_fast_turn = GameManager_IsFastComputerTurn();

    /* autoplay does not wait for the clock, every tick is a tick of work, and so is every tick of a computer turn that
     * nobody has to wait for (the screen is drawn once per frame then)
     */
    if (Autoplay_IsOn() || is_fast_turn || GameManager_IsTickDue()) {
        if (GameManager_IsCheater && GameManager_PlayMode != PLAY_MODE_UNKNOWN) {
            GameManager_PunishCheater();
        }

        if (Remote_IsNetworkGame) {
            Remote_Synchronize();
        }

        TickTimer_SetLastTimeStamp(time_stamp);
        TickTimer_RequestTimeLimitUpdate();
        GameRecord_Tick();

        if (GameManager_GameState != GAME_STATE_11_TURN_ACTIVE) {
            UnitsManager_ProcessOrders();
        }

        if (is_fast_turn ? (render_screen || GameManager_IsFastTurnFrameDue()) : GameManager_IsTickRenderDue()) {
            GameManager_FastTurnFrameTimestamp = timer_get();
            GameManager_RenderMap();
        }

        if (GameManager_GameState != GAME_STATE_11_TURN_ACTIVE && !UnitsManager_OrdersPending) {
            TickTimer_UpdateTimeLimit();

            if (GameManager_UpdateFlag) {
                Ai_CheckReactions();
            }

            GameManager_UpdateFlag = !GameManager_UpdateFlag;

            ResourceManager_GetPathsManager().DispatchJobs();
            Ai_CheckReactions();
            Ai_CheckEndTurn();
        }

        result = true;

    } else {
        if (render_screen || GameManager_RenderEnable || GameManager_GridOffset.x || GameManager_GridOffset.y) {
            GameManager_RenderMap();
        }

        if (Remote_IsNetworkGame) {
            Remote_ProcessNetPackets();
        }

        result = false;
    }

    return result;
}

void GameManager_GuiSwitchTeam(uint16_t team) {
    CTInfo* team_info;

    team_info = &UnitsManager_TeamInfo[team];

    team_info->selected_unit = GameManager_SelectedUnit;
    team_info->zoom_level = Gfx_ZoomLevel;
    team_info->camera_position.x = GameManager_MapViewCenter.x;
    team_info->camera_position.y = GameManager_MapViewCenter.y;
    team_info->display_button_range = GameManager_DisplayButtonRange;
    team_info->display_button_scan = GameManager_DisplayButtonScan;
    team_info->display_button_status = GameManager_DisplayButtonStatus;
    team_info->display_button_colors = GameManager_DisplayButtonColors;
    team_info->display_button_hits = GameManager_DisplayButtonHits;
    team_info->display_button_paths = GameManager_DisplayButtonPaths;
    team_info->display_button_ammo = GameManager_DisplayButtonAmmo;
    team_info->display_button_minimap_2x = GameManager_DisplayButtonMinimap2x;
    team_info->display_button_minimap_tnt = GameManager_DisplayButtonMinimapTnt;
    team_info->display_button_grid = GameManager_DisplayButtonGrid;
    team_info->display_button_survey = GameManager_DisplayButtonSurvey;
}

void GameManager_EnableMainMenu(UnitInfo* unit) {
    if (!GameManager_IsMainMenuEnabled && GameManager_DisplayControlsInitialized) {
        Gamemanager_FlicButton->Enable();

        for (uint32_t i = 0; i < sizeof(GameManager_MenuItems) / sizeof(struct MenuGuiItem); ++i) {
            /* the cycle buttons are not there when they are switched off */
            if (GameManager_MenuItems[i].button) {
                GameManager_MenuItems[i].button->SetRestState(GameManager_MenuItems[i].disabled);
                GameManager_MenuItems[i].button->Enable();
            }
        }

        if (GameManager_PlayMode) {
            GameManager_MenuClickEndTurnButton(GameManager_GameState == GAME_STATE_8_IN_GAME);
        } else {
            GameManager_MenuClickEndTurnButton(UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type ==
                                               TEAM_TYPE_PLAYER);
        }

        if (GameManager_GameState != GAME_STATE_9_END_TURN || GameManager_PlayMode != PLAY_MODE_UNKNOWN) {
            bool flag = true;

            for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
                if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER) {
                    flag = false;
                    break;
                }
            }

            if (UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_PLAYER || flag) {
                if (unit) {
                    GameManager_MenuUnitSelect(unit);
                }
            }
        }

        GameManager_IsMainMenuEnabled = true;

        /* the game screen is back: the map was drawn while the buttons of the top bar were gone */
        GameManager_RedrawTopBarButtons();
    }
}

void GameManager_DisableMainMenu() {
    /* a dialog or menu opens: the Tasks panel closes, the events panel comes back after it */
    EventsPanel_Hide();
    Checklist_ClosePanel();
    CycleFilter_ClosePanel();
    Behavior_ClosePanel();

    if (GameManager_IsMainMenuEnabled) {
        GameManager_MenuDeleteFlic();

        Gamemanager_FlicButton->Disable();

        for (uint32_t i = 0; i < sizeof(GameManager_MenuItems) / sizeof(struct MenuGuiItem); ++i) {
            /* the Watch and Fast buttons work during the computer turns too (items 200 and 201): they stay on when the
             * timer ends the player's turn, but not below a dialog, which would get their keys
             */
            if (GameManager_MenuItems[i].button &&
                (!GameManager_RequestMenuExit ||
                 (i != MENU_GUI_ITEM_WATCH_AI_BUTTON && i != MENU_GUI_ITEM_FAST_AI_BUTTON))) {
                GameManager_MenuItems[i].button->Disable();
            }
        }

        GameManager_IsMainMenuEnabled = false;
    }
}

bool GameManager_ProcessTextInput(int32_t key) {
    bool result;

    if (GameManager_TextInput.GetLength() && key >= 0 && key <= 255) {
        /* room for the test commands of debug builds, e.g. "[RULE MINING_SPARE_CAPACITY 1]" */
        if (GameManager_TextInput.GetLength() < 48) {
            switch (key) {
                case GNW_KB_KEY_BACKSPACE: {
                    GameManager_TextInput = GameManager_TextInput.Substr(0, GameManager_TextInput.GetLength() - 1);
                } break;

                case GNW_KB_KEY_RETURN: {
                    MessageManager_ClearMessageBox();

                    /* the attack history display and the AI log are no cheats and no test commands: in all builds */
                    if (!AutoHistory_ProcessCommand(GameManager_TextInput.GetCStr()) &&
                        !AiLog_ProcessCommand(GameManager_TextInput.GetCStr()) &&
                        !DebugCommands_Process(GameManager_TextInput.GetCStr())) {
                        GameManager_ProcessCheatCodes();
                    }

                    GameManager_TextInput = "";
                } break;

                case GNW_KB_KEY_ESCAPE: {
                    MessageManager_ClearMessageBox();
                    GameManager_TextInput = "";
                } break;

                default: {
                    GameManager_TextInput += toupper(key);
                } break;
            }

            MessageManager_DrawMessage(GameManager_TextInput.GetCStr(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

            result = true;

        } else {
            GameManager_TextInput = "";

            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

bool GameManager_DebugDelayedEndTurn(SmartList<UnitInfo>& units) {
    bool result{false};
    const char* const GameManager_OrderStatusMessages[] = {
        _(1f51), _(e96b), _(8dac), _(1d99), _(87c5), _(0010), _(2200), _(feff), _(2c8d), _(ce0f), _(dfe7),
        _(0664), _(5ece), _(68b7), _(6553), _(dc38), _(ab01), _(e2c5), _(1469), _(a4b3), _(5e16), _(6172),
        _(7bcd), _(5f83), _(8115), _(e843), _(7508), _(d80d), _(85f8), _(1925), _(bc06), _(c331)};

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetOrder() == ORDER_FIRE || (*it).GetOrder() == ORDER_EXPLODE ||
            ((*it).GetOrder() == ORDER_MOVE && (*it).GetOrderState() != ORDER_STATE_EXECUTING_ORDER) ||
            ((*it).GetOrder() == ORDER_MOVE_TO_UNIT && (*it).GetOrderState() != ORDER_STATE_EXECUTING_ORDER)) {
            char text[200];

            sprintf(text, _(dcc6), ResourceManager_GetUnit((*it).GetUnitType()).GetSingularName().data(),
                    (*it).grid_x + 1, (*it).grid_y + 1, GameManager_OrderStatusMessages[(*it).GetOrder()]);

            MessageManager_DrawMessage(text, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

            result = true;
            break;
        }
    }

    return result;
}

void GameManager_ProcessKey() {
    CTInfo* team_info;
    int32_t key;

    team_info = &UnitsManager_TeamInfo[GameManager_PlayerTeam];
    key = get_input();

    if (GameManager_TextEditUnitName && GameManager_TextEditUnitName->ProcessKeyPress(key)) {
        if (key == GNW_KB_KEY_RETURN) {
            GameManager_SelectedUnit->SetName(GameManager_UnitName);

            delete GameManager_TextEditUnitName;
            GameManager_TextEditUnitName = nullptr;

            if (Remote_IsNetworkGame) {
                Remote_SendNetPacket_43(&*GameManager_SelectedUnit, GameManager_UnitName);
            }
        }

        key = -1;
    }

    if (GameManager_ProcessTextInput(key)) {
        key = -1;
    }

    GameManager_IsShiftKeyPressed = input_is_shift_pressed();
    GameManager_IsCtrlKeyPressed = input_is_ctrl_pressed();

    GameManager_UpdateDisplayMemory();

    /* the bug report key acts once for every press, not while it is held */
    {
        static bool was_bug_report_key_active = false;
        const bool is_bug_report_key_active = Hotkeys_IsActive(HOTKEY_BUG_REPORT);

        if (is_bug_report_key_active && !was_bug_report_key_active && BugReport_IsAvailable()) {
            BugReport_Create(true);
        }

        was_bug_report_key_active = is_bug_report_key_active;
    }

    /* the key list key opens the list once for every press (item 162), on the player's turn only */
    {
        static bool was_key_list_key_active = false;
        const bool is_key_list_key_active = KeyListMenu_IsAvailable() && Hotkeys_IsActive(HOTKEY_KEY_LIST);

        if (is_key_list_key_active && !was_key_list_key_active && GameManager_IsMainMenuEnabled &&
            GameManager_GameState != GAME_STATE_7_SITE_SELECT && !Autoplay_IsOn()) {
            GameManager_DisableMainMenu();

            KeyListMenu_Menu(true);

            GameManager_EnableMainMenu(&*GameManager_SelectedUnit);
        }

        was_key_list_key_active = is_key_list_key_active;
    }

    /* the Watch and Fast keys switch once for every press, also during the computer turns (items 200 and 201) */
    {
        static bool was_watch_key_active = false;
        static bool was_fast_key_active = false;
        const bool is_watch_key_active = Hotkeys_IsActive(HOTKEY_WATCH_AI);
        const bool is_fast_key_active = Hotkeys_IsActive(HOTKEY_FAST_AI);
        const bool is_allowed = GameManager_GameState != GAME_STATE_7_SITE_SELECT && !Autoplay_IsOn() &&
                                GameManager_DisplayControlsInitialized;

        if (is_watch_key_active && !was_watch_key_active && is_allowed) {
            AiButtons_Toggle(MENU_GUI_ITEM_WATCH_AI_BUTTON);
        }

        if (is_fast_key_active && !was_fast_key_active && is_allowed) {
            AiButtons_Toggle(MENU_GUI_ITEM_FAST_AI_BUTTON);
        }

        was_watch_key_active = is_watch_key_active;
        was_fast_key_active = is_fast_key_active;
    }

    /* the Paths key switches as the Paths button does; when it is held longer the paths are shown (or hidden) only
     * while it is held
     */
    {
        static bool was_paths_key_active = false;
        static uint64_t paths_key_time = 0;
        constexpr uint64_t held_time = 500;
        const bool is_allowed = GameManager_GameState != GAME_STATE_7_SITE_SELECT && !Autoplay_IsOn() &&
                                GameManager_DisplayControlsInitialized && !GameManager_TextEditUnitName;
        const bool is_paths_key_active = is_allowed && Hotkeys_IsActive(HOTKEY_PATHS_TOGGLE);

        if (is_paths_key_active && !was_paths_key_active) {
            paths_key_time = SDL_GetTicks();
            ResourceManager_GetSoundManager().PlaySfx(INAME0);
            GameManager_MenuClickPathsButton(!GameManager_DisplayButtonPaths);

        } else if (is_allowed && !is_paths_key_active && was_paths_key_active &&
                   SDL_GetTicks() - paths_key_time >= held_time) {
            GameManager_MenuClickPathsButton(!GameManager_DisplayButtonPaths);
        }

        was_paths_key_active = is_paths_key_active;
    }

    /* the key that opens and closes the events panel */
    {
        static bool was_events_key_active = false;
        const bool is_events_key_active = !GameManager_TextEditUnitName && Hotkeys_IsActive(HOTKEY_EVENTS_PANEL);

        if (is_events_key_active && !was_events_key_active) {
            EventsButton_Toggle();
        }

        was_events_key_active = is_events_key_active;
    }

    /* item 191: custom building set recording hotkey and selection observer */
    {
        static bool was_bset_key_active = false;
        static uint16_t last_recorded_id = 0;
        const bool is_bset_key_active = Hotkeys_IsActive(HOTKEY_BUILDING_SET);

        if (is_bset_key_active && !was_bset_key_active && GameManager_IsMainMenuEnabled &&
            GameManager_GameState != GAME_STATE_7_SITE_SELECT && !Autoplay_IsOn()) {
            BuildingSets_ToggleRecording(GameManager_SelectedUnit ? &*GameManager_SelectedUnit : nullptr);
            last_recorded_id =
                (BuildingSets_IsRecording() && GameManager_SelectedUnit) ? GameManager_SelectedUnit->GetId() : 0;
        }

        was_bset_key_active = is_bset_key_active;

        if (BuildingSets_IsRecording() && GameManager_SelectedUnit != nullptr &&
            GameManager_SelectedUnit->GetId() != last_recorded_id) {
            last_recorded_id = GameManager_SelectedUnit->GetId();
            BuildingSets_OnUnitSelected(&*GameManager_SelectedUnit);
        } else if (!BuildingSets_IsRecording()) {
            last_recorded_id = 0;
        }
    }

    /* a line of the end of turn checklist was clicked (item 50); handled here and not in the button callback, as the
     * panel deletes its buttons
     */
    if (key >= Checklist_KeyRow && key < Checklist_KeyRow + 16) {
        Checklist_SelectRow(key - Checklist_KeyRow);

        key = -1;
    }

    if (EventsPanel_ProcessKey(key)) {
        key = -1;
    }

    /* the lines and the modes of the Behavior panel (item 229) */
    if (key >= Behavior_KeyRow && key < Behavior_KeyRow + BEHAVIOR_KIND_COUNT) {
        Behavior_SelectKind(key - Behavior_KeyRow);

        key = -1;

    } else if (key >= Behavior_KeyMode && key < Behavior_KeyMode + BEHAVIOR_MODE_COUNT) {
        Behavior_SelectMode(key - Behavior_KeyMode);

        key = -1;
    }

    /* item 174: multi-select cycle filter popup rows */
    if (key >= CycleFilter_KeyRow && key < CycleFilter_KeyRow + CYCLE_CATEGORY_COUNT) {
        CycleFilter_SelectRow(key - CycleFilter_KeyRow);

        key = -1;
    }

    /* item 243: a number key set as a build hotkey builds, it is no control group key or unit menu button then */
    if (key > 0 && BuildHotkeys_IsOn()) {
        const int32_t hotkey = BuildHotkeys_NormalizeKey(key);

        if (BuildHotkeys_IsDigitKey(hotkey) && BuildHotkeys_Find(hotkey)) {
            (void)GameManager_ProcessBuildHotkey(key);

            key = -1;
        }
    }

    /* control groups (item 75): Ctrl + digit and Alt + digit never reach the popup menu buttons */
    if (key >= 0 && GameManager_ProcessGroupKey(key)) {
        key = -1;
    }

    if (GameManager_RequestMenuExit) {
        // the timer ends only the turn of a team whose turn it is
        if (!GameManager_CanEndTurn(GameManager_PlayerTeam)) {
            for (int32_t team = 0; team < PLAYER_TEAM_MAX - 1; ++team) {
                if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER && GameManager_CanEndTurn(team)) {
                    GameManager_RefreshOrders(team, true);
                }
            }

        } else if (UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_PLAYER ||
                   UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_COMPUTER) {
            GameManager_DisableMainMenu();

            if (MessageManager_MessageBox_IsActive) {
                key = GNW_KB_KEY_ESCAPE;

            } else if (!QuickBuild_MenuActive && !GameManager_Progress1) {
                key = 1003;
            }
        }
    }

    if (key > 0 && key < GNW_INPUT_PRESS) {
        GameManager_SiteSelectReleaseEvent = false;
    }

    switch (key) {
        case GNW_KB_KEY_KP_ENTER: {
            if (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
                MessageManager_ClearMessageBox();

                Ai_SelectStartingPosition(GameManager_ActiveTurnTeam);

                GameManager_MapViewCenter.x =
                    UnitsManager_TeamMissionSupplies[GameManager_ActiveTurnTeam].starting_position.x;
                GameManager_MapViewCenter.y =
                    UnitsManager_TeamMissionSupplies[GameManager_ActiveTurnTeam].starting_position.y;

                UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].camera_position.x = GameManager_MapViewCenter.x;
                UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].camera_position.y = GameManager_MapViewCenter.y;

                UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].zoom_level = 64;

                GameManager_GameState = GAME_STATE_13_SITE_SELECTED;

            } else if (GameManager_DemoMode) {
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;
                return;
            }

            if (GameManager_IsMainMenuEnabled && GameManager_CanEndTurn(GameManager_PlayerTeam)) {
                GameManager_TryEndTurn();
            }
        } break;

        case GNW_KB_KEY_ESCAPE: {
            if (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
                GameManager_GameState = GAME_STATE_14_EXIT_SITE_SELECT;

            } else if (QuickBuild_MenuActive) {
#if !defined(NDEBUG)
                UnitsManager_DestroyUnit(QuickBuild_PreviewUnit.Get(), false);
                QuickBuild_MenuActive = false;

                QuickBuild_Menu();
#endif /* !defined(NDEBUG) */
            } else if (GameManager_Progress1) {
                GameManager_Progress1 = false;

            } else if (FactoryRally_IsPicking(GameManager_SelectedUnit.Get())) {
                /* the picking of the rally point of a factory ends (item 118) */
                FactoryRally_CancelPick(&*GameManager_SelectedUnit, true);

            } else if (SeriesCont_IsPicking(GameManager_SelectedUnit.Get())) {
                /* the picking of more lines for a builder's series ends (item 241) */
                SeriesCont_CancelPick(&*GameManager_SelectedUnit, true);

            } else if (GameManager_SelectedUnit != nullptr &&
                       (GameManager_SelectedUnit->follow_pick || GameManager_SelectedUnit->area_mode)) {
                /* the picking of the unit to follow (item 42) or of the work area (item 54) ends */
                Follow_CancelPick(&*GameManager_SelectedUnit, true);

                if (GameManager_SelectedUnit->area_mode) {
                    /* like the right click: the picked corners are dropped, the work area stays as it was */
                    GameManager_SelectedUnit->area_mode = false;

                    GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);
                    GameManager_UpdateDrawBounds();
                }

            } else if (GameManager_PopupButtons.popup_count) {
                GameManager_DeinitPopupButtons(false);

            } else if (Checklist_IsPanelOpen()) {
                Checklist_ClosePanel();
            } else if (Behavior_IsPanelOpen()) {
                Behavior_ClosePanel();
            } else if (CycleFilter_IsPanelOpen()) {
                CycleFilter_ClosePanel();
                CycleFilter_ClosePanel();

            } else if (MessageManager_MessageBox_IsActive) {
                MessageManager_ClearMessageBox();

            } else if (GameManager_DemoMode) {
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;

            } else if (OKCancelMenu_Menu(_(d2f1))) {
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;
            }
        } break;

        case GNW_KB_KEY_SPACE: {
            if (GameManager_DemoMode) {
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;
            }
        } break;

        case GNW_KB_KEY_KP_PLUS:
        case GNW_KB_KEY_EQUALS: {
            if (GameManager_IsMainMenuEnabled) {
                GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, Gfx_ZoomLevel + 1, 0, false);
            }
        } break;

        case GNW_KB_KEY_KP_MINUS: {
            if (GameManager_IsMainMenuEnabled) {
                GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, Gfx_ZoomLevel - 1, 0, false);
            }
        } break;

        case GNW_KB_KEY_SHIFT_DIVIDE:
        case 1019: {
            GameManager_MenuClickHelpButton();
        } break;

        case GNW_KB_KEY_F:
        case GNW_KB_KEY_SHIFT_F:
        case 1014: {
            GameManager_MenuClickFindButton();
        } break;

        case GNW_KB_KEY_G:
        case GNW_KB_KEY_SHIFT_G:
        case 1033: {
            ResourceManager_GetSoundManager().PlaySfx(IGRID0);
            GameManager_MenuClickGridButton(!GameManager_DisplayButtonGrid);
        } break;

        case GNW_KB_KEY_LEFTBRACKET: {
            GameManager_TextInput = "[";
        } break;

        case GNW_KB_KEY_LALT_F:
        case 1004: {
            if (GameManager_IsMainMenuEnabled) {
                GameManager_MenuClickFileButton(true);
            }
        } break;

        case GNW_KB_KEY_LALT_L: {
            if (GameManager_IsMainMenuEnabled) {
                if (Remote_IsNetworkGame) {
                    MessageManager_DrawMessage(_(5504), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODAL, true);

                } else {
                    GameManager_SaveLoadGame(false);
                }
            }
        } break;

        case GNW_KB_KEY_LALT_P: {
            PauseMenu_Menu();
        } break;

        case GNW_KB_KEY_LALT_S: {
            if (GameManager_IsMainMenuEnabled) {
                GameManager_SaveLoadGame(true);
            }
        } break;

        case GNW_KB_KEY_LALT_Z: {
#if !defined(NDEBUG)
            if (GameManager_IsMainMenuEnabled) {
                GameManager_DeinitPopupButtons(false);

                if (QuickBuild_MenuActive) {
                    UnitsManager_DestroyUnit(QuickBuild_PreviewUnit.Get(), false);
                    QuickBuild_MenuActive = false;
                }

                QuickBuild_Menu();
            }
#endif /* !defined(NDEBUG) */
        } break;

        case GNW_KB_KEY_LALT_X: {
            if (OKCancelMenu_Menu(_(ecbd))) {
                GameManager_GameState = GAME_STATE_3_MAIN_MENU;
                GameManager_DeinitPopupButtons(false);
            }
        } break;

        case GNW_KB_KEY_F1: {
            if ((GameManager_IsMainMenuEnabled ||
                 UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type != TEAM_TYPE_PLAYER) &&
                GameManager_SpottedEnemyPosition.x != -1) {
                GameManager_ManagePlayerAction();
                GameManager_UpdateMainMapView(MAP_VIEW_CENTER, GameManager_SpottedEnemyPosition.x,
                                              GameManager_SpottedEnemyPosition.y);

                if (GameManager_UnknownUnit3 != nullptr &&
                    GameManager_UnknownUnit3->IsVisibleToTeam(GameManager_PlayerTeam)) {
                    MessageManager_ClearMessageBox();
                    GameManager_MenuUnitSelect(&*GameManager_UnknownUnit3);
                } else {
                    MessageManager_DrawMessage(_(10eb), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
                }
            }
        } break;

        case GNW_KB_KEY_LALT_F3: {
#if !defined(NDEBUG)
            TaskDebugger_SetDebugMode();
#endif /* !defined(NDEBUG) */
        } break;

        case GNW_KB_KEY_LALT_T: {
#if !defined(NDEBUG)
            GameManager_ToggleTimerMode();
#endif /* !defined(NDEBUG) */
        } break;

        case GNW_KB_KEY_LALT_D: {
#if !defined(NDEBUG)
            if (GameManager_SelectedUnit && OrderGate_AdmitRequest(GameManager_SelectedUnit.Get(), ORDER_REQUEST_DEATH,
                                                                   ORDER_EXPLODE, ORDER_STATE_EXPLODE)) {
                UnitsManager_SetNewOrder(GameManager_SelectedUnit.Get(), ORDER_REQUEST_DEATH, ORDER_EXPLODE,
                                         ORDER_STATE_EXPLODE);
                GameManager_AutoSelectNext(GameManager_SelectedUnit.Get());
            }
#endif /* !defined(NDEBUG) */
        } break;

        case GNW_KB_KEY_LALT_F2: {
#if !defined(NDEBUG)
            {
                if (!GameManager_DebugDelayedEndTurn(UnitsManager_MobileLandSeaUnits) &&
                    !GameManager_DebugDelayedEndTurn(UnitsManager_MobileAirUnits) &&
                    !GameManager_DebugDelayedEndTurn(UnitsManager_StationaryUnits) &&
                    !GameManager_DebugDelayedEndTurn(UnitsManager_GroundCoverUnits) &&
                    !GameManager_DebugDelayedEndTurn(UnitsManager_ParticleUnits)) {
                    MessageManager_DrawMessage("Turn end is NOT delayed by units.", MESSAGE_BOX_INFO,
                                               MESSAGE_BOX_MODELESS);
                }
            }
#endif /* !defined(NDEBUG) */
        } break;

#if !defined(NDEBUG)
        case GNW_KB_KEY_CTRL_F2: {
            TacticalOverlay_Toggle();
            GameManager_UpdateDrawBounds();
        } break;

        case GNW_KB_KEY_CTRL_F3: {
            TacticalOverlay_CycleTeam();
            GameManager_UpdateDrawBounds();
        } break;
#endif /* !defined(NDEBUG) */

        case GNW_KB_KEY_CTRL_1:
        case GNW_KB_KEY_CTRL_2:
        case GNW_KB_KEY_CTRL_3:
        case GNW_KB_KEY_CTRL_4:
        case GNW_KB_KEY_CTRL_5:
        case GNW_KB_KEY_CTRL_6:
        case GNW_KB_KEY_CTRL_7: {
#if !defined(NDEBUG)
            TacticalOverlay_SetMode(key - GNW_KB_KEY_CTRL_1 + 1);
            GameManager_UpdateDrawBounds();
#endif /* !defined(NDEBUG) */
        } break;

        case GNW_KB_KEY_F5:
        case GNW_KB_KEY_F6:
        case GNW_KB_KEY_F7:
        case GNW_KB_KEY_F8: {
            if (GameManager_IsMainMenuEnabled) {
                if (team_info->screen_locations[key - GNW_KB_KEY_F5].x != -1) {
                    GameManager_UpdateMainMapView(MAP_VIEW_CENTER, team_info->screen_locations[key - GNW_KB_KEY_F5].x,
                                                  team_info->screen_locations[key - GNW_KB_KEY_F5].y);
                }
            }
        } break;

        case GNW_KB_KEY_UP: {
            GameManager_ArrowKeyFlags |= 1;
        } break;

        case GNW_KB_KEY_LEFT: {
            GameManager_ArrowKeyFlags |= 4;
        } break;

        case GNW_KB_KEY_RIGHT: {
            GameManager_ArrowKeyFlags |= 8;
        } break;

        case GNW_KB_KEY_DOWN: {
            GameManager_ArrowKeyFlags |= 2;
        } break;

        case GNW_KB_KEY_LALT_F5:
        case GNW_KB_KEY_LALT_F6:
        case GNW_KB_KEY_LALT_F7:
        case GNW_KB_KEY_LALT_F8: {
            team_info->screen_locations[key - GNW_KB_KEY_LALT_F5].x = GameManager_MapViewCenter.x;
            team_info->screen_locations[key - GNW_KB_KEY_LALT_F5].y = GameManager_MapViewCenter.y;

            MessageManager_DrawMessage(_(7615), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
        } break;

        case 1003: {
            if (GameManager_CanEndTurn(GameManager_PlayerTeam)) {
                GameManager_TryEndTurn();
            }
        } break;

        case 1005: {
            GameManager_MenuClickPreferencesButton();
        } break;

        case 1007: {
            GameManager_MenuClickPlayFlicButton();
        } break;

        case 1008: {
            GameManager_MenuClickPauseFlicButton();
        } break;

        case 1000 + WINDOW_CYCLE_CATEGORY_BUTTON: {
            GameManager_MenuClickCycleCategory(1);
        } break;

        case 1100 + WINDOW_CYCLE_CATEGORY_BUTTON: {
            /* the right mouse button */
            GameManager_MenuClickCycleCategory(-1);
        } break;

        case 1000 + WINDOW_CYCLE_PREVIOUS_BUTTON: {
            GameManager_MenuClickCycleUnit(-1);
        } break;

        case 1000 + WINDOW_CYCLE_NEXT_BUTTON: {
            GameManager_MenuClickCycleUnit(1);
        } break;

        case 1000 + WINDOW_CYCLE_IGNORE_BUTTON: {
            GameManager_ToggleIgnoreSelected();
        } break;

        case 1000 + WINDOW_CHECKLIST_BUTTON: {
            GameManager_MenuClickChecklistButton();
        } break;

        case 1000 + WINDOW_BEHAVIOR_BUTTON: {
            Behavior_Toggle();
        } break;

        case 1000 + WINDOW_EVENTS_BUTTON: {
            EventsButton_Toggle();
        } break;

        case 1000 + WINDOW_MOVE_UNITS_BUTTON: {
            GameManager_MenuClickMoveUnitsButton();
        } break;

        case 1000 + WINDOW_WATCH_AI_BUTTON: {
            AiButtons_Toggle(MENU_GUI_ITEM_WATCH_AI_BUTTON);
        } break;

        case 1000 + WINDOW_FAST_AI_BUTTON: {
            AiButtons_Toggle(MENU_GUI_ITEM_FAST_AI_BUTTON);
        } break;

        case 1015: {
            ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
            GameManager_MenuClickLockButton(!GameManager_DisplayButtonLock);
        } break;

        case 1016: {
            GameManager_MenuItems[MENU_GUI_ITEM_PREV_BUTTON].button->SetRestState(false);
            GameManager_SelectNextUnit(0);
            GameManager_MenuClickFindButton();
        } break;

        case 1017: {
            GameManager_MenuItems[MENU_GUI_ITEM_DONE_BUTTON].button->SetRestState(false);

            // the units go on with their orders in the player's turn only, the selected unit if it takes the order
            if (GameManager_IsShiftKeyPressed &&
                UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_PLAYER) {
                if (GameManager_IsPlayerTurn()) {
                    Access_RenewAttackOrders(UnitsManager_MobileLandSeaUnits, GameManager_PlayerTeam);
                    Access_RenewAttackOrders(UnitsManager_MobileAirUnits, GameManager_PlayerTeam);
                }

            } else if (GameManager_SelectedUnit != nullptr &&
                       GameManager_SelectedUnit->team == GameManager_PlayerTeam &&
                       UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_PLAYER) {
                if (GameManager_IsPlayerOrderAdmitted(&*GameManager_SelectedUnit)) {
                    UnitsManager_PerformAction(&*GameManager_SelectedUnit);
                }

            } else {
                GameManager_SelectNextUnit(1);
                GameManager_MenuClickFindButton();
            }
        } break;

        case 1018: {
            GameManager_MenuItems[MENU_GUI_ITEM_NEXT_BUTTON].button->SetRestState(false);
            GameManager_SelectNextUnit(1);
            GameManager_MenuClickFindButton();
        } break;

        case 1020: {
            GameManager_ManagePlayerAction();
            GameManager_MenuClickReportButton();
        } break;

        case 1021: {
            GameManager_ManagePlayerAction();
            GameManager_MenuClickChatGoalButton();
        } break;

        case 1026: {
            ResourceManager_GetSoundManager().PlaySfx(ISURV0);
            GameManager_MenuClickSurveyButton(!GameManager_DisplayButtonSurvey);
        } break;

        case 1027: {
            ResourceManager_GetSoundManager().PlaySfx(ISTAT0);
            GameManager_MenuClickStatusButton(!GameManager_DisplayButtonStatus);
        } break;

        case 1028: {
            ResourceManager_GetSoundManager().PlaySfx(ICOLO0);
            GameManager_MenuClickColorsButton(!GameManager_DisplayButtonColors);
        } break;

        case 1029: {
            ResourceManager_GetSoundManager().PlaySfx(IHITS0);
            GameManager_MenuClickHitsButton(!GameManager_DisplayButtonHits);
        } break;

        case 1030: {
            ResourceManager_GetSoundManager().PlaySfx(IAMMO0);
            GameManager_MenuClickAmmoButton(!GameManager_DisplayButtonAmmo);
        } break;

        case 1031: {
            ResourceManager_GetSoundManager().PlaySfx(IRANG0);
            GameManager_MenuClickRangeButton(!GameManager_DisplayButtonRange);
        } break;

        case 1032: {
            ResourceManager_GetSoundManager().PlaySfx(IVISI0);
            GameManager_MenuClickScanButton(!GameManager_DisplayButtonScan);
        } break;

        case MENU_LANDING_KEY_PARITY: {
            /* the button under Cancel of the screen where the landing site is picked (item 133) */
            if (GameManager_GameState == GAME_STATE_7_SITE_SELECT && GameManager_LandingSequence.button_3) {
                GameManager_CycleSiteParity();
            }
        } break;

        case 1034: {
            ResourceManager_GetSoundManager().PlaySfx(INAME0);
            GameManager_MenuClickPathsButton(!GameManager_DisplayButtonPaths);
        } break;

        case 1036: {
            ResourceManager_GetSoundManager().PlaySfx(IAMMO0);
            GameManager_MenuClickMinimap2xButton(!GameManager_DisplayButtonMinimap2x);
        } break;

        case 1037: {
            ResourceManager_GetSoundManager().PlaySfx(IAMMO0);
            GameManager_MenuClickMinimapTntButton(!GameManager_DisplayButtonMinimapTnt);
        } break;

        default: {
            if (!GameManager_ProcessFillEmptyKey(key) && !GameManager_ProcessRepeatBuildKey(key) &&
                !GameManager_ProcessIgnoreKey(key) && !GameManager_ProcessBuildHotkey(key) &&
                !GameManager_ProcessCloneKey(key) && !GameManager_ProcessPopupMenuInput(key) &&
                key >= GNW_INPUT_PRESS &&
                !GameManager_SiteSelectReleaseEvent) {
                if (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
                    if (key == GNW_KB_KEY_SHIFT_DIVIDE && GameManager_LandingSequence.button_1) {
                        GameManager_LandingSequence.button_1->PlaySound();

                    } else if (key == GNW_INPUT_PRESS + MENU_LANDING_KEY_PARITY &&
                               GameManager_LandingSequence.button_3) {
                        GameManager_LandingSequence.button_3->PlaySound();

                    } else if (GameManager_LandingSequence.button_2) {
                        GameManager_LandingSequence.button_2->PlaySound();
                    }

                } else {
                    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
                }

                GameManager_SiteSelectReleaseEvent = true;
            }
        } break;
    }
}

int32_t GameManager_GetBuilderUnitCursor(UnitInfo* unit1, int32_t grid_x, int32_t grid_y, UnitInfo* unit2) {
    int32_t result;

    /* a builder at work or in its finished building trades material with its neighbours in x-fer mode */
    if (unit1->cursor == CURSOR_ARROW_NE && unit1->IsTransferringBuilder()) {
        UnitInfo* const target = Access_GetUnit2(grid_x, grid_y, GameManager_PlayerTeam);

        if (target && target != unit1 && target->hits > 0 &&
            (GameManager_IsValidTransferTarget(target, unit1) || TransferProxy_Reaches(unit1, target)) &&
            target->GetOrder() != ORDER_CLEAR && !target->IsDisabled() &&
            target->GetOrder() != ORDER_BUILD && !target->IsTransferringBuilder() &&
            ((target->flags & STATIONARY) || target->GetOrderState() == ORDER_STATE_EXECUTING_ORDER) &&
            (ResourceManager_GetUnit(target->GetUnitType()).GetCargoType() ==
                 ResourceManager_GetUnit(unit1->GetUnitType()).GetCargoType() ||
             ((target->flags & STATIONARY) &&
              GameManager_GetUnitWithCargoType(target->GetComplex(),
                                               ResourceManager_GetUnit(unit1->GetUnitType()).GetCargoType())))) {
            /* the click hands this unit to GameManager_TransferCargo() */
            GameManager_Unit = target;

            return CURSOR_TRANSFER;
        }

        return unit2 ? CURSOR_FRIEND : CURSOR_UNIT_NO_GO;
    }

    if (unit1->GetOrderState() == ORDER_STATE_UNIT_READY) {
        if (ConstructorBlocks_IsWaitingInBlock(unit1)) {
            /* items 183, 190: a constructor in the middle of its finished block leaves onto one of its squares or a
             * square next to it
             */
            if (ConstructorBlocks_CanLeaveTo(unit1, grid_x, grid_y)) {
                result = CURSOR_UNIT_GO;

            } else if (unit2) {
                result = CURSOR_FRIEND;

            } else {
                result = CURSOR_UNIT_NO_GO;
            }

        } else if (unit1->IsHoldingFinishedUnit() &&
                   GameManager_IsUnitNextToPosition(unit1->GetParent(), grid_x, grid_y) &&
                   Access_IsAccessible(unit1->GetUnitType(), GameManager_PlayerTeam, grid_x, grid_y,
                                       AccessModifier_SameClassBlocks)) {
            result = CURSOR_UNIT_GO;

        } else if (unit2) {
            result = CURSOR_FRIEND;

        } else {
            result = CURSOR_UNIT_NO_GO;
        }

    } else if (unit1->GetOrderState() == ORDER_STATE_SELECT_SITE && GameManager_IsSeriesBuild(unit1)) {
        result = GameManager_GetSeriesCursor(unit1, grid_x, grid_y);

    } else if (unit1->GetOrderState() == ORDER_STATE_SELECT_SITE) {
        int32_t unit_grid_x;
        int32_t unit_grid_y;
        int32_t target_grid_x;
        int32_t target_grid_y;

        unit_grid_x = unit1->grid_x;
        unit_grid_y = unit1->grid_y;

        /* item 205: the next line of a chain starts at the end of the line before it */
        if (unit1->GetUnitType() == ENGINEER && !GameManager_PathChainEnds.empty() &&
            !GameManager_IsSquareBuild(unit1)) {
            unit_grid_x = GameManager_PathChainEnds.back().x;
            unit_grid_y = GameManager_PathChainEnds.back().y;

            if (grid_x == unit_grid_x && grid_y == unit_grid_y) {
                return CURSOR_UNIT_NO_GO;
            }
        }

        if (GameManager_IsSquareBuild(unit1)) {
            /* the 2x2 square that includes the engineer's square, the mouse picks which of the four */
            target_grid_x = (unit_grid_x <= grid_x) ? unit_grid_x : unit_grid_x - 1;
            target_grid_y = (unit_grid_y <= grid_y) ? unit_grid_y : unit_grid_y - 1;

            /* item 188: the mouse on the engineer's own square takes the first of the four squares that is free */
            if (grid_x == unit_grid_x && grid_y == unit_grid_y &&
                !GameManager_IsSquareBuildAccessible(unit1, target_grid_x, target_grid_y)) {
                for (const auto& offset : {Point(-1, 0), Point(0, -1), Point(-1, -1)}) {
                    if (GameManager_IsSquareBuildAccessible(unit1, unit_grid_x + offset.x, unit_grid_y + offset.y)) {
                        target_grid_x = unit_grid_x + offset.x;
                        target_grid_y = unit_grid_y + offset.y;
                        break;
                    }
                }
            }

            if (GameManager_IsSquareBuildAccessible(unit1, target_grid_x, target_grid_y)) {
                UnitsManager_MoveUnit(&*GameManager_TempTape, target_grid_x, target_grid_y);

                return CURSOR_MAP2;
            }

            return CURSOR_UNIT_NO_GO;
        }

        if (unit1->GetUnitType() == ENGINEER) {
            target_grid_x = grid_x;
            target_grid_y = grid_y;

        } else {
            if (unit_grid_x <= grid_x) {
                if (unit_grid_x >= grid_x) {
                    target_grid_x = GameManager_TempTape->grid_x;

                } else {
                    target_grid_x = unit_grid_x;
                }

            } else {
                target_grid_x = unit_grid_x - 1;
            }

            if (unit_grid_y <= grid_y) {
                if (unit_grid_y >= grid_y) {
                    target_grid_y = GameManager_TempTape->grid_y;

                } else {
                    target_grid_y = unit_grid_y;
                }

            } else {
                target_grid_y = unit_grid_y - 1;
            }
        }

        if (unit1->GetUnitType() == MASTER) {
            if (UnitsManager_IsMasterBuilderPlaceable(unit1, target_grid_x, target_grid_y)) {
                UnitsManager_MoveUnit(&*GameManager_TempTape, target_grid_x, target_grid_y);

                if (target_grid_x <= grid_x && target_grid_x + 1 >= grid_x && target_grid_y <= grid_y &&
                    target_grid_y + 1 >= grid_y) {
                    result = CURSOR_MAP2;

                } else {
                    result = CURSOR_UNIT_NO_GO;
                }

            } else {
                result = CURSOR_UNIT_NO_GO;
            }

        } else if (UnitsManager_MoveUnitAndParent(&*GameManager_TempTape, target_grid_x, target_grid_y) ||
                   (unit1->GetUnitType() == ENGINEER &&
                    (TerrainSkip_IsSkippable(unit1->team, unit1->GetConstructedUnitType(),
                                             AutoRoadBridge_IsActive(unit1), target_grid_x, target_grid_y) ||
                     /* item 244b: a unit on the end of a line does not keep it from being picked */
                     LineUnits_IgnoringUnits({Point(target_grid_x, target_grid_y)}, [target_grid_x, target_grid_y]() {
                         return UnitsManager_MoveUnitAndParent(&*GameManager_TempTape, target_grid_x,
                                                               target_grid_y) != 0;
                     })))) {
            /* item 244: a line may end on a square that has the item already */
            if (unit1->GetUnitType() == ENGINEER) {
                if ((grid_x == unit_grid_x || grid_y == unit_grid_y) &&
                    GameManager_IsPathLineBuildable(unit1, Point(unit_grid_x, unit_grid_y),
                                                    Point(target_grid_x, target_grid_y),
                                                    !GameManager_PathChainEnds.empty())) {
                    const bool moved = GameManager_TempTape->grid_x != target_grid_x ||
                                       GameManager_TempTape->grid_y != target_grid_y;

                    UnitsManager_MoveUnit(&*GameManager_TempTape, target_grid_x, target_grid_y);

                    /* item 244: the frames of the squares of the line follow the tape */
                    if (moved) {
                        GameManager_UpdateDrawBounds();
                    }

                    result = CURSOR_MAP2;

                } else {
                    result = CURSOR_UNIT_NO_GO;
                }

            } else {
                UnitsManager_MoveUnit(&*GameManager_TempTape, target_grid_x, target_grid_y);

                if (target_grid_x <= grid_x && target_grid_x + 1 >= grid_x && target_grid_y <= grid_y &&
                    target_grid_y + 1 >= grid_y) {
                    result = CURSOR_MAP2;

                } else {
                    result = CURSOR_UNIT_NO_GO;
                }
            }

        } else {
            result = CURSOR_UNIT_NO_GO;
        }

    } else if (unit2) {
        result = CURSOR_FRIEND;

    } else {
        result = CURSOR_UNIT_NO_GO;
    }

    return result;
}

int32_t GameManager_GetAirUnitCursor(UnitInfo* unit1, int32_t grid_x, int32_t grid_y, UnitInfo* unit2) {
    if (unit1->flags & STATIONARY) {
        return unit2 ? CURSOR_FRIEND : CURSOR_UNIT_NO_GO;
    }

    UnitInfo* parent;
    int32_t result;

    parent = unit1->GetParent();

    if (GameManager_IsActivationAdmitted(unit1) && GameManager_IsUnitNextToPosition(parent, grid_x, grid_y) &&
        Access_IsAccessible(unit1->GetUnitType(), GameManager_PlayerTeam, grid_x, grid_y,
                            AccessModifier_SameClassBlocks)) {
        if ((unit1->flags & MOBILE_AIR_UNIT) && parent->grid_x <= grid_x && (parent->grid_x) + 1 >= grid_x &&
            parent->grid_y <= grid_y && (parent->grid_y) + 1 >= grid_y) {
            result = CURSOR_FRIEND;

        } else {
            result = CURSOR_ACTIVATE;
        }

    } else if (unit2) {
        result = CURSOR_FRIEND;

    } else {
        result = CURSOR_UNIT_NO_GO;
    }

    return result;
}

bool GameManager_IsUnitNotInAir(UnitInfo* unit) {
    return !(unit->flags & MOBILE_AIR_UNIT) || !(unit->flags & HOVERING);
}

UnitInfo* GameManager_GetTransferSource(UnitInfo* unit, UnitInfo* target) {
    /* a building without cargo of its own (e.g. a connector) transfers through the storage of its complex */
    if (ResourceManager_GetSettings()->GetNumericValue("connector_transfer") && unit->GetComplex() &&
        (unit->flags & STATIONARY) &&
        ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType() == Unit::CargoType::CARGO_TYPE_NONE) {
        const auto cargo_type = ResourceManager_GetUnit(target->GetUnitType()).GetCargoType();

        if (cargo_type >= Unit::CargoType::CARGO_TYPE_RAW && cargo_type <= Unit::CargoType::CARGO_TYPE_GOLD) {
            return GameManager_GetUnitWithCargoType(unit->GetComplex(), cargo_type);
        }
    }

    return nullptr;
}

UnitInfo* GameManager_GetUnitWithCargoType(Complex* complex, int32_t cargo_type) {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetComplex() == complex &&
            ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() == cargo_type) {
            return it->Get();
        }
    }

    return nullptr;
}

/* Whether the player can have the container of the stored unit activate it: the container takes the player's orders,
 * and the unit is ready to leave.
 */
bool GameManager_IsActivationAdmitted(UnitInfo* unit) {
    const UnitInfo* const parent = unit->GetParent();

    return parent && OrderGate_Admit(parent, ORDER_ISSUER_PLAYER, GameManager_PlayerTeam) &&
           UnitsManager_IsReadyToLeave(unit);
}

/* Gives the unit that a transfer from the unit to the chosen unit goes to: the chosen unit, or for a mobile unit that
 * chose a building, a building of its complex that takes the same cargo. A building without cargo of its own transfers
 * through the storage of its complex.
 */
UnitInfo* GameManager_GetTransferPartner(UnitInfo* unit, UnitInfo* chosen_unit) {
    UnitInfo* result{nullptr};

    if (UnitInfo* const source = GameManager_GetTransferSource(unit, chosen_unit)) {
        unit = source;
    }

    if (UnitsManager_IsValidPartner(unit, chosen_unit, ORDER_TRANSFER)) {
        result = chosen_unit;

    } else if (!(unit->flags & STATIONARY) && (chosen_unit->flags & STATIONARY) && chosen_unit->GetComplex()) {
        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
             it != it_end && !result; ++it) {
            if ((*it).GetComplex() == chosen_unit->GetComplex() &&
                UnitsManager_IsValidPartner(unit, it->Get(), ORDER_TRANSFER)) {
                result = it->Get();
            }
        }
    }

    return result;
}

int32_t GameManager_GetUnitActionCursor(UnitInfo* unit1, int32_t grid_x, int32_t grid_y, UnitInfo* unit2) {
    int32_t result;

    uint32_t flags = GameManager_MaxSpy ? AccessModifier_IgnoreVisibility : AccessModifier_NoModifiers;

    if (Access_IsAccessible(unit1->GetUnitType(), GameManager_PlayerTeam, grid_x, grid_y,
                            AccessModifier_SameClassBlocks | flags)) {
        if (unit2 && (unit2->flags & MOBILE_AIR_UNIT)) {
            result = CURSOR_FRIEND;

        } else if (unit1->GetOrder() == ORDER_CLEAR) {
            result = CURSOR_UNIT_NO_GO;

        } else if (GameManager_IsShiftKeyPressed) {
            result = CURSOR_WAY;

        } else {
            result = CURSOR_UNIT_GO;
        }

    } else if (unit2) {
        if (unit1->cursor == CURSOR_ARROW_SW && unit1->storage < unit1->GetBaseValues()->GetAttribute(ATTRIB_STORAGE)) {
            /* a sea transport next to a finished building takes in the builder that waits in it */
            UnitInfo* const builder = unit1->GetUnitType() == SEATRANS
                                          ? BuilderPickup_GetWaitingBuilder(grid_x, grid_y, GameManager_PlayerTeam)
                                          : nullptr;

            if (builder && BuilderPickup_IsNextToBuilding(builder, unit1->grid_x, unit1->grid_y)) {
                GameManager_Unit = builder;

                return CURSOR_LOAD;
            }

            GameManager_Unit = Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, MOBILE_LAND_UNIT);

            if (GameManager_Unit && UnitsManager_IsWaitingPassenger(unit1, GameManager_Unit)) {
                if (unit1->GetUnitType() == CLNTRANS &&
                    (GameManager_Unit->GetUnitType() == COMMANDO || GameManager_Unit->GetUnitType() == INFANTRY)) {
                    result = CURSOR_LOAD;

                } else if (unit1->GetUnitType() == SEATRANS) {
                    result = CURSOR_LOAD;

                } else if (unit2) {
                    result = CURSOR_FRIEND;

                } else {
                    result = CURSOR_UNIT_NO_GO;
                }

            } else if (unit2) {
                result = CURSOR_FRIEND;

            } else {
                result = CURSOR_UNIT_NO_GO;
            }

        } else if (unit1->cursor == CURSOR_HIDDEN) {
            result = CURSOR_FRIEND;

        } else {
            GameManager_Unit = Access_GetUnit2(grid_x, grid_y, GameManager_PlayerTeam);

            /* a builder at work is next to the unit if any of the four squares it works on is (item 148) */
            if (GameManager_Unit &&
                (Access_IsNextToUnit(unit1, GameManager_Unit) ||
                 (unit1->cursor == CURSOR_ARROW_NE && TransferProxy_Reaches(unit1, GameManager_Unit)))) {
                switch (unit1->cursor) {
                    case CURSOR_ARROW_NE: {
                        if (GameManager_GetTransferPartner(unit1, GameManager_Unit) ||
                            UnitsManager_IsOfferedPartner(unit1, GameManager_Unit, ORDER_TRANSFER)) {
                            result = CURSOR_TRANSFER;

                        } else {
                            result = CURSOR_FRIEND;
                        }
                    } break;

                    case CURSOR_ARROW_E: {
                        if (UnitsManager_IsOfferedPartner(unit1, GameManager_Unit, ORDER_REPAIR)) {
                            result = CURSOR_REPAIR;

                        } else {
                            result = CURSOR_FRIEND;
                        }
                    } break;

                    case CURSOR_ARROW_SE: {
                        /* upgrade mode of a repair unit */
                        if (RepairUpgrade_CanUpgrade(unit1, GameManager_Unit)) {
                            result = CURSOR_REPAIR;

                        } else {
                            result = CURSOR_FRIEND;
                        }
                    } break;

                    case CURSOR_ARROW_S: {
                        if (UnitsManager_IsOfferedPartner(unit1, GameManager_Unit, ORDER_RELOAD)) {
                            result = CURSOR_RELOAD;

                        } else {
                            result = CURSOR_FRIEND;
                        }
                    } break;

                    default: {
                        result = CURSOR_FRIEND;
                    } break;
                }

            } else {
                result = CURSOR_FRIEND;
            }
        }

    } else {
        result = CURSOR_UNIT_NO_GO;
    }

    return result;
}

bool GameManager_IsValidTransferTarget(UnitInfo* unit1, UnitInfo* unit2) {
    bool result;

    if (unit1 != unit2) {
        SmartPointer<Complex> complex;

        complex = unit2->GetComplex();

        if (complex != nullptr) {
            for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                 it != it_end; ++it) {
                if (complex == (*it).GetComplex() && Access_IsNextToUnit(it->Get(), unit1)) {
                    return true;
                }
            }

            result = false;

        } else {
            result = Access_IsNextToUnit(unit2, unit1);
        }

    } else {
        result = false;
    }

    return result;
}

bool GameManager_IsValidStealTarget(UnitInfo* unit1, UnitInfo* unit2) {
    bool result;

    if (!UnitsManager_IsValidStealthTarget(unit1, unit2, ORDER_AWAIT_STEAL_UNIT)) {
        result = false;

    } else {
        Cursor_DrawStealthActionChanceCursor(
            UnitsManager_GetStealthChancePercentage(unit1, unit2, ORDER_AWAIT_STEAL_UNIT), CURSOR_STEAL);

        result = true;
    }

    return result;
}

bool GameManager_IsValidDisableTarget(UnitInfo* unit1, UnitInfo* unit2) {
    bool result;

    if (!UnitsManager_IsValidStealthTarget(unit1, unit2, ORDER_AWAIT_DISABLE_UNIT)) {
        result = false;

    } else {
        Cursor_DrawStealthActionChanceCursor(
            UnitsManager_GetStealthChancePercentage(unit1, unit2, ORDER_AWAIT_DISABLE_UNIT), CURSOR_DISABLE);

        result = true;
    }

    return result;
}

int32_t GameManager_GetMilitaryCursor(UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    if (GameManager_SelectedUnit->delayed_reaction) {
        return CURSOR_UNIT_NO_GO;
    }

    if (GameManager_SelectedUnit->GetUnitType() != COMMANDO) {
        if (GameManager_SelectedUnit->weapon != 2) {
            return CURSOR_UNIT_NO_GO;
        }

        if (GameManager_SelectedUnit->ammo == 0) {
            if (GameManager_SelectedUnit->GetUnitList() == nullptr) {
                return CURSOR_UNIT_NO_GO;
            }
        }
    }

    {
        UnitInfo* target = Access_GetAttackTarget(GameManager_SelectedUnit.Get(), grid_x, grid_y);

        if (target) {
            if (GameManager_SelectedUnit->GetUnitType() == COMMANDO && GameManager_SelectedUnit->targeting_mode == 0) {
                if (GameManager_IsUnitNextToPosition(GameManager_SelectedUnit.Get(), grid_x, grid_y)) {
                    if (GameManager_SelectedUnit->cursor == CURSOR_ARROW_NW ||
                        GameManager_SelectedUnit->cursor == CURSOR_HIDDEN) {
                        if (GameManager_IsValidDisableTarget(GameManager_SelectedUnit.Get(), target)) {
                            return CURSOR_DISABLE;
                        }
                    }

                    if (GameManager_SelectedUnit->cursor == CURSOR_ARROW_W ||
                        GameManager_SelectedUnit->cursor == CURSOR_HIDDEN) {
                        if (GameManager_IsValidStealTarget(GameManager_SelectedUnit.Get(), target)) {
                            return CURSOR_STEAL;
                        }
                    }
                }
            }

            if (GameManager_SelectedUnit->weapon != 2) {
                return CURSOR_UNIT_NO_GO;
            }

            if (GameManager_SelectedUnit->ammo == 0 && GameManager_SelectedUnit->GetUnitList() == nullptr) {
                return CURSOR_UNIT_NO_GO;
            }

            {
                int32_t result;

                if (Access_IsWithinAttackRange(GameManager_SelectedUnit.Get(), grid_x, grid_y,
                                               GameManager_SelectedUnit->GetBaseValues()->GetAttribute(ATTRIB_RANGE))) {
                    if (GameManager_SelectedUnit->ammo > 0) {
                        result = CURSOR_ENEMY;

                    } else {
                        result = CURSOR_UNIT_NO_GO;
                    }

                } else if (GameManager_SelectedUnit->flags & STATIONARY) {
                    result = CURSOR_UNIT_NO_GO;

                } else {
                    result = CURSOR_FAR_TARGET;
                }

                if (result != CURSOR_UNIT_NO_GO) {
                    Cursor_DrawAttackPowerCursor(GameManager_SelectedUnit.Get(), target, result);
                }

                return result;
            }

        } else {
            return CURSOR_UNIT_NO_GO;
        }
    }
}

void GameManager_UnitSelectOther(UnitInfo* unit1, UnitInfo* unit2, int32_t grid_x, int32_t grid_y) {
    if (unit1 != unit2) {
        GameManager_DeinitPopupButtons(false);
        GameManager_UpdateDrawBounds();
        GameManager_MenuUnitSelect(unit2);

    } else {
        GameManager_SelectCellUnit(unit1, grid_x, grid_y);
    }
}

void GameManager_UnitSelect(UnitInfo* unit) {
    /* the picking of the unit to follow belongs to the unit it was started on */
    if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit != unit) {
        Follow_CancelPick(&*GameManager_SelectedUnit, false);
        FactoryRally_CancelPick(&*GameManager_SelectedUnit, false);
        SeriesCont_CancelPick(&*GameManager_SelectedUnit, false);
    }

    GameManager_DeinitPopupButtons(false);
    GameManager_UpdateDrawBounds();
    GameManager_MenuUnitSelect(unit);

    SDL_assert(unit != nullptr);

    if (unit->team == GameManager_ActiveTurnTeam &&
        UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type == TEAM_TYPE_PLAYER) {
        if (unit->flags & STATIONARY) {
            GameManager_InitPopupButtons(unit);
        }

        GameManager_DrawUnitStatusMessage(unit);
        GameManager_PlayUnitStatusVoice(unit);
    }
}

/* Selects the unit of the cell that a click selects after the selected unit.
 */
void GameManager_SelectCellUnit(UnitInfo* selected, int32_t grid_x, int32_t grid_y) {
    UnitInfo* unit = Access_GetCellSelection(selected, grid_x, grid_y, GameManager_PlayerTeam);

    if (unit && unit != selected) {
        GameManager_UnitSelect(unit);
    }
}

void GameManager_ClickUnit(UnitInfo* unit1, UnitInfo* unit2, int32_t grid_x, int32_t grid_y) {
    if (unit1 == unit2) {
        unit1->ClearUnitList();
        GameManager_DrawUnitStatusMessage(unit1);

        if (GameManager_PopupButtons.popup_count) {
            GameManager_DeinitPopupButtons(false);

        } else if (GameManager_InitPopupButtons(unit1)) {
            return;
        }
    }

    unit2 = Access_GetCellSelection(unit1, grid_x, grid_y, GameManager_PlayerTeam);

    if (unit2 && unit2 != unit1) {
        /* another team's group is not the player's to break up */
        if (unit2->team == GameManager_PlayerTeam) {
            unit2->ClearUnitList();
        }

        GameManager_UnitSelect(unit2);
    }
}

bool GameManager_UpdateSelection(UnitInfo* unit1, UnitInfo* unit2, int32_t grid_x, int32_t grid_y) {
    bool result;

    if (unit2 && unit2->team != GameManager_PlayerTeam) {
        GameManager_UnitSelectOther(unit1, unit2, grid_x, grid_y);

        result = false;

    } else if (GameManager_IsPlayerTurn()) {
        if (GameManager_IsShiftKeyPressed && unit1 && unit2) {
            if (unit2->team == GameManager_PlayerTeam && !unit2->IsDisabled() &&
                unit1->team == GameManager_PlayerTeam && !unit1->IsDisabled()) {
                if (unit2->GetFirstFromUnitList() == unit1) {
                    unit2->ClearUnitList();

                } else if (unit1 != unit2 && (unit1->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) &&
                           (unit2->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) &&
                           unit1->GetOrderState() == ORDER_STATE_EXECUTING_ORDER &&
                           unit2->GetOrderState() == ORDER_STATE_EXECUTING_ORDER) {
                    SmartList<UnitInfo>* units = unit1->GetUnitList();

                    if (!units || units->GetCount() < 10) {
                        unit2->ClearUnitList();
                        unit2->AssignUnitList(unit1);

                        Access_UpdateMultiSelection(unit1);
                    }
                }

                GameManager_UpdateDrawBounds();

                result = false;

            } else {
                result = false;
            }

        } else {
            result = true;
        }

    } else {
        GameManager_SelectCellUnit(unit1, grid_x, grid_y);

        result = false;
    }

    return result;
}

void GameManager_SetGridOffset(int32_t grid_x_offset, int32_t grid_y_offset) {
    if (!ResourceManager_GetSettings()->GetNumericValue("click_scroll") ||
        (GameManager_MouseButtons & MOUSE_PRESS_LEFT) || GameManager_RenderState == 2) {
        GameManager_GridOffset.x = grid_x_offset;
        GameManager_GridOffset.y = grid_y_offset;
    }
}

/* the selected unit is a builder that takes the build keys (Repeat last build, item 243's build hotkeys) */
static bool GameManager_TakesBuildKeys(UnitInfo* unit) {
    return unit && unit->team == GameManager_PlayerTeam &&
           UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER && GameManager_IsMainMenuEnabled &&
           (unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER) &&
           (GameManager_GameState != GAME_STATE_9_END_TURN || GameManager_PlayMode == PLAY_MODE_SIMULTANEOUS_MOVES) &&
           (GameManager_PlayMode != PLAY_MODE_TURN_BASED || GameManager_ActiveTurnTeam == GameManager_PlayerTeam) &&
           GameManager_GameState != GAME_STATE_7_SITE_SELECT && !QuickBuild_MenuActive;
}

bool GameManager_CanStartBuildByKey(UnitInfo* unit) {
    return GameManager_TakesBuildKeys(unit) &&
           /* a builder that ran out of movement on its way stands still with its move order */
           (unit->GetOrder() == ORDER_AWAIT || unit->GetOrder() == ORDER_MOVE) &&
           unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER;
}

/* a key gives the build now, or when the builder has finished its move */
static bool GameManager_CanOrderBuildByKey(UnitInfo* unit) {
    return GameManager_CanStartBuildByKey(unit) || (GameManager_TakesBuildKeys(unit) && unit->IsMoveUnderWay());
}

/* the status and the way of a stopped move on the map give way to the build, then the next unit is selected */
static void GameManager_BuildStartedByKey(UnitInfo* unit) {
    if (GameManager_SelectedUnit == unit) {
        GameManager_UpdateInfoDisplay(unit);
        GameManager_UpdateDrawBounds();
    }

    GameManager_AutoSelectNext(unit);
}

/* Starts the build of a key, for a builder that is moving when it has stopped. */
static void GameManager_BuildByKey(UnitInfo* unit, const std::function<bool(UnitInfo*)>& start) {
    const auto command = [start](UnitInfo* builder) {
        GameManager_DeinitPopupButtons(true);

        if (GameManager_CanStartBuildByKey(builder) && start(builder)) {
            GameManager_BuildStartedByKey(builder);
        }
    };

    GameManager_DeinitPopupButtons(true);

    if (!BuildWait_Hold(unit, BUILD_WAIT_BUILD, command)) {
        command(unit);
    }
}

/* item 243: a build hotkey with an engineer or constructor selected starts its build; true when the key is one */
static bool GameManager_ProcessBuildHotkey(int32_t key) {
    if (!BuildHotkeys_IsOn()) {
        return false;
    }

    const int32_t hotkey = BuildHotkeys_NormalizeKey(key);
    const BuildHotkey* const build = hotkey ? BuildHotkeys_Find(hotkey) : nullptr;
    UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!build || !GameManager_CanOrderBuildByKey(unit)) {
        return false;
    }

    GameManager_BuildByKey(
        unit, [copy = *build](UnitInfo* builder) { return BuildMenu_StartHotkeyBuild(builder, copy); });

    return true;
}

/* item 352: the type of the player's building, road, bridge or platform at the square, or of the building a builder of
 * the player is at work on there; INVALID_ID without one
 */
static ResourceID GameManager_GetCloneType(int32_t grid_x, int32_t grid_y) {
    const UnitInfo* unit = Access_GetCellTeamUnit(nullptr, grid_x, grid_y, GameManager_PlayerTeam);

    if (unit && (unit->flags & STATIONARY)) {
        return unit->GetUnitType();
    }

    if (unit && (unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER) &&
        unit->GetOrder() == ORDER_BUILD && unit->GetBuildList()->GetCount() > 0) {
        return unit->GetConstructedUnitType();
    }

    unit = Access_GetTeamUnit(grid_x, grid_y, GameManager_PlayerTeam, GROUND_COVER);

    if (unit && (unit->GetUnitType() == ROAD || unit->GetUnitType() == BRIDGE || unit->GetUnitType() == WTRPLTFM)) {
        return unit->GetUnitType();
    }

    return INVALID_ID;
}

/* item 352: the selected builder gets the order for the type of the building under the mouse, at the usual speed */
static bool GameManager_ProcessCloneKey(int32_t key) {
    if (key <= 0 || key >= 256 || !ResourceManager_GetSettings()->GetNumericValue("quick_clone_build") ||
        !GameManager_IsQuickKey(key, "key_clone_build")) {
        return false;
    }

    UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!GameManager_CanOrderBuildByKey(unit)) {
        MessageManager_DrawMessage(_(df73), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        return true;
    }

    const Rect& map = WindowManager_GetWindow(WINDOW_MAIN_MAP)->window;
    const bool is_over_map = GameManager_MouseX >= map.ulx && GameManager_MouseX <= map.lrx &&
                             GameManager_MouseY >= map.uly && GameManager_MouseY <= map.lry;
    BuildHotkey build;

    if (is_over_map) {
        /* the square itself: the unit menu of the builder may lie over the building */
        const int32_t map_x = ((GameManager_MouseX - map.ulx) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR +
                              GameManager_MapWindowDrawBounds.ulx;
        const int32_t map_y = ((GameManager_MouseY - map.uly) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR +
                              GameManager_MapWindowDrawBounds.uly;

        build.unit_type = GameManager_GetCloneType(map_x / GFX_MAP_TILE_SIZE, map_y / GFX_MAP_TILE_SIZE);
    }

    if (build.unit_type == INVALID_ID) {
        MessageManager_DrawMessage(_(df74), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        return true;
    }

    build.build_rate = BuildMenu_GetUsualBuildRate(unit);

    GameManager_BuildByKey(unit, [build](UnitInfo* builder) { return BuildMenu_StartHotkeyBuild(builder, build); });

    return true;
}

void GameManager_RepeatLastBuild() {
    UnitInfo* unit = GameManager_SelectedUnit.Get();

    if (GameManager_CanOrderBuildByKey(unit)) {
        GameManager_BuildByKey(unit, &BuildMenu_RepeatLastBuild);
    }
}

void GameManager_UpdatePopupHint() {
    static UnitInfo* hint_unit{nullptr};
    static int32_t hint_button{-1};
    static const struct PopupButtons* hint_menu{nullptr};
    static bool hint_shown{false};
    static uint32_t hint_draw_count{0};

    UnitInfo* unit{nullptr};
    int32_t button{-1};

    const struct PopupButtons* menu{nullptr};

    if (GameManager_PopupButtons.popup_count && GameManager_SelectedUnit != nullptr) {
        unit = &*GameManager_SelectedUnit;

        for (const auto& item : GameManager_PopupMenuButtons) {
            const Rect bounds = item.button->GetBounds();

            if (item.index >= 0 && GameManager_MouseX >= bounds.ulx && GameManager_MouseX < bounds.lrx &&
                GameManager_MouseY >= bounds.uly && GameManager_MouseY < bounds.lry) {
                menu = item.menu;
                button = item.index;
            }
        }
    }

    if (unit == hint_unit && menu == hint_menu && button == hint_button) {
        return;
    }

    /* only remove our own hint, never a message that was drawn after it (e.g. the result of Upgrade All) */
    if (hint_shown && MessageManager_MessageBox_IsActive && hint_draw_count == MessageManager_DrawCount) {
        MessageManager_ClearMessageBox();
    }

    hint_shown = false;
    hint_unit = unit;
    hint_button = button;
    hint_menu = menu;

    if (button >= 0 && UnitsManager_Popup_ShowHint(unit, menu, button)) {
        hint_shown = true;
        hint_draw_count = MessageManager_DrawCount;
    }
}

/* item 362: the middle button, pressed over the map and held, drags the map along with the mouse; true while it does.
 * The view stops at the edge of the map and goes back as soon as the mouse does.
 */
static bool GameManager_ProcessMapDrag(bool is_over_map) {
    static bool was_down{false};
    static bool is_dragging{false};
    static int32_t last_x;
    static int32_t last_y;
    /* the part of a map pixel that is left over, the view moves by whole ones */
    static int32_t rest_x;
    static int32_t rest_y;

    const bool is_down = mouse_is_middle_down() != 0;
    int32_t mouse_x;
    int32_t mouse_y;

    mouse_get_position(&mouse_x, &mouse_y);

    if (!is_down) {
        is_dragging = false;

    } else if (!was_down) {
        is_dragging = is_over_map && GameManager_RenderState == 0 &&
                      ResourceManager_GetSettings()->GetNumericValue("map_middle_drag") != 0;
        last_x = mouse_x;
        last_y = mouse_y;
        rest_x = 0;
        rest_y = 0;
    }

    was_down = is_down;

    if (is_dragging && (mouse_x != last_x || mouse_y != last_y)) {
        const int32_t x = (last_x - mouse_x) * Gfx_MapScalingFactor + rest_x;
        const int32_t y = (last_y - mouse_y) * Gfx_MapScalingFactor + rest_y;
        const int32_t step_x = x / GFX_SCALE_DENOMINATOR;
        const int32_t step_y = y / GFX_SCALE_DENOMINATOR;

        rest_x = x - step_x * GFX_SCALE_DENOMINATOR;
        rest_y = y - step_y * GFX_SCALE_DENOMINATOR;
        last_x = mouse_x;
        last_y = mouse_y;

        GameManager_UpdateMainMapView(MAP_VIEW_DRAG, step_x, step_y);
    }

    return is_dragging;
}

void GameManager_ProcessInput() {
    WindowInfo* window;
    uint8_t window_index;
    uint8_t window_cursor;

    GameManager_ProcessKey();

#if !defined(NDEBUG)
    /* [ENDTURN n] (item 292) */
    DebugInspect_Tick();
#endif /* !defined(NDEBUG) */

    if (GameManager_ArrowKeyFlags) {
        Point position_change(0, 0);

        if (GameManager_ArrowKeyFlags & 1) {
            if (input_is_up_arrow_pressed()) {
                position_change.y = -1;
            } else {
                GameManager_ArrowKeyFlags ^= 1;
            }
        }

        if (GameManager_ArrowKeyFlags & 2) {
            if (input_is_down_arrow_pressed()) {
                position_change.y = 1;
            } else {
                GameManager_ArrowKeyFlags ^= 2;
            }
        }

        if (GameManager_ArrowKeyFlags & 4) {
            if (input_is_left_arrow_pressed()) {
                position_change.x = -1;
            } else {
                GameManager_ArrowKeyFlags ^= 4;
            }
        }

        if (GameManager_ArrowKeyFlags & 8) {
            if (input_is_right_arrow_pressed()) {
                position_change.x = 1;
            } else {
                GameManager_ArrowKeyFlags ^= 8;
            }
        }

        GameManager_GridOffset.x = position_change.x;
        GameManager_GridOffset.y = position_change.y;
    }

    if (GameManager_IsMainMenuEnabled) {
        int32_t wheel_delta_x;
        int32_t wheel_delta_y;

        mouse_get_wheel_delta(&wheel_delta_x, &wheel_delta_y);

        if (wheel_delta_y != 0 && EventsPanel_IsMouseOver(GameManager_MouseX, GameManager_MouseY) &&
            ResourceManager_GetSettings()->GetNumericValue("wheel_scrolls_lists", 1) != 0) {
            EventsPanel_Scroll(-3 * MouseWheel_DeltaToNotches(wheel_delta_y, mouse_get_wheel_sensitivity()));

        } else if (wheel_delta_y != 0) {
            GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, Gfx_ZoomLevel + wheel_delta_y, 0, false);
        }
    }

    {
        MouseEvent mouse_event;

        if (MouseEvent::PopFront(mouse_event)) {
            GameManager_MouseButtons = mouse_event.buttons;
            GameManager_MouseX = mouse_event.point.x;
            GameManager_MouseY = mouse_event.point.y;

        } else {
            GameManager_MouseButtons = 0;
            mouse_get_position(&GameManager_MouseX, &GameManager_MouseY);
        }
    }

    GameManager_UpdatePopupHint();

    for (window_index = WINDOW_POPUP_BUTTONS; window_index < WINDOW_COUNT; ++window_index) {
        window = WindowManager_GetWindow(window_index);

        if (GameManager_MouseX >= window->window.ulx && GameManager_MouseY >= window->window.uly &&
            GameManager_MouseX <= window->window.lrx && GameManager_MouseY <= window->window.lry &&
            (window_index != WINDOW_POPUP_BUTTONS || GameManager_IsOverPopupMenu())) {
            break;
        }
    }

    if (window_index == WINDOW_MESSAGE_BOX) {
        window_index = WINDOW_MAIN_MAP;
    }

    if (GameManager_GameState == GAME_STATE_7_SITE_SELECT && window_index != WINDOW_MAIN_MAP) {
        if (window_index < WINDOW_SCROLL_UP_WINDOW || window_index > WINDOW_SCROLL_UP_LEFT_WINDOW) {
            window_index = WINDOW_MAIN_WINDOW;
        }
    }

    /* the open checklist panel: its lines are buttons, the cursor is the hand and the map under them gets no click */
    const bool is_over_checklist = Checklist_IsMouseOverPanel(GameManager_MouseX, GameManager_MouseY) ||
                                   CycleFilter_IsMouseOverPanel(GameManager_MouseX, GameManager_MouseY) ||
                                   Behavior_IsMouseOverPanel(GameManager_MouseX, GameManager_MouseY) ||
                                   EventsPanel_IsMouseOver(GameManager_MouseX, GameManager_MouseY);

    if (is_over_checklist) {
        window_index = WINDOW_MAIN_WINDOW;
    }

    if (GameManager_ProcessMapDrag(window_index == WINDOW_MAIN_MAP)) {
        /* no edge scrolling, no clicks and no square under the mouse while the map is dragged */
        window_index = WINDOW_MAIN_WINDOW;
        GameManager_MouseButtons = 0;
        GameManager_GridOffset.x = 0;
        GameManager_GridOffset.y = 0;
    }

    window_cursor = is_over_checklist ? static_cast<uint8_t>(CURSOR_HAND) : Cursor_GetDefaultWindowCursor(window_index);

    /* item 234: Shift over the modes of the Behavior panel gives the mode to the units the player has */
    if (Behavior_IsMouseOverModes(GameManager_MouseX, GameManager_MouseY) &&
        (SDL_GetModState() & SDL_KMOD_SHIFT) != 0) {
        window_cursor = CURSOR_APPLY_ALL;
    }

    /* item 273: a click outside the open Behavior panel (and its button) closes it, as Esc does; the click does
     * nothing else on the map
     */
    if ((GameManager_MouseButtons & (MOUSE_PRESS_LEFT | MOUSE_PRESS_RIGHT)) && Behavior_IsPanelOpen() &&
        !Behavior_IsMouseOverPanel(GameManager_MouseX, GameManager_MouseY) &&
        !Behavior_IsMouseOverButton(GameManager_MouseX, GameManager_MouseY) &&
        !Behavior_IsJustOpened()) {
        Behavior_ClosePanel();

        if (window_index == WINDOW_MAIN_MAP) {
            GameManager_MouseButtons = 0;
        }
    }

    if (window_index == WINDOW_MAIN_MAP) {
        int32_t grid_x;
        int32_t grid_y;

        window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

        grid_x = ((((GameManager_MouseX - window->window.ulx) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                  GameManager_MapWindowDrawBounds.ulx) /
                 GFX_MAP_TILE_SIZE;

        grid_y = ((((GameManager_MouseY - window->window.uly) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                  GameManager_MapWindowDrawBounds.uly) /
                 GFX_MAP_TILE_SIZE;

        if (GameManager_GameState == GAME_STATE_7_SITE_SELECT && GameManager_GetSiteParity() != 0) {
            /* the half of the square the mouse is in decides which neighbor a site snaps to */
            const int32_t map_x =
                (((GameManager_MouseX - window->window.ulx) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                GameManager_MapWindowDrawBounds.ulx;
            const int32_t map_y =
                (((GameManager_MouseY - window->window.uly) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                GameManager_MapWindowDrawBounds.uly;
            const Point snapped = GameManager_SnapSite(grid_x, grid_y, (map_x % GFX_MAP_TILE_SIZE) >= 32,
                                                       (map_y % GFX_MAP_TILE_SIZE) >= 32);

            grid_x = snapped.x;
            grid_y = snapped.y;
        }

        window_cursor = GameManager_GetWindowCursor(grid_x, grid_y);

        GameManager_UpdateWhyNot(window_cursor, Point(grid_x, grid_y));

    } else {
        GameManager_DangerSquare = Point(-1, -1);
        GameManager_DangerStop = Point(-1, -1);
        GameManager_HideWhyNot();
    }

    Cursor_SetCursor(window_cursor);

    if (GameManager_MouseButtons & (MOUSE_PRESS_LEFT | MOUSE_PRESS_RIGHT)) {
        GameManager_ActiveWindow = window_index;

        if (window_index == WINDOW_MAIN_MAP) {
            window = WindowManager_GetWindow(WINDOW_MAIN_MAP);

            GameManager_MousePosition2.x = GameManager_MouseX;
            GameManager_MousePosition2.y = GameManager_MouseY;

            GameManager_ScaledMousePosition.x =
                (((GameManager_MouseX - window->window.ulx) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                GameManager_MapWindowDrawBounds.ulx;

            GameManager_ScaledMousePosition.y =
                (((GameManager_MouseY - window->window.uly) * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR) +
                GameManager_MapWindowDrawBounds.uly;

            GameManager_MultiSelectBounds.ulx = GameManager_ScaledMousePosition.x;
            GameManager_MultiSelectBounds.lrx = GameManager_ScaledMousePosition.x;
            GameManager_MultiSelectBounds.uly = GameManager_ScaledMousePosition.y;
            GameManager_MultiSelectBounds.lry = GameManager_ScaledMousePosition.y;

            GameManager_RenderState = 1;
        }
    }

    if (!GameManager_MouseButtons && (mouse_get_buttons() & MOUSE_LONG_PRESS_LEFT)) {
        GameManager_MouseButtons |= MOUSE_PRESS_LEFT;
    }

    if (GameManager_MouseButtons && GameManager_ActiveWindow != window_index) {
        if (GameManager_ActiveWindow == WINDOW_MINIMAP) {
            window_index = WINDOW_MINIMAP;

        } else if ((GameManager_ActiveWindow < WINDOW_SCROLL_UP_WINDOW ||
                    GameManager_ActiveWindow > WINDOW_SCROLL_UP_LEFT_WINDOW || window_index < WINDOW_SCROLL_UP_WINDOW ||
                    window_index > WINDOW_SCROLL_UP_LEFT_WINDOW) &&
                   (GameManager_RenderState == 0 ||
                    (GameManager_MouseButtons & (MOUSE_PRESS_LEFT | MOUSE_PRESS_RIGHT)))) {
            GameManager_MouseButtons = 0;
        }
    }

    if (GameManager_MouseButtons & (MOUSE_RELEASE_LEFT | MOUSE_RELEASE_RIGHT)) {
        GameManager_ActiveWindow = WINDOW_MAIN_WINDOW;

        if (GameManager_RenderState) {
            if (GameManager_RenderState == 2) {
                Access_MultiSelect(&*GameManager_SelectedUnit, &GameManager_MultiSelectBounds);
                GameManager_UpdateDrawBounds();
            }

            GameManager_RenderState = 0;
            GameManager_RenderEnable = false;
        }
    }

    switch (window_index) {
        case WINDOW_SCROLL_UP_WINDOW: {
            GameManager_SetGridOffset(0, -1);
        } break;

        case WINDOW_SCROLL_UP_RIGHT_WINDOW:
        case WINDOW_SCROLL_RIGHT_UP_WINDOW: {
            GameManager_SetGridOffset(1, -1);
        } break;

        case WINDOW_SCROLL_RIGHT_WINDOW: {
            GameManager_SetGridOffset(1, 0);
        } break;

        case WINDOW_SCROLL_RIGHT_DOWN_WINDOW:
        case WINDOW_SCROLL_DOWN_RIGHT_WINDOW: {
            GameManager_SetGridOffset(1, 1);
        } break;

        case WINDOW_SCROLL_DOWN_WINDOW: {
            GameManager_SetGridOffset(0, 1);
        } break;

        case WINDOW_SCROLL_DOWN_LEFT_WINDOW:
        case WINDOW_SCROLL_LEFT_DOWN_WINDOW: {
            GameManager_SetGridOffset(-1, 1);
        } break;

        case WINDOW_SCROLL_LEFT_WINDOW: {
            GameManager_SetGridOffset(-1, 0);
        } break;

        case WINDOW_SCROLL_LEFT_UP_WINDOW:
        case WINDOW_SCROLL_UP_LEFT_WINDOW: {
            GameManager_SetGridOffset(-1, -1);
        } break;
    }

    if (window_index == WINDOW_MAIN_MAP) {
        if (GameManager_MousePosition.x != GameManager_LastMousePosition.x ||
            GameManager_MousePosition.y != GameManager_LastMousePosition.y) {
            if (GameManager_MousePosition.x < ResourceManager_MapSize.x &&
                GameManager_MousePosition.y < ResourceManager_MapSize.y) {
                GameManager_DrawMouseCoordinates(GameManager_MousePosition.x + 1, GameManager_MousePosition.y + 1);
                GameManager_IsActiveMapPositionDisplay = true;

            } else {
                GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_COORDINATES, " ", 0xA2, 21);
                GameManager_IsActiveMapPositionDisplay = false;
            }

            /* picking a landing site: the box with the square of the mining station is drawn anew */
            if (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
                Rect bounds;

                GameManager_GetSiteLabelBounds(nullptr, &bounds);
                GameManager_AddDrawBounds(&bounds);
            }

            if (QuickBuild_MenuActive) {
                UnitsManager_MoveUnit(&*QuickBuild_PreviewUnit, GameManager_MousePosition.x,
                                      GameManager_MousePosition.y);
                QuickBuild_UpdateAmphibiousUnitImageBase(&*QuickBuild_PreviewUnit, GameManager_MousePosition);
            }

            GameManager_LastMousePosition.x = GameManager_MousePosition.x;
            GameManager_LastMousePosition.y = GameManager_MousePosition.y;
        }

    } else if (window_index == WINDOW_MINIMAP) {
        Point minimap_position = GameManager_GetMinimapPosition();

        if (minimap_position.x != -1 && minimap_position.y != -1) {
            if (minimap_position.x != GameManager_LastMinimapPosition.x ||
                minimap_position.y != GameManager_LastMinimapPosition.y) {
                if (minimap_position.x < ResourceManager_MapSize.x && minimap_position.y < ResourceManager_MapSize.y) {
                    GameManager_DrawMouseCoordinates(minimap_position.x + 1, minimap_position.y + 1);
                    GameManager_IsActiveMapPositionDisplay = true;

                } else {
                    GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_COORDINATES, " ", 0xA2, 21);
                    GameManager_IsActiveMapPositionDisplay = false;
                }

                GameManager_LastMinimapPosition.x = minimap_position.x;
                GameManager_LastMinimapPosition.y = minimap_position.y;
            }

        } else {
            if (GameManager_IsActiveMapPositionDisplay) {
                GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_COORDINATES, " ", 0xA2, 21);
                GameManager_IsActiveMapPositionDisplay = false;
            }
        }

    } else {
        if (GameManager_IsActiveMapPositionDisplay) {
            GameManager_DrawDisplayPanel(MENU_DISPLAY_CONTROL_COORDINATES, " ", 0xA2, 21);
            GameManager_IsActiveMapPositionDisplay = false;

            GameManager_LastMousePosition.x = -1;
            GameManager_LastMousePosition.y = -1;
        }
    }

    if (GameManager_MouseButtons) {
        window = WindowManager_GetWindow(window_index);

        switch (window_index) {
            case WINDOW_POPUP_BUTTONS: {
            } break;

            case WINDOW_MESSAGE_BOX: {
                if (GameManager_MouseButtons & MOUSE_RELEASE_LEFT) {
                    MessageManager_ClearMessageBox();
                }
            } break;

            case WINDOW_CORNER_FLIC: {
                if (GameManager_MouseButtons & MOUSE_RELEASE_LEFT) {
                    if (window->window.uly + 14 <= GameManager_MouseY) {
                        GameManager_PlayFlic = !GameManager_PlayFlic;
                    }
                }
            } break;

            case WINDOW_ZOOM_PLUS_BUTTON: {
                if (GameManager_MouseButtons & MOUSE_RELEASE_LEFT) {
                    GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, Gfx_ZoomLevel + 10, 0, false);
                }
            } break;

            case WINDOW_ZOOM_SLIDER_BUTTON: {
                if (GameManager_MouseButtons & MOUSE_PRESS_LEFT) {
                    int32_t slider_offset;

                    window = WindowManager_GetWindow(WINDOW_ZOOM_SLIDER_BUTTON);

                    GameManager_MouseX -= window->window.ulx + 14;

                    slider_offset = window->window.lrx - window->window.ulx - 30;

                    if (GameManager_MouseX < 0) {
                        GameManager_MouseX = 0;
                    }

                    if (slider_offset < GameManager_MouseX) {
                        GameManager_MouseX = slider_offset;
                    }

                    slider_offset = 64 - ((GameManager_MouseX * 60) / slider_offset);

                    GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, slider_offset, 0, 0);
                }
            } break;

            case WINDOW_ZOOM_MINUS_BUTTON: {
                if (GameManager_MouseButtons & MOUSE_RELEASE_LEFT) {
                    GameManager_UpdateMainMapView(MAP_VIEW_ZOOM, Gfx_ZoomLevel - 10, 0, false);
                }
            } break;

            case WINDOW_MINIMAP: {
                Point minimap_position = GameManager_GetMinimapPosition();

                if (minimap_position.x != -1 && minimap_position.y != -1) {
                    if (GameManager_MouseButtons & (MOUSE_PRESS_LEFT | MOUSE_RELEASE_LEFT)) {
                        GameManager_UpdateMainMapView(MAP_VIEW_CENTER, minimap_position.x, minimap_position.y);

                    } else if (GameManager_MouseButtons & MOUSE_RELEASE_RIGHT) {
                        uint8_t cursor;

                        cursor = GameManager_GetWindowCursor(minimap_position.x, minimap_position.y);

                        if (cursor == CURSOR_UNIT_GO || cursor == CURSOR_WAY) {
                            if (GameManager_SelectedUnit->GetOrderState() != ORDER_STATE_UNIT_READY) {
                                if (cursor == CURSOR_WAY && Waypoints_IsOn() &&
                                    GameManager_SelectedUnit->GetOrder() == ORDER_MOVE) {
                                    /* item 240: a second click on a waypoint takes it out of the series */
                                    ResourceManager_GetSoundManager().PlaySfx(
                                        Waypoints_Toggle(&*GameManager_SelectedUnit,
                                                         Point(minimap_position.x, minimap_position.y))
                                            ? KCARG0
                                            : NCANC0);
                                    GameManager_UpdateDrawBounds();
                                } else {
                                    Waypoints_Clear(&*GameManager_SelectedUnit);
                                    GameManager_SetUnitOrder(
                                        ORDER_MOVE, cursor == CURSOR_UNIT_GO ? ORDER_STATE_INIT : ORDER_STATE_MOVE_INIT,
                                        &*GameManager_SelectedUnit, minimap_position.x, minimap_position.y);
                                }
                            }
                        }
                    }
                }

            } break;

            case WINDOW_MAIN_MAP: {
                if (!(GameManager_MouseButtons & (MOUSE_PRESS_LEFT | MOUSE_PRESS_RIGHT))) {
                    if (GameManager_MousePosition.x < ResourceManager_MapSize.x &&
                        GameManager_MousePosition.y < ResourceManager_MapSize.y) {
                        // Don't play sound yet if QuickBuild is active - sound will be played based on success/failure
                        if (!QuickBuild_MenuActive) {
                            ResourceManager_GetSoundManager().PlaySfx(KCARG0);
                        }

                        if (MessageManager_MessageBox_IsActive) {
                            MessageManager_ClearMessageBox();
                        }

                        if (GameManager_GameState == GAME_STATE_7_SITE_SELECT) {
                            UnitsManager_TeamMissionSupplies[GameManager_ActiveTurnTeam].starting_position =
                                GameManager_MousePosition;
                            UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].camera_position =
                                GameManager_MousePosition;
                            UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].zoom_level = 64;

                            if (Cursor_GetCursor() == CURSOR_UNIT_GO) {
                                GameManager_GameState = GAME_STATE_13_SITE_SELECTED;
                                ResourceManager_GetSoundManager().PlaySfx(NDONE0);

                            } else {
                                ResourceManager_GetSoundManager().PlaySfx(NCANC0);
                            }

                        } else {
                            UnitInfo* unit =
                                Access_GetCellTeamUnit(GameManager_SelectedUnit.Get(), GameManager_MousePosition.x,
                                                       GameManager_MousePosition.y, GameManager_PlayerTeam);

                            if (QuickBuild_MenuActive) {
                                QuickBuild_ProcessClick(unit, GameManager_MousePosition, GameManager_MouseButtons,
                                                        GameManager_PlayerTeam);

                            } else {
                                UnitInfo* unit2 =
                                    Access_GetEnemyUnit(GameManager_PlayerTeam, GameManager_MousePosition.x,
                                                        GameManager_MousePosition.y, SELECTABLE);

                                if (GameManager_MouseButtons & MOUSE_RELEASE_RIGHT) {
                                    /* item 242: a right click while picking chained lines ends the set with the lines
                                     * marked so far and starts the builder
                                     */
                                    if (GameManager_SelectedUnit != nullptr &&
                                        GameManager_SelectedUnit->GetOrderState() == ORDER_STATE_SELECT_SITE &&
                                        GameManager_TempTape != nullptr &&
                                        (!GameManager_PathChainEnds.empty() || !GameManager_SeriesChainSites.empty())) {
                                        GameManager_PathBuild(&*GameManager_SelectedUnit, true);

                                    } else if (SeriesCont_IsPicking(GameManager_SelectedUnit.Get())) {
                                        /* item 241: the lines picked so far follow the builder's series */
                                        SeriesCont_Finish(&*GameManager_SelectedUnit);

                                    } else {
                                        if (GameManager_SelectedUnit != nullptr) {
                                            Follow_CancelPick(&*GameManager_SelectedUnit, true);
                                            FactoryRally_CancelPick(&*GameManager_SelectedUnit, true);
                                        }

                                        GameManager_ManagePlayerAction();

                                        if (GameManager_SelectedUnit != nullptr &&
                                            (GameManager_SelectedUnit == unit || GameManager_SelectedUnit == unit2)) {
                                            UnitStats_Menu(&*GameManager_SelectedUnit);

                                        } else if (unit && (!(unit->flags & GROUND_COVER) || !unit2)) {
                                            GameManager_UnitSelect(unit);

                                        } else if (unit2) {
                                            if (GameManager_DisplayButtonLock) {
                                                if (GameManager_LockedUnits.Remove(*unit2)) {
                                                    GameManager_UpdateDrawBounds();
                                                }

                                                GameManager_LockedUnits.PushBack(*unit2);
                                            }

                                            GameManager_UnitSelectOther(&*GameManager_SelectedUnit, unit2,
                                                                        GameManager_MousePosition.x,
                                                                        GameManager_MousePosition.y);

                                        } else if (GameManager_SelectedUnit != nullptr) {
                                            GameManager_SelectedUnit->targeting_mode = 0;
                                            GameManager_SelectedUnit->enter_mode = 0;
                                            GameManager_SelectedUnit->area_mode = false;
                                            GameManager_SelectedUnit->cursor = CURSOR_HIDDEN;

                                            GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);
                                        }
                                    }

                                } else if (FactoryRally_IsPicking(GameManager_SelectedUnit.Get())) {
                                    /* item 118: the click sets the rally point of the selected factory */
                                    FactoryRally_PickClick(&*GameManager_SelectedUnit, GameManager_MousePosition.x,
                                                           GameManager_MousePosition.y);

                                } else if (SeriesCont_IsPicking(GameManager_SelectedUnit.Get())) {
                                    /* item 241: the click picks the end of the next line of the builder's series */
                                    SeriesCont_PickClick(&*GameManager_SelectedUnit, GameManager_MousePosition.x,
                                                         GameManager_MousePosition.y,
                                                         (SDL_GetModState() & SDL_KMOD_SHIFT) != 0);

                                } else if (GameManager_SelectedUnit != nullptr &&
                                           GameManager_SelectedUnit->follow_pick) {
                                    /* item 42: the click picks the unit to follow, or cancels */
                                    Follow_PickClick(&*GameManager_SelectedUnit, GameManager_MousePosition.x,
                                                     GameManager_MousePosition.y);

                                } else if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->area_mode) {
                                    /* item 54: the clicks are corners of the work area being picked */
                                    AutoUnits_AreaClick(&*GameManager_SelectedUnit, GameManager_MousePosition.x,
                                                        GameManager_MousePosition.y);

                                } else {
                                    switch (Cursor_GetCursor()) {
                                        case CURSOR_REPAIR: {
                                            if (GameManager_UpdateSelection(
                                                    &*GameManager_SelectedUnit, GameManager_Unit,
                                                    GameManager_MousePosition.x, GameManager_MousePosition.y)) {
                                                GameManager_RepairUnit(&*GameManager_SelectedUnit, GameManager_Unit);
                                            }
                                        } break;

                                        case CURSOR_TRANSFER: {
                                            if (GameManager_UpdateSelection(
                                                    &*GameManager_SelectedUnit, GameManager_Unit,
                                                    GameManager_MousePosition.x, GameManager_MousePosition.y)) {
                                                GameManager_TransferCargo(&*GameManager_SelectedUnit, GameManager_Unit);
                                            }
                                        } break;

                                        case CURSOR_FUEL: {
                                        } break;

                                        case CURSOR_RELOAD: {
                                            if (GameManager_UpdateSelection(
                                                    &*GameManager_SelectedUnit, GameManager_Unit,
                                                    GameManager_MousePosition.x, GameManager_MousePosition.y)) {
                                                GameManager_ReloadUnit(&*GameManager_SelectedUnit, GameManager_Unit);
                                            }
                                        } break;

                                        case CURSOR_LOAD: {
                                            if (GameManager_UpdateSelection(
                                                    &*GameManager_SelectedUnit, GameManager_Unit,
                                                    GameManager_MousePosition.x, GameManager_MousePosition.y)) {
                                                if (GameManager_SelectedUnit->storage <
                                                    GameManager_SelectedUnit->GetBaseValues()->GetAttribute(
                                                        ATTRIB_STORAGE)) {
                                                    if (GameManager_SelectedUnit->GetUnitType() == AIRTRANS) {
                                                        /* a builder in a large building may be on another of its
                                                         * squares than the one clicked
                                                         */
                                                        const bool is_builder =
                                                            BuilderPickup_IsWaiting(GameManager_Unit);

                                                        GameManager_SetUnitOrder(
                                                            ORDER_MOVE, ORDER_STATE_INIT, &*GameManager_SelectedUnit,
                                                            is_builder ? GameManager_Unit->grid_x
                                                                       : GameManager_MousePosition.x,
                                                            is_builder ? GameManager_Unit->grid_y
                                                                       : GameManager_MousePosition.y,
                                                            {.parent = GameManager_Unit});

                                                    } else if (BuilderPickup_IsWaiting(GameManager_Unit)) {
                                                        /* the builder leaves its building onto the sea transport */
                                                        UnitsManager_SetNewOrder(
                                                            GameManager_Unit, ORDER_REQUEST_COMMAND, ORDER_ACTIVATE,
                                                            ORDER_STATE_IN_TRANSITION,
                                                            {.move_to = Point(GameManager_SelectedUnit->grid_x,
                                                                              GameManager_SelectedUnit->grid_y)});

                                                    } else if (GameManager_SelectedUnit->grid_x ==
                                                                   GameManager_Unit->grid_x &&
                                                               GameManager_SelectedUnit->grid_y ==
                                                                   GameManager_Unit->grid_y &&
                                                               GameManager_Unit->GetOrderState() ==
                                                                   ORDER_STATE_EXECUTING_ORDER) {
                                                        UnitsManager_SetNewOrder(
                                                            GameManager_Unit, ORDER_REQUEST_COMMAND, ORDER_LAND,
                                                            ORDER_STATE_INIT, {.parent = &*GameManager_SelectedUnit});

                                                    } else {
                                                        GameManager_SetUnitOrder(ORDER_MOVE_TO_UNIT, ORDER_STATE_INIT,
                                                                                 GameManager_Unit,
                                                                                 GameManager_SelectedUnit->grid_x,
                                                                                 GameManager_SelectedUnit->grid_y);
                                                    }
                                                }
                                            }
                                        } break;

                                        case CURSOR_FRIEND: {
                                            if (GameManager_UpdateSelection(&*GameManager_SelectedUnit, unit,
                                                                            GameManager_MousePosition.x,
                                                                            GameManager_MousePosition.y)) {
                                                GameManager_ClickUnit(&*GameManager_SelectedUnit, unit,
                                                                      GameManager_MousePosition.x,
                                                                      GameManager_MousePosition.y);
                                            }
                                        } break;

                                        case CURSOR_ENEMY: {
                                            GameManager_SetUnitOrder(ORDER_MOVE_TO_ATTACK, ORDER_STATE_EXECUTING_ORDER,
                                                                     &*GameManager_SelectedUnit,
                                                                     GameManager_MousePosition.x,
                                                                     GameManager_MousePosition.y);
                                        } break;

                                        case CURSOR_FAR_TARGET: {
                                            GameManager_SetUnitOrder(
                                                ORDER_MOVE_TO_ATTACK, ORDER_STATE_INIT, &*GameManager_SelectedUnit,
                                                GameManager_MousePosition.x, GameManager_MousePosition.y);
                                        } break;

                                        case CURSOR_UNIT_GO:
                                        case CURSOR_WAY: {
                                            if (GameManager_SelectedUnit != nullptr) {
                                                if (GameManager_SelectedUnit->enter_mode) {
                                                    GameManager_SetUnitOrder(ORDER_MOVE_TO_UNIT, ORDER_STATE_INIT,
                                                                             &*GameManager_SelectedUnit, unit->grid_x,
                                                                             unit->grid_y);
                                                    GameManager_SelectedUnit->enter_mode = false;

                                                } else if (GameManager_SelectedUnit->GetOrderState() ==
                                                           ORDER_STATE_UNIT_READY) {
                                                    GameManager_DeinitPopupButtons(false);
                                                    GameManager_UpdateDrawBounds();

                                                    UnitsManager_SetNewOrder(&*GameManager_SelectedUnit,
                                                                             ORDER_REQUEST_COMMAND, ORDER_ACTIVATE,
                                                                             ORDER_STATE_IN_TRANSITION,
                                                                             {.move_to = GameManager_MousePosition});

                                                } else if (Cursor_GetCursor() == CURSOR_WAY && Waypoints_IsOn() &&
                                                           GameManager_SelectedUnit->GetOrder() == ORDER_MOVE) {
                                                    /* item 176: append sequential waypoint onto active/queued move;
                                                     * item 240: a second click on a waypoint takes it out again
                                                     */
                                                    ResourceManager_GetSoundManager().PlaySfx(
                                                        Waypoints_Toggle(&*GameManager_SelectedUnit,
                                                                         Point(GameManager_MousePosition.x,
                                                                               GameManager_MousePosition.y))
                                                            ? KCARG0
                                                            : NCANC0);
                                                    GameManager_UpdateDrawBounds();

                                                } else {
                                                    Waypoints_Clear(&*GameManager_SelectedUnit);
                                                    GameManager_SetUnitOrder(
                                                        ORDER_MOVE,
                                                        Cursor_GetCursor() == CURSOR_UNIT_GO ? ORDER_STATE_INIT
                                                                                             : ORDER_STATE_MOVE_INIT,
                                                        &*GameManager_SelectedUnit, GameManager_MousePosition.x,
                                                        GameManager_MousePosition.y);
                                                }
                                            }
                                        } break;

                                        case CURSOR_UNIT_NO_GO: {
                                            if (GameManager_SelectedUnit != nullptr &&
                                                GameManager_PopLastChainSegment(&*GameManager_SelectedUnit,
                                                                                GameManager_MousePosition.x,
                                                                                GameManager_MousePosition.y)) {
                                                break;
                                            }

                                            /* item 188: a click next to the builder while it picks the squares of
                                             * a Square or a series is a miss, not the end of the picking
                                             */
                                            if (GameManager_SelectedUnit != nullptr &&
                                                GameManager_SelectedUnit->GetOrderState() == ORDER_STATE_SELECT_SITE &&
                                                (GameManager_IsSquareBuild(&*GameManager_SelectedUnit) ||
                                                 GameManager_IsSeriesBuild(&*GameManager_SelectedUnit)) &&
                                                std::abs(GameManager_MousePosition.x -
                                                         GameManager_SelectedUnit->grid_x) <= 1 &&
                                                std::abs(GameManager_MousePosition.y -
                                                         GameManager_SelectedUnit->grid_y) <= 1) {
                                                ResourceManager_GetSoundManager().PlaySfx(NCANC0);

                                                break;
                                            }

                                            GameManager_ManagePlayerAction();

                                            if (GameManager_SelectedUnit != nullptr) {
                                                GameManager_SelectedUnit->enter_mode = false;
                                                GameManager_SelectedUnit->targeting_mode = false;
                                            }

                                            UnitInfo* cell_unit = Access_GetCellSelection(
                                                GameManager_SelectedUnit.Get(), GameManager_MousePosition.x,
                                                GameManager_MousePosition.y, GameManager_PlayerTeam);

                                            if (cell_unit && cell_unit->team == GameManager_PlayerTeam) {
                                                GameManager_UnitSelect(cell_unit);

                                            } else if (unit2 && GameManager_DisplayButtonLock) {
                                                if (GameManager_LockedUnits.Remove(*unit2)) {
                                                    GameManager_UpdateDrawBounds();

                                                } else {
                                                    GameManager_LockedUnits.PushBack(*unit2);
                                                }

                                            } else if (cell_unit && GameManager_SelectedUnit != cell_unit) {
                                                GameManager_UnitSelect(cell_unit);
                                            }
                                        } break;

                                        case CURSOR_GROUP: {
                                        } break;

                                        case CURSOR_ACTIVATE: {
                                            if (GameManager_IsActivationAdmitted(&*GameManager_SelectedUnit)) {
                                                UnitInfo* parent = GameManager_SelectedUnit->GetParent();

                                                UnitsManager_SetNewOrder(parent, ORDER_REQUEST_COMMAND, ORDER_ACTIVATE,
                                                                         ORDER_STATE_EXECUTING_ORDER,
                                                                         {.parent = &*GameManager_SelectedUnit,
                                                                          .move_to = GameManager_MousePosition});
                                            }
                                        } break;

                                        case CURSOR_MAP2: {
                                            GameManager_PathBuild(&*GameManager_SelectedUnit);
                                        } break;

                                        case CURSOR_STEAL: {
                                            GameManager_StealUnit(&*GameManager_SelectedUnit, unit2);
                                        } break;

                                        case CURSOR_DISABLE: {
                                            GameManager_DisableUnit(&*GameManager_SelectedUnit, unit2);
                                        } break;
                                    }
                                }
                            }
                        }
                    }
                }
            } break;

            default: {
                GameManager_DeinitPopupButtons(false);
            } break;
        }
    }
}

void GameManager_MenuDeleteFlic() {
    if (GameManager_Flic.flc) {
        flicsmgr_delete(GameManager_Flic.flc);
        SDL_free(GameManager_Flic.flc);
        GameManager_Flic.flc = nullptr;
    }

    delete[] GameManager_Flic.sw.buffer;

    GameManager_Flic.sw.id = -1;
    GameManager_Flic.sw.buffer = nullptr;

    GameManager_Flic.dw.id = -1;
    GameManager_Flic.dw.buffer = nullptr;
}

void GameManager_MenuCreateFlic(ResourceID unit_type, int32_t ulx, int32_t uly) {
    /* the turn overview owns the corner while it is on (item 57), no animation */
    if (GameManager_IsTurnOverviewActive()) {
        GameManager_MenuDeleteFlic();

        return;
    }

    WindowInfo* main_window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    WindowInfo* flic_window = WindowManager_GetWindow(WINDOW_CORNER_FLIC);
    const Unit& base_unit = ResourceManager_GetUnit(unit_type);

    GameManager_MenuDeleteFlic();

    GameManager_Flic.sw.id = -1;
    GameManager_Flic.sw.width = FLICSMGR_FLIC_SIZE;
    GameManager_Flic.sw.buffer = new (std::nothrow) uint8_t[FLICSMGR_FLIC_SIZE * FLICSMGR_FLIC_SIZE];
    GameManager_Flic.sw.window.ulx = 0;
    GameManager_Flic.sw.window.uly = 0;
    GameManager_Flic.sw.window.lrx = FLICSMGR_FLIC_SIZE - 1;
    GameManager_Flic.sw.window.lry = FLICSMGR_FLIC_SIZE - 1;

    GameManager_Flic.dw.id = main_window->id;
    GameManager_Flic.dw.width = main_window->width;
    GameManager_Flic.dw.buffer = main_window->buffer;
    GameManager_Flic.dw.window = flic_window->window;

    GameManager_Flic.flc =
        flicsmgr_construct(base_unit.GetFlicsAnimation(), &GameManager_Flic.sw, GameManager_Flic.sw.width, 0, 0, 2, 0);

    const int32_t font_id = Text_GetFont();
    Text_SetFont(GNW_TEXT_FONT_2);

    GameManager_Flic.text_height = Text_GetHeight() * (unit_type == COMMANDO ? 3 : 2) + 1;
    GameManager_Flic.base_text_height = GameManager_Flic.text_height;

    Text_SetFont(font_id);

    GameManager_DrawFlic(&GameManager_Flic.dw.window);
}

void GameManager_DrawFlic(Rect* bounds) {
    const int32_t local_width = GameManager_Flic.dw.window.lrx - GameManager_Flic.dw.window.ulx + 1;
    const int32_t local_height = GameManager_Flic.dw.window.lry - GameManager_Flic.dw.window.uly + 1;
    const int32_t local_offset_y = bounds->uly - GameManager_Flic.dw.window.uly;
    uint8_t* const local_buffer = new (std::nothrow) uint8_t[local_width * local_height];

    cscale(GameManager_Flic.sw.buffer, FLICSMGR_FLIC_SIZE, FLICSMGR_FLIC_SIZE, FLICSMGR_FLIC_SIZE, local_buffer,
           local_width, local_height, local_width);

    buf_to_buf(&local_buffer[local_width * local_offset_y], local_width, local_height - local_offset_y, local_width,
               &GameManager_Flic.dw.buffer[GameManager_Flic.dw.width * bounds->uly + bounds->ulx],
               GameManager_Flic.dw.width);

    delete[] local_buffer;

    win_draw_rect(GameManager_Flic.dw.id, bounds);
}

void GameManager_AdvanceFlic() {
    if (GameManager_Flic.flc && GameManager_PlayFlic && ResourceManager_GetSettings()->GetNumericValue("effects")) {
        uint64_t time_stamp = timer_get();

        if ((time_stamp - GameManager_FlicFrameTimeStamp) >= TIMER_FPS_TO_MS(15)) {
            GameManager_FlicFrameTimeStamp = time_stamp;

            // the original design assumes that animated FLICs do not redraw the top text rows
            GameManager_PlayFlic = flicsmgr_advance_animation(GameManager_Flic.flc);

            Rect bounds = GameManager_Flic.dw.window;
            bounds.uly += GameManager_Flic.text_height;

            GameManager_DrawFlic(&bounds);
        }
    }
}

static bool GameManager_IsRangeOnGridLines() {
    return ResourceManager_GetSettings()->GetNumericValue("range_grid_lines", 0) != 0;
}

/* the outline of the squares in range of the square \p cell along the grid lines, see rangeoutline.hpp */
static void GameManager_DrawRangeOutline(WindowInfo* window, Point cell, int32_t range, int32_t color, bool is_wider) {
    /* like the scan circle the scan outline is one pixel wider, so that it stays visible next to that of the weapon */
    const int32_t margin = is_wider ? 1 : 0;
    const auto get_pixel = [margin](int32_t cell_position, int32_t corner, int32_t window_offset) {
        return ((cell_position + corner) * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor -
               window_offset + (corner > 0 ? margin : -margin);
    };

    if (range <= 0) {
        return;
    }

    for (const RangeOutlineLine& line : RangeOutline_GetLines(range)) {
        const int32_t ulx = std::max(get_pixel(cell.x, line.start.x, Gfx_MapWindowUlx), 0);
        const int32_t uly = std::max(get_pixel(cell.y, line.start.y, Gfx_MapWindowUly), 0);
        const int32_t lrx = std::min(get_pixel(cell.x, line.end.x, Gfx_MapWindowUlx), WindowManager_MapWidth - 1);
        const int32_t lry = std::min(get_pixel(cell.y, line.end.y, Gfx_MapWindowUly), WindowManager_MapHeight - 1);

        for (int32_t y = uly; y <= lry; ++y) {
            for (int32_t x = ulx; x <= lrx; ++x) {
                window->buffer[y * WindowManager_WindowWidth + x] = color;
            }
        }
    }

    /* two pixels of the window more on each side */
    const int32_t border = (2 * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR + 1;
    Rect bounds;

    bounds.ulx = (cell.x - range) * GFX_MAP_TILE_SIZE - border;
    bounds.uly = (cell.y - range) * GFX_MAP_TILE_SIZE - border;
    bounds.lrx = (cell.x + range + 1) * GFX_MAP_TILE_SIZE + border;
    bounds.lry = (cell.y + range + 1) * GFX_MAP_TILE_SIZE + border;

    GameManager_AddDrawBounds(&bounds);
}

void GameManager_DrawCircle(UnitInfo* unit, WindowInfo* window, int32_t radius, int32_t color, bool is_scan) {
    if (!unit->IsDisabled()) {
        int32_t unit_size;

        if (unit->flags & BUILDING) {
            unit_size = GFX_MAP_TILE_SIZE;

        } else {
            unit_size = GFX_MAP_TILE_SIZE / 2;
        }

        if (GameManager_IsRangeOnGridLines()) {
            GameManager_DrawRangeOutline(window, Point(unit->grid_x, unit->grid_y), radius, color, is_scan);

            return;
        }

        GameManager_DrawRing(window, (unit->grid_x * GFX_MAP_TILE_SIZE) + unit_size,
                             (unit->grid_y * GFX_MAP_TILE_SIZE) + unit_size, radius, color, is_scan);
    }
}

/* a ring with a radius in cells around a point of the map in pixels */
void GameManager_DrawRing(WindowInfo* window, int32_t center_x, int32_t center_y, int32_t radius, int32_t color,
                          bool is_wider) {
    if (radius > 0) {
        Rect bounds;
        int32_t scaled_radius;

        radius *= GFX_MAP_TILE_SIZE;
        scaled_radius = (radius * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

        /* the scan circle is one pixel wider, so that it stays visible where it has the radius of the range circle */
        if (is_wider) {
            ++scaled_radius;
        }

        Gfx_RenderCircle(window->buffer, WindowManager_WindowWidth, WindowManager_MapWidth, WindowManager_MapHeight,
                         (center_x * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUlx,
                         (center_y * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor - Gfx_MapWindowUly, scaled_radius,
                         color);

        radius = (scaled_radius * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;

        bounds.ulx = center_x - radius - 1;
        bounds.uly = center_y - radius - 1;
        bounds.lrx = center_x + radius + 1;
        bounds.lry = center_y + radius + 1;

        GameManager_AddDrawBounds(&bounds);
    }
}

/* the map pixels that the circles of the unit cover, false when it has none */
static bool GameManager_GetRangeIndicatorBounds(UnitInfo* unit, Rect* bounds) {
    if (GameManager_DisplayButtonRange || GameManager_DisplayButtonScan) {
        SmartPointer<UnitValues> unit_values(unit->GetBaseValues());
        int32_t max_radius = 0;
        int32_t unit_size;

        if (GameManager_DisplayButtonRange) {
            max_radius = std::max(max_radius, unit_values->GetAttribute(ATTRIB_RANGE));
        }

        if (GameManager_DisplayButtonScan) {
            max_radius = std::max(max_radius, unit_values->GetAttribute(ATTRIB_SCAN));
        }

        if (max_radius > 0) {
            /* the outline along the grid lines reaches up to one square farther than the circle */
            int32_t radius = (max_radius + (GameManager_IsRangeOnGridLines() ? 1 : 0)) * GFX_MAP_TILE_SIZE;
            int32_t scaled_radius = (radius * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor;

            ++scaled_radius;

            if (unit->flags & BUILDING) {
                unit_size = GFX_MAP_TILE_SIZE;

            } else {
                unit_size = GFX_MAP_TILE_SIZE / 2;
            }

            bounds->ulx = (unit->grid_x * GFX_MAP_TILE_SIZE) + unit_size;
            bounds->uly = (unit->grid_y * GFX_MAP_TILE_SIZE) + unit_size;

            radius = (scaled_radius * Gfx_MapScalingFactor) / GFX_SCALE_DENOMINATOR;

            bounds->lrx = bounds->ulx + radius + 1;
            bounds->lry = bounds->uly + radius + 1;
            bounds->ulx -= radius + 1;
            bounds->uly -= radius + 1;

            return true;
        }
    }

    return false;
}

void GameManager_MarkRangeIndicatorsDirty(UnitInfo* unit) {
    Rect bounds;

    if (unit != nullptr && GameManager_GetRangeIndicatorBounds(unit, &bounds)) {
        GameManager_AddDrawBounds(&bounds);
    }
}

void GameManager_MenuUnitSelect(UnitInfo* unit) {
    if (unit && (unit->flags & STATIONARY) && unit->GetOrder() == ORDER_IDLE &&
        unit->GetOrderState() == ORDER_STATE_BUILDING_READY) {
        if (UnitInfo* const builder = unit->GetParent();
            builder && builder->team == unit->team && builder->GetOrder() == ORDER_BUILD &&
            builder->GetOrderState() == ORDER_STATE_UNIT_READY) {
            unit = builder;
        }
    }

    if (GameManager_DisplayControlsInitialized) {
        if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit != unit) {
            /* the keys of an open popup menu act on the selected unit */
            GameManager_DeinitPopupButtons(false);
            GameManager_MarkRangeIndicatorsDirty(&*GameManager_SelectedUnit);
            GameManager_SelectedUnit->RefreshScreen();
            ResourceManager_GetSoundManager().PlaySfx(&*GameManager_SelectedUnit, Unit::SFX_TYPE_INVALID);
        }

        Gamemanager_FlicButton->Enable(unit && unit->team == GameManager_PlayerTeam);

        if (GameManager_TextEditUnitName) {
            delete GameManager_TextEditUnitName;
            GameManager_TextEditUnitName = nullptr;
        }

        if (unit) {
            WindowInfo* window;
            Unit::SfxType sound;
            char text[100];

            unit->targeting_mode = 0;
            unit->enter_mode = 0;
            unit->cursor = 0;

            const bool is_surveyor_selected = Access_IsSurveyorOverlayActive(unit);

            if (is_surveyor_selected != GameManager_IsSurveyorSelected) {
                GameManager_IsSurveyorSelected = is_surveyor_selected;
                GameManager_UpdateDrawBounds();
            }

            if (GameManager_PlayMode) {
                GameManager_MenuClickEndTurnButton(GameManager_GameState == GAME_STATE_8_IN_GAME);

            } else {
                GameManager_MenuClickEndTurnButton(UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type ==
                                                   TEAM_TYPE_PLAYER);
            }

            window = WindowManager_GetWindow(WINDOW_CORNER_FLIC);

            GameManager_MenuCreateFlic(unit->GetUnitType(), window->window.ulx, window->window.uly);

            unit->GetDisplayName(text, sizeof(text));

            Gamemanager_InfoName = text;
            Gamemanager_InfoExperience = "";

            Text_SetFont(GNW_TEXT_FONT_2);

            win_print(window->id, text, FLICSMGR_FLIC_SIZE, window->window.ulx, window->window.uly,
                      GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | COLOR_GREEN);

            if (unit->GetUnitType() == COMMANDO) {
                int32_t experience;
                char exp_text[24];

                experience = unit->GetExperience();

                if (experience > 0) {
                    if (experience > 2) {
                        if (experience > 5) {
                            if (experience > 10) {
                                SDL_utf8strlcpy(text, _(1d69), sizeof(text));

                            } else {
                                SDL_utf8strlcpy(text, _(13d9), sizeof(text));
                            }

                        } else {
                            SDL_utf8strlcpy(text, _(abcf), sizeof(text));
                        }

                    } else {
                        SDL_utf8strlcpy(text, _(b38a), sizeof(text));
                    }

                } else {
                    SDL_utf8strlcpy(text, _(ea0b), sizeof(text));
                }

                if (experience > 0) {
                    snprintf(exp_text, sizeof(exp_text), " (+%i)", experience);
                    Text_AppendUtf8(text, exp_text, sizeof(text));
                }

                Gamemanager_InfoExperience = text;

                win_print(window->id, text, 128, window->window.ulx, window->window.uly + Text_GetHeight() * 2,
                          GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | COLOR_GREEN);
            }

            GameManager_UpdateInfoDisplay(unit);
            unit->RefreshScreen();

            sound = Unit::SFX_TYPE_IDLE;

            if (unit->GetOrder() == ORDER_BUILD && (unit->GetOrderState() == ORDER_STATE_BUILD_IN_PROGRESS ||
                                                    unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER)) {
                sound = Unit::SFX_TYPE_BUILDING;

            } else if (unit->GetOrder() == ORDER_CLEAR && unit->GetOrderState() == ORDER_STATE_IN_PROGRESS) {
                sound = Unit::SFX_TYPE_BUILDING;

            } else if (unit->IsPowered()) {
                sound = Unit::SFX_TYPE_BUILDING;
            }

            ResourceManager_GetSoundManager().PlaySfx(unit, sound);

            if (unit->GetUnitList()) {
                unit->MoveToFrontInUnitList();
            }

            GameManager_SelectedUnit = unit;

        } else {
            GameManager_MenuDeleteFlic();
            GameManager_FillOrRestoreWindow(WINDOW_CORNER_FLIC, COLOR_BLACK, true);
            GameManager_FillOrRestoreWindow(WINDOW_STAT_WINDOW, COLOR_BLACK, true);
            GameManager_DeinitPopupButtons(false);
            GameManager_SelectedUnit = nullptr;
            Gamemanager_InfoName = "";
            Gamemanager_InfoStatus = "";
            Gamemanager_InfoBuildingName = "";
            Gamemanager_InfoBuildingProgress = "";
            Gamemanager_InfoExperience = "";
            Gamemanager_InfoExtraLines = 0;

            /* deselecting turns the automatic survey display off again */
            if (GameManager_IsSurveyorSelected) {
                GameManager_IsSurveyorSelected = false;
                GameManager_UpdateDrawBounds();
            }
        }
    }
}

void GameManager_FillOrRestoreWindow(uint8_t id, int32_t color, bool redraw) {
    WindowInfo* window;
    Image* image;

    window = WindowManager_GetWindow(id);

    switch (id) {
        case WINDOW_CORNER_FLIC: {
            image = GameManager_MenuDisplayControls[MENU_DISPLAY_CONTROL_CORNER_FLIC].image;
        } break;

        case WINDOW_STAT_WINDOW: {
            image = GameManager_MenuDisplayControls[MENU_DISPLAY_CONTROL_STAT_WINDOW].image;
        } break;

        default: {
            image = nullptr;
        } break;
    }

    if (image) {
        image->Write(window);

    } else {
        buf_fill(window->buffer, window->window.lrx - window->window.ulx, window->window.lry - window->window.uly,
                 window->width, color);
    }

    if (redraw) {
        win_draw_rect(window->id, &window->window);
    }
}

void GameManager_DrawInfoDisplayRowIcons(uint8_t* buffer, int32_t full_width, int32_t width, int32_t height,
                                         ResourceID icon, int32_t current_value, int32_t base_value) {
    struct ImageSimpleHeader* image;
    int32_t width_offset;
    int32_t height_offset;
    int32_t buffer_offset;
    int32_t base_value_scaled;
    int32_t base_value_diff;
    int32_t factor;
    int32_t offset;
    int32_t ulx;
    int32_t uly;
    int32_t icon_index;

    if (current_value) {
        image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(icon));

    } else {
        image = reinterpret_cast<struct ImageSimpleHeader*>(
            ResourceManager_LoadResource(static_cast<ResourceID>(icon + 1)));
    }

    if (image) {
        if (base_value > 5) {
            height_offset = ((height - 1) - image->height) / 4;

        } else {
            height_offset = 0;
        }

        buffer_offset = ((((height - 1) - (height_offset * 4)) - image->height) / 2) * full_width;

        base_value_scaled = (base_value + 4) / 5;

        base_value_diff = base_value - ((base_value_scaled - 1) * 5);

        width -= image->width * base_value_scaled;

        width_offset = (base_value_scaled * 4) - (5 - base_value_diff);

        if (width_offset) {
            if (width >= width_offset) {
                factor = width / width_offset;

                if (factor > image->width) {
                    factor = image->width;
                }

                offset = 0;

            } else {
                factor = 1;
                offset = (base_value_scaled + (width_offset - width) - 2) / (base_value_scaled - 1);
            }

        } else {
            factor = image->width;
            offset = 0;
        }

        ulx = (image->width + factor * 4) - offset;

        for (int32_t i = 0; i < base_value; ++i) {
            int32_t buffer_position;

            icon_index = i % 5;
            buffer_position = ulx * (i / 5) + (factor * icon_index);
            uly = icon_index * height_offset;

            UnitStats_DrawImage(&buffer[buffer_offset + buffer_position + uly * full_width], full_width, image);
            --current_value;

            if (current_value == 0) {
                image = reinterpret_cast<struct ImageSimpleHeader*>(
                    ResourceManager_LoadResource(static_cast<ResourceID>(icon + 1)));
            }
        }
    }
}

void GameManager_DrawInfoDisplayRow(const char* label, int32_t window_id, ResourceID icon, int32_t current_value,
                                    int32_t base_value, int32_t factor) {
    WindowInfo* window;
    int32_t width;
    int32_t height;
    int32_t color;
    int32_t size;
    char text[50];

    window = WindowManager_GetWindow(window_id);

    width = window->window.lrx - window->window.ulx;
    height = window->window.lry - window->window.uly;

    if (window_id != WINDOW_STAT_ROW_4) {
        draw_line(window->buffer, window->width, 0, height, width, height, 0x3C);
    }

    if (base_value && factor) {
        current_value = std::min(current_value, base_value);

        if (current_value <= base_value / 4) {
            color = COLOR_RED;

            if (icon == SI_HITSB) {
                icon = SI_HITSR;
            }

        } else if (current_value <= base_value / 2) {
            color = COLOR_YELLOW;

            if (icon == SI_HITSB) {
                icon = SI_HITSY;
            }

        } else {
            color = COLOR_GREEN;
        }

        Text_SetFont(GNW_TEXT_FONT_2);

        if (icon == SI_FUEL || icon == SI_GOLD) {
            size = 20;
        } else {
            size = 25;
        }

        if (((factor + base_value - 1) / factor) > size) {
            factor = (size + base_value - 1) / size;
        }

        sprintf(text, "%i/%i", current_value, base_value);

        Text_TextBox(window->buffer, window->width, text, 0, 0, 45, height, color, true, true);

        current_value = (factor + current_value - 1) / factor;
        base_value = (factor + base_value - 1) / factor;

        Text_TextBox(window->buffer, window->width, label, 45, 0, 30, height, 0xA2, false, true);

        width -= 75;

        GameManager_DrawInfoDisplayRowIcons(&window->buffer[75], window->width, width, height, icon, current_value,
                                            base_value);
    }
}

void GameManager_DrawInfoDisplayType2(UnitInfo* unit) {
    int32_t power_need;

    power_need = Cargo_GetPowerConsumptionRate(unit->GetUnitType());

    if (power_need && GameManager_PlayerTeam == unit->team && !Cargo_GetLifeConsumptionRate(unit->GetUnitType())) {
        int32_t current_power_need;
        int32_t current_value;
        int32_t base_value;
        Cargo cargo;

        current_value = 0;
        base_value = 0;

        cargo = Cargo_GetNetProduction(unit);

        current_power_need = cargo.power;

        if (power_need >= 0) {
            GameManager_DrawInfoDisplayRow(_(8d59), WINDOW_STAT_ROW_2, SI_POWER, -current_power_need, power_need, 1);

        } else {
            GameManager_DrawInfoDisplayRow(_(848e), WINDOW_STAT_ROW_2, SI_POWER, current_power_need, -power_need, 1);
        }

        power_need = 0;
        current_power_need = 0;

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).GetComplex() == unit->GetComplex()) {
                cargo.power = Cargo_GetPowerConsumptionRate((*it).GetUnitType());

                if (cargo.power >= 0) {
                    base_value += cargo.power;

                } else {
                    power_need -= cargo.power;
                }

                cargo =
                    Cargo_GetNetProductionByOrder(it->Get(), (*it).GetDisplayedProductionOrder(), (*it).IsPowered());

                if (cargo.power >= 0) {
                    current_power_need += cargo.power;

                } else {
                    current_value -= cargo.power;
                }
            }
        }

        if (Cargo_GetPowerConsumptionRate(unit->GetUnitType()) > 0) {
            GameManager_DrawInfoDisplayRow(_(c9b3), WINDOW_STAT_ROW_3, SI_POWER, current_value, base_value, 1);

        } else {
            GameManager_DrawInfoDisplayRow(_(d4ca), WINDOW_STAT_ROW_3, SI_POWER, current_power_need, power_need, 1);
            GameManager_DrawInfoDisplayRow(_(81c5), WINDOW_STAT_ROW_4, SI_POWER, current_value, base_value, 1);
        }
    }
}

void GameManager_DrawInfoDisplayType1(UnitInfo* unit) {
    int32_t life_need;

    life_need = Cargo_GetLifeConsumptionRate(unit->GetUnitType());

    if (life_need && GameManager_PlayerTeam == unit->team) {
        int32_t current_life_need;
        int32_t current_value;
        int32_t base_value;
        Cargo cargo;

        current_value = 0;
        base_value = 0;

        cargo = Cargo_GetNetProduction(unit);

        current_life_need = cargo.life;

        if (life_need >= 0) {
            GameManager_DrawInfoDisplayRow(_(3aea), WINDOW_STAT_ROW_2, SI_WORK, -current_life_need, life_need, 1);

        } else {
            GameManager_DrawInfoDisplayRow(_(1e1a), WINDOW_STAT_ROW_2, SI_WORK, current_life_need, -life_need, 1);
        }

        life_need = 0;
        current_life_need = 0;

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).GetComplex() == unit->GetComplex()) {
                cargo.life = Cargo_GetLifeConsumptionRate((*it).GetUnitType());

                if (cargo.life >= 0) {
                    base_value += cargo.life;

                } else {
                    life_need -= cargo.life;
                }

                cargo =
                    Cargo_GetNetProductionByOrder(it->Get(), (*it).GetDisplayedProductionOrder(), (*it).IsPowered());

                if (cargo.life >= 0) {
                    current_life_need += cargo.life;

                } else {
                    current_value -= cargo.life;
                }
            }
        }

        if (Cargo_GetLifeConsumptionRate(unit->GetUnitType()) > 0) {
            GameManager_DrawInfoDisplayRow(_(c6fe), WINDOW_STAT_ROW_3, SI_WORK, current_value, base_value, 1);

        } else {
            GameManager_DrawInfoDisplayRow(_(7be8), WINDOW_STAT_ROW_3, SI_WORK, current_life_need, life_need, 1);
            GameManager_DrawInfoDisplayRow(_(160c), WINDOW_STAT_ROW_4, SI_WORK, current_value, base_value, 1);
        }
    }
}

void GameManager_DrawInfoDisplayType3(UnitInfo* unit) {
    uint32_t current_value;
    uint32_t value_limit;

    if (ini_setting_victory_type == VICTORY_TYPE_SCORE) {
        current_value = ini_setting_victory_limit;

    } else {
        current_value = 0;

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE &&
                UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_ELIMINATED) {
                current_value = std::max(UnitsManager_TeamInfo[unit->team].team_points, current_value);
            }
        }
    }

    if (current_value < 1) {
        current_value = 10;
    }

    value_limit = (current_value + 14) / 15;

    GameManager_DrawInfoDisplayRow(_(c54a), WINDOW_STAT_ROW_2, SI_WORK, unit->storage, unit->storage, value_limit);
    GameManager_DrawInfoDisplayRow(_(5f25), WINDOW_STAT_ROW_3, SI_WORK, UnitsManager_TeamInfo[unit->team].team_points,
                                   current_value, value_limit);
}

SmartString GameManager_GetUnitStatusMessage(UnitInfo* unit) {
    SmartString message;
    const char* const GameManager_OrderStatusMessages[] = {
        _(1f51), _(e96b), _(8dac), _(1d99), _(87c5), _(0010), _(2200), _(feff), _(2c8d), _(ce0f), _(dfe7),
        _(0664), _(5ece), _(68b7), _(6553), _(dc38), _(ab01), _(e2c5), _(1469), _(a4b3), _(5e16), _(6172),
        _(7bcd), _(5f83), _(8115), _(e843), _(7508), _(d80d), _(85f8), _(1925), _(bc06), _(c331)};

    if (unit->IsDisabled() && unit->team != PLAYER_TEAM_ALIEN) {
        if (unit->disabled_turns_remaining == 1) {
            message = _(54ba);

        } else {
            message.Sprintf(25, _(45e4), unit->disabled_turns_remaining);
        }

    } else if (unit->IsOnSentry()) {
        message = GameManager_OrderStatusMessages[ORDER_SENTRY];

        if (unit->team == GameManager_PlayerTeam && SentryFire_IsBuildingMode(unit)) {
            message = SentryFire_IsBuildingsOnly(unit) ? _(deb0) : _(df43);
        }

    } else {
        const UnitOrderType order = unit->GetDisplayedOrder();

        message = GameManager_OrderStatusMessages[order];

        if ((order == ORDER_AWAIT || order == ORDER_MOVE) && unit->team == GameManager_PlayerTeam) {
            if (unit->auto_survey) {
                message = _(2a38);
            }

            if (unit->auto_bulldozer) {
                message = _(dd77);
            }

            if (unit->auto_repair && unit->auto_upgrade) {
                message = _(ddab);

            } else if (unit->auto_repair) {
                message = _(dda9);

            } else if (unit->auto_upgrade) {
                message = _(ddaa);

            } else if (unit->auto_supply) {
                message = _(ddaf);
            }

            if (unit->auto_scout) {
                message = _(de1d);
            }

            if (unit->follow_target_id != Follow_NoTarget) {
                const UnitInfo* const target = Follow_GetTarget(unit);

                if (target) {
                    char name[100];

                    target->GetName(name, sizeof(name));
                    message.Sprintf(150, _(dde8), name);
                }
            }

            if (unit->disabled_reaction_fire) {
                message = _(c35e);
            }

            if (unit->GetLayingState() == 2) {
                message = _(bd3a);
            }

            if (unit->GetLayingState() == 1) {
                message = _(361e);
            }
        }
    }

    return message;
}

uint8_t GameManager_GetDialogWindowCenterMode() {
    uint8_t result;

    if (GameManager_GameState <= GAME_STATE_3_MAIN_MENU) {
        result = WINDOW_MAIN_WINDOW;

    } else if (ResourceManager_GetSettings()->GetNumericValue("dialog_center_mode")) {
        result = WINDOW_MAIN_WINDOW;

    } else {
        result = WINDOW_MAIN_MAP;
    }

    return result;
}

void GameManager_UpdateInfoDisplay(UnitInfo* unit) {
    /* the stored lines only cover a visible unit, the turn overview redraws them every frame (item 57) */
    Gamemanager_InfoStatus = "";
    Gamemanager_InfoBuildingName = "";
    Gamemanager_InfoBuildingProgress = "";
    Gamemanager_InfoExtraLines = 0;

    if (unit->IsVisibleToTeam(GameManager_PlayerTeam) || GameManager_MaxSpy) {
        SmartPointer<UnitValues> unit_values(unit->GetBaseValues());
        WindowInfo* window;
        uint8_t scaling_factor{0};

        window = WindowManager_GetWindow(WINDOW_CORNER_FLIC);

        Text_SetFont(GNW_TEXT_FONT_2);

        SmartString status = GameManager_GetUnitStatusMessage(unit);
        SmartString building_name;
        SmartString building_progress;

        /* the debug views also show the lines of the other teams, but never in network games */
        const bool debug_view = (GameManager_MaxSpy || GameManager_AllVisible) && !Remote_IsNetworkGame;
        const bool show_lines = (unit->team == GameManager_PlayerTeam || debug_view) &&
                                ResourceManager_GetSettings()->GetNumericValue("unit_info_lines") != 0;

        /* puts the building name behind the status when both fit in one line */
        const auto join_building_name = [&status, &building_name]() {
            SmartString line = status;

            line += " ";
            line += building_name;

            if (Text_GetWidth(line.GetCStr()) <= 128) {
                status = line;
                building_name = "";
            }
        };

        /* the player's constructors, engineers and factories also tell what they are building */
        if ((unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER || (unit->flags & STATIONARY)) &&
            show_lines && unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() != ORDER_STATE_UNIT_READY &&
            unit->GetBuildList().GetCount() > 0) {
            const ResourceID constructed_type = unit->GetConstructedUnitType();
            int32_t turns_to_build;

            building_name = ResourceManager_GetUnit(constructed_type).GetSingularName().data();

            /* the turns left and the material this turn uses, the build rate of a constructor or engineer drops when
             * its cargo runs low
             */
            (void)unit->GetTurnsToBuild(constructed_type, unit->GetBuildRate(), &turns_to_build);

            /* the build time is only set once the site is chosen */
            const int32_t build_time =
                unit->build_time > 0 ? unit->build_time : BuildMenu_GetTurnsToBuild(constructed_type, unit->team);
            const int32_t build_rate =
                std::min(unit->GetBuildRate(),
                         BuildMenu_GetMaxPossibleBuildRate(unit->GetUnitType(), build_time, unit->storage));

            building_progress.Sprintf(80, turns_to_build == 1 ? _(d74c) : _(d74d), turns_to_build,
                                      Cargo_GetRawConsumptionRate(unit->GetUnitType(), build_rate));

            join_building_name();

        } else if ((unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER) && show_lines &&
                   unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY &&
                   unit->GetParent() != nullptr) {
            /* a finished building is the parent, the build list is already empty */
            building_name = ResourceManager_GetUnit(unit->GetParent()->GetUnitType()).GetSingularName().data();
            building_progress = _(d76b);

            join_building_name();

        } else if (UnitsManager_IsMiningStation(unit->GetUnitType()) && show_lines &&
                   unit->IsPowered()) {
            /* what the mining station adds to its complex each turn */
            building_progress.Sprintf(80, _(d767), unit->raw_mining, unit->fuel_mining, unit->gold_mining);

        } else if (unit->GetUnitType() == GREENHSE && show_lines) {
            /* the points the eco-sphere has earned so far */
            building_progress.Sprintf(80, _(d768), static_cast<int32_t>(unit->storage));

        } else if (unit->GetUnitType() == BULLDOZR && show_lines && unit->GetOrder() == ORDER_CLEAR &&
                   unit->GetOrderState() == ORDER_STATE_IN_PROGRESS && unit->GetParent() != nullptr) {
            /* the build time drops by the build rate at the start of each turn */
            const int32_t clearing_rate = std::max<int32_t>(unit->GetBuildRate(), 1);
            const int32_t turns_to_clear = std::max<int32_t>((unit->build_time + clearing_rate - 1) / clearing_rate, 1);

            /* what the bulldozer will collect, small debris next to the pile included where the rules sweep it up */
            building_progress.Sprintf(80, turns_to_clear == 1 ? _(d769) : _(d76a), turns_to_clear,
                                      unit->GetDebrisMaterial(unit->GetParent()));
        }

        /* The animation keeps clear of the rows of the status text. Extra lines take more rows, and rows that are no
         * longer needed get their part of the picture back.
         */
        if (GameManager_Flic.sw.buffer) {
            const int32_t extra_lines = (building_name.GetLength() > 0 ? 1 : 0) + (building_progress.GetLength() > 0);
            const int32_t text_height =
                std::max(GameManager_Flic.base_text_height, Text_GetHeight() * (2 + extra_lines) + 1);

            if (text_height < GameManager_Flic.text_height) {
                Rect bounds = GameManager_Flic.dw.window;

                bounds.uly += text_height;

                GameManager_DrawFlic(&bounds);
            }

            GameManager_Flic.text_height = text_height;
        }

        /* the corner shows the turn overview below these lines (item 57); the strings are kept for the
         * per-frame redraw in DrawTurnOverview */
        Gamemanager_InfoStatus = status;
        Gamemanager_InfoBuildingName = building_name;
        Gamemanager_InfoBuildingProgress = building_progress;
        Gamemanager_InfoExtraLines = (building_name.GetLength() > 0 ? 1 : 0) + (building_progress.GetLength() > 0);

        win_print(window->id, status.GetCStr(), 128, window->window.ulx, window->window.uly + Text_GetHeight(),
                  GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | 0xA2);

        int32_t line_uly = window->window.uly + 2 * Text_GetHeight();

        if (building_name.GetLength() > 0) {
            /* too long for one line, the name goes below */
            win_print(window->id, building_name.GetCStr(), 128, window->window.ulx, line_uly,
                      GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | 0xA2);

            line_uly += Text_GetHeight();
        }

        if (building_progress.GetLength() > 0) {
            win_print(window->id, building_progress.GetCStr(), 128, window->window.ulx, line_uly,
                      GNW_TEXT_REFRESH_WINDOW | GNW_TEXT_ALLOW_TRUNCATED | 0xA2);
        }

        GameManager_FillOrRestoreWindow(WINDOW_STAT_WINDOW, COLOR_BLACK, false);

        GameManager_DrawInfoDisplayRow(_(c02c), WINDOW_STAT_ROW_1, SI_HITSB, unit->hits,
                                       unit_values->GetAttribute(ATTRIB_HITS), 4);

        if (unit_values->GetAttribute(ATTRIB_ATTACK)) {
            int32_t ammo;

            if (unit->team == GameManager_PlayerTeam) {
                ammo = unit_values->GetAttribute(ATTRIB_AMMO);

            } else {
                ammo = 0;
            }

            GameManager_DrawInfoDisplayRow(_(5027), WINDOW_STAT_ROW_2, SI_AMMO, unit->ammo, ammo, 1);

        } else {
            uint8_t cargo_type;
            int32_t storage_value;

            cargo_type = ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType();
            storage_value = unit_values->GetAttribute(ATTRIB_STORAGE);

            if (storage_value <= 4) {
                scaling_factor = 1;

            } else if (storage_value <= 8) {
                scaling_factor = 2;

            } else {
                scaling_factor = 3;
            }

            if (cargo_type < Unit::CargoType::CARGO_TYPE_LAND) {
                scaling_factor = 10;
            }

            if (unit->team != GameManager_PlayerTeam && !GameManager_MaxSpy) {
                scaling_factor = 0;
            }

            GameManager_DrawInfoDisplayRow(_(1274), WINDOW_STAT_ROW_2, ReportStats_CargoIcons[cargo_type * 2],
                                           unit->storage, storage_value, scaling_factor);
        }

        GameManager_DrawInfoDisplayRow(_(c372), WINDOW_STAT_ROW_3, SI_SPEED, unit->speed,
                                       unit_values->GetAttribute(ATTRIB_SPEED), 1);

        GameManager_DrawInfoDisplayRow(
            _(2bce), WINDOW_STAT_ROW_4, SI_SHOTS, unit->shots,
            std::min(unit_values->GetAttribute(ATTRIB_ROUNDS), unit_values->GetAttribute(ATTRIB_AMMO)), 1);

        if (unit_values->GetAttribute(ATTRIB_STORAGE) == 0) {
            GameManager_DrawInfoDisplayType2(unit);
        }

        if (unit->GetUnitType() == GREENHSE && unit->team == GameManager_PlayerTeam) {
            GameManager_DrawInfoDisplayType3(unit);

        } else {
            GameManager_DrawInfoDisplayType1(unit);
        }

        if ((unit->team == GameManager_PlayerTeam || GameManager_MaxSpy) &&
            unit_values->GetAttribute(ATTRIB_STORAGE) > 0 && (unit->flags & STATIONARY) && unit->GetComplex() &&
            ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType() >= Unit::CargoType::CARGO_TYPE_RAW &&
            ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType() <= Unit::CargoType::CARGO_TYPE_GOLD) {
            Cargo materials;
            Cargo capacity;
            int32_t value{0};
            int32_t value_limit{0};

            unit->GetComplex()->GetCargoInfo(materials, capacity);

            switch (ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType()) {
                case Unit::CargoType::CARGO_TYPE_RAW: {
                    value = materials.raw;
                    value_limit = capacity.raw;
                } break;

                case Unit::CargoType::CARGO_TYPE_FUEL: {
                    value = materials.fuel;
                    value_limit = capacity.fuel;
                } break;

                case Unit::CargoType::CARGO_TYPE_GOLD: {
                    value = materials.gold;
                    value_limit = capacity.gold;
                } break;
            }

            GameManager_DrawInfoDisplayRow(
                _(d28b), WINDOW_STAT_ROW_3,
                ReportStats_CargoIcons[ResourceManager_GetUnit(unit->GetUnitType()).GetCargoType() * 2], value,
                value_limit, scaling_factor);
        }

        window = WindowManager_GetWindow(WINDOW_STAT_WINDOW);

        win_draw_rect(window->id, &window->window);
    }

    /* the turn overview owns the corner below these lines, redraw it right away so no stale rows of the
     * previous frame survive until the next full redraw (item 57) */
    if (GameManager_IsTurnOverviewActive()) {
        GameManager_DrawTurnOverview();
    }
}

/* The unit cycle buttons (items 41 and 49), see cyclebuttons.hpp. Their pictures are drawn here in the colors of the
 * panel buttons: the size of the button is the size of its window, so they follow the scaling of the screen.
 */
static std::unique_ptr<Image> GameManager_CycleBackgrounds[4];

/* the kind of a cycle button: 0 the category, 1 previous, 2 next, 3 the "i" button of item 262 */
static int32_t GameManager_GetCycleKind(int32_t index) {
    return index == MENU_GUI_ITEM_CYCLE_IGNORE_BUTTON ? 3 : index - MENU_GUI_ITEM_CYCLE_CATEGORY_BUTTON;
}

static bool GameManager_IsCycleButtonItem(int32_t index) {
    return (index >= MENU_GUI_ITEM_CYCLE_CATEGORY_BUTTON && index <= MENU_GUI_ITEM_CYCLE_NEXT_BUTTON) ||
           index == MENU_GUI_ITEM_CYCLE_IGNORE_BUTTON;
}

/* where the glyph of a cycle button goes and the colors it is drawn in, found in the Play button picture */
struct CycleButtonLook {
    Rect inside;
    uint8_t face_color;
    uint8_t glyph_color;
    /* the color of the lit edges of the glyph */
    uint8_t light_color;
};

/* The picture of a cycle button is the picture of the Play button (PLAY_OF, PLAY_ON) scaled to the size of the button
 * with the glyph of Play painted over: the inside of the bevel (3 to 14 of the 19 columns and 3 to 15 of the 18 rows
 * of the picture) gets the face color, the most frequent color there. The glyph of Play is drawn in the most frequent
 * color there that is far from the face color (the shaded edges of the triangle are near it), the arrows of the cycle
 * buttons are drawn in the same color.
 */
static void GameManager_DrawCycleButtonImage(std::vector<uint8_t>& image, int32_t width, int32_t height, int32_t kind,
                                             bool down, CycleButtonLook& look) {
    const auto source_image = reinterpret_cast<struct ImageSimpleHeader*>(
        ResourceManager_LoadResource(static_cast<ResourceID>(PLAY_OF + (down ? 1 : 0))));
    const int32_t source_width = source_image->width;
    const int32_t source_height = source_image->height;
    const uint8_t* const source = &source_image->transparent_color;
    const int32_t source_x0 = 3 * source_width / 19;
    const int32_t source_x1 = 14 * source_width / 19;
    const int32_t source_y0 = 3 * source_height / 18;
    const int32_t source_y1 = 15 * source_height / 18;
    int32_t histogram[256]{};

    for (int32_t y = source_y0; y < source_y1; ++y) {
        for (int32_t x = source_x0; x < source_x1; ++x) {
            ++histogram[source[static_cast<size_t>(y) * source_width + x]];
        }
    }

    int32_t face = 0;

    for (int32_t color = 1; color < 256; ++color) {
        if (histogram[color] > histogram[face]) {
            face = color;
        }
    }

    int32_t glyph = -1;
    int32_t near_glyph = -1;

    for (int32_t color = 0; color < 256; ++color) {
        if (color == face || histogram[color] == 0) {
            continue;
        }

        if (std::abs(color - face) >= 16) {
            if (glyph < 0 || histogram[color] > histogram[glyph]) {
                glyph = color;
            }

        } else if (near_glyph < 0 || histogram[color] > histogram[near_glyph]) {
            near_glyph = color;
        }
    }

    look.face_color = static_cast<uint8_t>(face);
    look.glyph_color = static_cast<uint8_t>(glyph >= 0 ? glyph : (near_glyph >= 0 ? near_glyph : 230));

    /* the lit edges of the Play glyph are the most frequent color inside the bevel that is clearly brighter than the
     * face, the brightest one if none is
     */
    const auto brightness = [](int32_t color) {
        return WindowManager_ColorPalette[color * 3 + 0] + WindowManager_ColorPalette[color * 3 + 1] +
               WindowManager_ColorPalette[color * 3 + 2];
    };
    int32_t light = -1;
    int32_t brightest = -1;

    for (int32_t color = 0; color < 256; ++color) {
        if (histogram[color] == 0 || color == face) {
            continue;
        }

        if (brightest < 0 || brightness(color) > brightness(brightest)) {
            brightest = color;
        }

        if (brightness(color) > brightness(face) + 40 && (light < 0 || histogram[color] > histogram[light])) {
            light = color;
        }
    }

    if (light < 0) {
        light = brightest >= 0 ? brightest : 0xFF;
    }

    look.light_color = static_cast<uint8_t>(light);
    look.inside = {(source_x0 * width + source_width / 2) / source_width,
                   (source_y0 * height + source_height / 2) / source_height,
                   (source_x1 * width + source_width / 2) / source_width,
                   (source_y1 * height + source_height / 2) / source_height};

    image.assign(static_cast<size_t>(width) * height, 0);

    for (int32_t y = 0; y < height; ++y) {
        const int32_t source_y = (2 * y + 1) * source_height / (2 * height);

        for (int32_t x = 0; x < width; ++x) {
            const int32_t source_x = (2 * x + 1) * source_width / (2 * width);

            if (x >= look.inside.ulx && x < look.inside.lrx && y >= look.inside.uly && y < look.inside.lry) {
                image[static_cast<size_t>(y) * width + x] = look.face_color;

            } else {
                image[static_cast<size_t>(y) * width + x] =
                    source[static_cast<size_t>(source_y) * source_width + source_x];
            }
        }
    }

    if (kind == 3) {
        /* item 262: a small "i", a dot over a stem, two pixels wide */
        const int32_t inside_width = look.inside.lrx - look.inside.ulx;
        const int32_t inside_height = look.inside.lry - look.inside.uly;
        const int32_t stem_height = std::max(3, inside_height * 5 / 10);
        const int32_t glyph_height = stem_height + 4;
        const int32_t left = look.inside.ulx + (inside_width - 2) / 2;
        const int32_t top = look.inside.uly + std::max(0, (inside_height - glyph_height) / 2);

        for (int32_t row = 0; row < glyph_height; ++row) {
            if (row == 2 || row == 3 || top + row >= height) {
                continue;
            }

            for (int32_t x = left; x < left + 2 && x < width; ++x) {
                image[static_cast<size_t>(top + row) * width + x] =
                    (row == 0 || row == 4) ? look.light_color : look.glyph_color;
            }
        }
    }

    if (kind == 1 || kind == 2) {
        /* a triangle pointing up (previous) or down (next), centered in the inside of the bevel */
        const int32_t inside_width = look.inside.lrx - look.inside.ulx;
        const int32_t inside_height = look.inside.lry - look.inside.uly;
        const int32_t triangle_width = std::max(3, inside_width - 2);
        const int32_t triangle_height = std::max(3, std::min(inside_height - 2, inside_height * 6 / 10));
        const int32_t top = look.inside.uly + (inside_height - triangle_height) / 2;

        for (int32_t row = 0; row < triangle_height; ++row) {
            const int32_t steps = (kind == 1) ? row : triangle_height - 1 - row;
            int32_t span = std::max(1, triangle_width * (steps + 1) / triangle_height);

            if ((inside_width - span) % 2 != 0) {
                ++span;
            }

            span = std::min(span, inside_width);

            const int32_t left = look.inside.ulx + (inside_width - span) / 2;

            for (int32_t x = left; x < left + span; ++x) {
                image[static_cast<size_t>(top + row) * width + x] = look.glyph_color;
            }
        }
    }
}

/* Item 64: the letter of the category button is drawn like the glyphs of Play and Pause: blocky strokes two pixels
 * wide, lit on the edges that face up and left and shaded in the glyph color on the edges that face down and right.
 * Letters that are not in the table fall back to the text font.
 */
struct CycleButtonGlyph {
    char letter;
    std::array<const char*, 9> rows;
};

static constexpr std::array<CycleButtonGlyph, 26> GameManager_CycleGlyphs{{
    {'A', {".#####.", "#######", "##...##", "##...##", "#######", "#######", "##...##", "##...##", "##...##"}},
    {'B', {"######.", "#######", "##...##", "######.", "######.", "##...##", "##...##", "#######", "######."}},
    {'C', {".######", "#######", "##.....", "##.....", "##.....", "##.....", "##.....", "#######", ".######"}},
    {'D', {"######.", "#######", "##...##", "##...##", "##...##", "##...##", "##...##", "#######", "######."}},
    {'E', {"#######", "#######", "##.....", "##.....", "######.", "######.", "##.....", "#######", "#######"}},
    {'F', {"#######", "#######", "##.....", "##.....", "######.", "######.", "##.....", "##.....", "##....."}},
    {'G', {".######", "#######", "##.....", "##.....", "##..###", "##..###", "##...##", "#######", ".######"}},
    {'H', {"##...##", "##...##", "##...##", "##...##", "#######", "#######", "##...##", "##...##", "##...##"}},
    {'I', {"######", "######", "..##..", "..##..", "..##..", "..##..", "..##..", "######", "######"}},
    {'J', {"....##", "....##", "....##", "....##", "....##", "....##", "##..##", "######", ".####."}},
    {'K', {"##...##", "##..##.", "##.##..", "####...", "###....", "####...", "##.##..", "##..##.", "##...##"}},
    {'L', {"##.....", "##.....", "##.....", "##.....", "##.....", "##.....", "##.....", "#######", "#######"}},
    {'M', {"##....##", "###..###", "########", "##.##.##", "##....##", "##....##", "##....##", "##....##", "##....##"}},
    {'N', {"##...##", "###..##", "###..##", "####.##", "##.####", "##..###", "##..###", "##...##", "##...##"}},
    {'O', {".#####.", "#######", "##...##", "##...##", "##...##", "##...##", "##...##", "#######", ".#####."}},
    {'P', {"######.", "#######", "##...##", "##...##", "#######", "######.", "##.....", "##.....", "##....."}},
    {'Q', {".#####.", "#######", "##...##", "##...##", "##...##", "##.####", "##..##.", "#######", ".######"}},
    {'R', {"######.", "#######", "##...##", "##...##", "#######", "######.", "##..##.", "##...##", "##...##"}},
    {'S', {".######", "#######", "##.....", "######.", ".######", ".....##", ".....##", "#######", "######."}},
    {'T', {"######", "######", "..##..", "..##..", "..##..", "..##..", "..##..", "..##..", "..##.."}},
    {'U', {"##...##", "##...##", "##...##", "##...##", "##...##", "##...##", "##...##", "#######", ".#####."}},
    {'V', {"##...##", "##...##", "##...##", "##...##", "##...##", ".##.##.", ".##.##.", "..###..", "..###.."}},
    {'W', {"##....##", "##....##", "##....##", "##....##", "##.##.##", "##.##.##", "########", "###..###", "##....##"}},
    {'X', {"##...##", "##...##", ".##.##.", "..###..", "..###..", "..###..", ".##.##.", "##...##", "##...##"}},
    {'Y', {"##...##", "##...##", ".##.##.", ".#####.", "..###..", "..###..", "..###..", "..###..", "..###.."}},
    {'Z', {"#######", "#######", "....##.", "...##..", "..##...", ".##....", "##.....", "#######", "#######"}},
}};

/* Draws the letter centered in the inside of the button, returns false when the table has no glyph for it */
static bool GameManager_DrawCycleLetter(std::vector<uint8_t>& image, int32_t width, const CycleButtonLook& look,
                                        const char* text) {
    if (text == nullptr || text[0] == '\0' || text[1] != '\0') {
        return false;
    }

    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(text[0])));
    const CycleButtonGlyph* glyph = nullptr;

    for (const auto& entry : GameManager_CycleGlyphs) {
        if (entry.letter == letter) {
            glyph = &entry;
            break;
        }
    }

    if (glyph == nullptr) {
        return false;
    }

    const int32_t glyph_width = static_cast<int32_t>(std::strlen(glyph->rows[0]));
    const int32_t glyph_height = static_cast<int32_t>(glyph->rows.size());
    const int32_t left = look.inside.ulx + (look.inside.lrx - look.inside.ulx - glyph_width) / 2;
    const int32_t top = look.inside.uly + (look.inside.lry - look.inside.uly - glyph_height + 1) / 2;
    const auto is_set = [&](int32_t x, int32_t y) {
        return x >= 0 && y >= 0 && x < glyph_width && y < glyph_height && glyph->rows[y][x] == '#';
    };

    for (int32_t y = 0; y < glyph_height; ++y) {
        for (int32_t x = 0; x < glyph_width; ++x) {
            if (!is_set(x, y)) {
                continue;
            }

            const int32_t lit = (!is_set(x - 1, y) ? 1 : 0) + (!is_set(x, y - 1) ? 1 : 0);
            const int32_t shaded = (!is_set(x + 1, y) ? 1 : 0) + (!is_set(x, y + 1) ? 1 : 0);
            const bool light = lit > shaded || (lit == shaded && !is_set(x, y - 1));

            image[static_cast<size_t>(top + y) * width + left + x] = light ? look.light_color : look.glyph_color;
        }
    }

    return true;
}

/* the pictures of a cycle button, the category button shows the letter of its category */
static void GameManager_DrawCycleButton(Button* button, int32_t kind, int32_t width, int32_t height) {
    std::vector<uint8_t> image;
    CycleButtonLook up_look;
    CycleButtonLook down_look;
    const char* const letter = (kind == 0) ? CycleButtons_GetMaskLetter(CycleButtons_GetCategoryMask()) : nullptr;
    bool letter_drawn = true;

    GameManager_DrawCycleButtonImage(image, width, height, kind, false, up_look);

    if (kind == 0) {
        letter_drawn = GameManager_DrawCycleLetter(image, width, up_look, letter);
    }

    button->CopyUp(image.data());
    GameManager_DrawCycleButtonImage(image, width, height, kind, true, down_look);

    if (kind == 0) {
        GameManager_DrawCycleLetter(image, width, down_look, letter);
    }

    button->CopyDown(image.data());

    if (!letter_drawn) {
        Rect bounds = up_look.inside;

        Text_SetFont(GNW_TEXT_FONT_2);

        button->SetCaption(letter, &bounds, FontColor(up_look.glyph_color, up_look.glyph_color, up_look.face_color),
                           FontColor(down_look.glyph_color, down_look.glyph_color, down_look.face_color));

        Text_SetFont(GNW_TEXT_FONT_5);
    }
}

void GameManager_CreateCycleButton(int32_t index) {
    MenuGuiItem& item = GameManager_MenuItems[index];
    WindowInfo* const window = WindowManager_GetWindow(item.wid);
    WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;
    const int32_t kind = GameManager_GetCycleKind(index);
    auto& background = GameManager_CycleBackgrounds[kind];

    /* the panel as it is without the button, to put back when the buttons are switched off */
    if (!background || background->GetULX() != window->window.ulx || background->GetULY() != window->window.uly ||
        background->GetWidth() != width || background->GetHeight() != height) {
        background = std::make_unique<Image>(window->window.ulx, window->window.uly, width, height);
        background->Copy(screen);
    }

    delete item.button;

    item.button = new (std::nothrow) Button(window->window.ulx, window->window.uly, width, height);

    GameManager_DrawCycleButton(item.button, kind, width, height);

    item.button->SetFlags(0x20);
    item.button->SetRValue(1000 + item.wid);
    item.button->SetPValue(GNW_INPUT_PRESS + item.wid);
    item.button->RegisterButton(window->id);

    if (kind == 0) {
        /* a click with the right mouse button chooses the previous category */
        win_register_right_button(item.button->GetId(), -1, 1100 + item.wid, nullptr, nullptr);
    }

    if (!GameManager_IsMainMenuEnabled && GameManager_DisplayControlsInitialized) {
        item.button->Disable();
    }
}

/* The number of steps of the cycle categories in a small box above the "i" button: redrawn when it changes, the
 * panel given back when the cycle buttons are off.
 */
static std::unique_ptr<Image> GameManager_CycleCountBackground;
static int32_t GameManager_CycleCountShown{-1};
static uint64_t GameManager_CycleCountTimestamp{0};

static void GameManager_DrawCycleCount(bool force) {
    constexpr uint8_t frame_color{0x5E};

    if (!GameManager_DisplayControlsInitialized) {
        return;
    }

    WindowInfo* const window = WindowManager_GetWindow(WINDOW_CYCLE_COUNT_BOX);
    WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;
    auto& background = GameManager_CycleCountBackground;

    if (!background || background->GetULX() != window->window.ulx || background->GetULY() != window->window.uly ||
        background->GetWidth() != width || background->GetHeight() != height) {
        if (GameManager_CycleCountShown >= 0 && background) {
            background->Write(screen);
        }

        background = std::make_unique<Image>(window->window.ulx, window->window.uly, width, height);
        background->Copy(screen);
        GameManager_CycleCountShown = -1;
    }

    if (!CycleButtons_IsOn() || GameManager_PlayerTeam >= PLAYER_TEAM_MAX ||
        UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type != TEAM_TYPE_PLAYER) {
        if (GameManager_CycleCountShown >= 0) {
            background->Write(screen);
            win_draw_rect(screen->id, &window->window);
            GameManager_CycleCountShown = -1;
        }

        return;
    }

    const int32_t count = CycleButtons_CountInMask(CycleButtons_GetCategoryMask(), GameManager_PlayerTeam);

    uint8_t* const buffer = &screen->buffer[window->window.uly * screen->width + window->window.ulx];

    /* the corner of the frame is gone when the panel was drawn over the box */
    if (count == GameManager_CycleCountShown && !force && *buffer == frame_color) {
        return;
    }

    GameManager_CycleCountShown = count;

    const std::string text = count > 999 ? "999+" : std::to_string(count);

    buf_fill(buffer, width, height, screen->width, COLOR_BLACK);
    draw_box(screen->buffer, screen->width, window->window.ulx, window->window.uly, window->window.lrx,
             window->window.lry, frame_color);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(screen->buffer, screen->width, text.c_str(), window->window.ulx, window->window.uly, width, height,
                 count > 0 ? COLOR_YELLOW : COLOR_GREEN, true, true);

    win_draw_rect(screen->id, &window->window);
}

/* the count follows the units: looked at twice a second */
static void GameManager_TickCycleCount() {
    if (timer_elapsed_time(GameManager_CycleCountTimestamp) < 500) {
        return;
    }

    GameManager_CycleCountTimestamp = timer_get();
    GameManager_DrawCycleCount(false);
}

/* Creates or removes the cycle buttons when the setting changed. A removed button gives the panel back as it was. */
void GameManager_UpdateCycleButtons() {
    if (!GameManager_DisplayControlsInitialized) {
        return;
    }

    GameManager_DrawCycleCount(true);

    const bool is_on = CycleButtons_IsOn();

    for (const int32_t index : {MENU_GUI_ITEM_CYCLE_CATEGORY_BUTTON, MENU_GUI_ITEM_CYCLE_PREVIOUS_BUTTON,
                                MENU_GUI_ITEM_CYCLE_NEXT_BUTTON, MENU_GUI_ITEM_CYCLE_IGNORE_BUTTON}) {
        MenuGuiItem& item = GameManager_MenuItems[index];

        if (is_on && item.button == nullptr) {
            GameManager_CreateCycleButton(index);

        } else if (!is_on && item.button != nullptr) {
            const auto& background = GameManager_CycleBackgrounds[GameManager_GetCycleKind(index)];
            WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

            delete item.button;
            item.button = nullptr;

            if (background) {
                Rect bounds = {background->GetULX(), background->GetULY(),
                               background->GetULX() + background->GetWidth() - 1,
                               background->GetULY() + background->GetHeight() - 1};

                background->Write(screen);
                win_draw_rect(screen->id, &bounds);
            }
        }
    }
}

/* the category button shows the letter of the category that is set now */
static void GameManager_UpdateCycleCategoryButton() {
    Button* const button = GameManager_MenuItems[MENU_GUI_ITEM_CYCLE_CATEGORY_BUTTON].button;

    if (button != nullptr) {
        const WindowInfo* const window = WindowManager_GetWindow(WINDOW_CYCLE_CATEGORY_BUTTON);

        GameManager_DrawCycleButton(button, 0, window->window.lrx - window->window.ulx + 1,
                                    window->window.lry - window->window.uly + 1);

        /* registers the new pictures with the window system and draws them */
        if (button->IsEnabled()) {
            button->Disable();
            button->Enable();
        }
    }
}

/* The buttons work for the human player whose turn it is, as the Next button does. */
static bool GameManager_IsCycleAllowed() {
    return GameManager_IsMainMenuEnabled && GameManager_GameState != GAME_STATE_7_SITE_SELECT &&
           UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type == TEAM_TYPE_PLAYER &&
           (GameManager_GameState != GAME_STATE_9_END_TURN || GameManager_PlayMode == PLAY_MODE_SIMULTANEOUS_MOVES) &&
           (GameManager_PlayMode != PLAY_MODE_TURN_BASED || GameManager_ActiveTurnTeam == GameManager_PlayerTeam);
}

/* The control groups (item 75): the units of the selection, the selected unit and its unit list (the group of units
 * that Shift + click builds and that moves together), as unit ids per team, see controlgroups.hpp. Ctrl + digit stores
 * the selection, Alt + digit selects the group, a second time it centers the map on it.
 */

/* the digit 1 to 9 a key code stands for, 0 if it is none: the digit itself, Ctrl + 1 to 7 have codes of their own and
 * a Shift + digit delivers the shifted character
 */
static int32_t GameManager_GetGroupDigit(int32_t key) {
    if (key >= GNW_KB_KEY_1 && key <= GNW_KB_KEY_9) {
        return key - GNW_KB_KEY_1 + 1;
    }

    if (key >= GNW_KB_KEY_CTRL_1 && key <= GNW_KB_KEY_CTRL_7) {
        return key - GNW_KB_KEY_CTRL_1 + 1;
    }

    if (input_is_shift_pressed_at_input()) {
        switch (key) {
            case GNW_KB_KEY_SHIFT_1:
                return 1;
            case GNW_KB_KEY_SHIFT_2:
                return 2;
            case GNW_KB_KEY_SHIFT_3:
                return 3;
            case GNW_KB_KEY_SHIFT_4:
                return 4;
            case GNW_KB_KEY_SHIFT_5:
                return 5;
            case GNW_KB_KEY_SHIFT_6:
                return 6;
            case GNW_KB_KEY_SHIFT_7:
                return 7;
            case GNW_KB_KEY_SHIFT_8:
                return 8;
            case GNW_KB_KEY_SHIFT_9:
                return 9;
            default:
                break;
        }
    }

    return 0;
}

/* the ids of the player's units that are selected: the unit list of the selected unit with the leader first, or the
 * selected unit alone
 */
static std::vector<uint16_t> GameManager_GetSelectedGroupIds() {
    std::vector<uint16_t> ids;
    UnitInfo* const selected = GameManager_SelectedUnit.Get();

    if (selected && selected->team == GameManager_PlayerTeam) {
        ids.push_back(selected->GetId());

        SmartList<UnitInfo>* const units = selected->GetUnitList();

        if (units) {
            for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
                if ((*it).team == GameManager_PlayerTeam && (*it).GetId() != selected->GetId()) {
                    ids.push_back((*it).GetId());
                }
            }
        }
    }

    return ids;
}

static ControlGroupUnitState GameManager_GetGroupUnitState(uint16_t id) {
    UnitInfo* const unit = Hash_UnitHash[id];

    if (!unit || unit->team != GameManager_PlayerTeam || unit->hits <= 0 || unit->GetOrder() == ORDER_EXPLODE ||
        unit->GetOrderState() == ORDER_STATE_DESTROY) {
        return CONTROL_GROUP_UNIT_GONE;
    }

    /* stored inside a transport, hangar or other building */
    if (unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_STORE) {
        return CONTROL_GROUP_UNIT_HIDDEN;
    }

    return CONTROL_GROUP_UNIT_READY;
}

/* whether the unit can join a group of units the way Shift + click does it (see GameManager_UpdateSelection) */
static bool GameManager_CanJoinUnitList(UnitInfo* unit) {
    return (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) &&
           unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER && !unit->IsDisabled();
}

static void GameManager_MessageGroup(const char* format, int32_t group, int32_t count = 0) {
    char text[100];

    snprintf(text, sizeof(text), format, group, count);

    MessageManager_DrawMessage(text, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

static void GameManager_StoreGroup(int32_t group) {
    /* the selection of another team is not the player's to store */
    if (GameManager_SelectedUnit != nullptr && GameManager_SelectedUnit->team != GameManager_PlayerTeam) {
        return;
    }

    const int32_t count = ControlGroups_Store(GameManager_PlayerTeam, group, GameManager_GetSelectedGroupIds());

    GameManager_MessageGroup(count == 0 ? _(de60) : (count == 1 ? _(de5f) : _(de5e)), group, count);
}

static void GameManager_RecallGroup(int32_t group) {
    std::vector<UnitInfo*> ready;

    for (const uint16_t id : ControlGroups_Resolve(GameManager_PlayerTeam, group, GameManager_GetGroupUnitState)) {
        ready.push_back(Hash_UnitHash[id]);
    }

    if (ready.empty()) {
        GameManager_MessageGroup(_(de61), group);
        return;
    }

    /* what the selection will be: the first unit alone, or the units that can move together with it as the leader */
    std::vector<UnitInfo*> targets;

    for (UnitInfo* const unit : ready) {
        if (targets.size() < 10 && GameManager_CanJoinUnitList(unit)) {
            targets.push_back(unit);
        }
    }

    if (targets.size() < 2) {
        targets.assign(1, targets.empty() ? ready.front() : targets.front());
    }

    const auto selected_ids = GameManager_GetSelectedGroupIds();

    if (selected_ids.size() == targets.size() &&
        std::all_of(targets.begin(), targets.end(), [&selected_ids](UnitInfo* unit) {
            return std::find(selected_ids.begin(), selected_ids.end(), unit->GetId()) != selected_ids.end();
        })) {
        /* the group is the selection already */
        UnitInfo* const leader = GameManager_SelectedUnit.Get();

        GameManager_UpdateMainMapView(MAP_VIEW_CENTER, leader->grid_x, leader->grid_y);
        return;
    }

    GameManager_ManagePlayerAction();

    for (UnitInfo* const unit : targets) {
        unit->ClearUnitList();
    }

    for (size_t index = 1; index < targets.size(); ++index) {
        targets[index]->AssignUnitList(targets[0]);
    }

    if (targets.size() > 1) {
        Access_UpdateMultiSelection(targets[0]);
    }

    GameManager_UpdateDrawBounds();
    GameManager_UnitSelect(targets[0]);
}

/* Ctrl + digit and Alt + digit (the keys of the Keys page), true if the key was one of them; the modifier is read as
 * it was when the digit was pressed.
 */
static bool GameManager_ProcessGroupKey(int32_t key) {
    const bool is_store = Hotkeys_IsActiveAtInput(HOTKEY_GROUP_STORE);
    const bool is_select = Hotkeys_IsActiveAtInput(HOTKEY_GROUP_SELECT);

    if (!is_store && !is_select) {
        return false;
    }

    const int32_t group = GameManager_GetGroupDigit(key);

    if (group == 0) {
        return false;
    }

    if (GameManager_IsCycleAllowed()) {
        if (is_store) {
            GameManager_StoreGroup(group);

        } else {
            GameManager_RecallGroup(group);
        }
    }

    return true;
}

/* item 174: multi-select unit cycle filter popup window to the right of the unit portrait */
static int32_t Checklist_GetRowHeight();

struct CycleFilterPanel {
    bool open{false};
    Button* buttons[CYCLE_CATEGORY_COUNT]{};
    Rect bounds{};
};

static CycleFilterPanel GameManager_CycleFilterPanel;

static void CycleFilter_DrawRowImage(std::vector<uint8_t>& image, int32_t width, int32_t height, bool down,
                                     int32_t row) {
    const uint32_t mask = CycleButtons_GetCategoryMask();
    const bool selected = (mask & (1u << row)) != 0;
    /* a selected line keeps the pressed picture with black text, which reads better on it than the light text the
     * line had (item 203)
     */
    const FontColor color = selected ? FontColor(0xCF, 0xCF, 0xCF) /* near black, index 0 is see-through */
                                     : FontColor(0xA0, 0xA2, 0xE6);
    const std::string label = std::format("{} {}", selected ? "[*]" : "[ ]", CycleButtons_GetName(row));
    const std::string count = std::format("{}", CycleButtons_Count(row, GameManager_PlayerTeam));
    const int32_t text_y = (height - Text_GetHeight()) / 2;
    WindowInfo window{};

    GameManager_DrawTopBarImage(image, width, height, down || selected);

    window.buffer = image.data();
    window.width = width;

    Text_TextLine(&window, label.c_str(), 8, text_y, width, false, color);

    const int32_t count_width = Text_GetWidth(count.c_str());

    Text_TextLine(&window, count.c_str(), width - 8 - count_width, text_y, count_width + 2, false, color);
}

static void CycleFilter_BuildButtons() {
    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t row_height = Checklist_GetRowHeight();
    const int32_t width = GameManager_CycleFilterPanel.bounds.lrx - GameManager_CycleFilterPanel.bounds.ulx + 1;
    const int32_t ulx = GameManager_CycleFilterPanel.bounds.ulx;
    const auto font = Text_GetFont();
    int32_t y = GameManager_CycleFilterPanel.bounds.uly;

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t row = 0; row < CYCLE_CATEGORY_COUNT; ++row) {
        std::vector<uint8_t> image;
        Button* const button = new (std::nothrow) Button(ulx, y, width, row_height);

        delete GameManager_CycleFilterPanel.buttons[row];
        GameManager_CycleFilterPanel.buttons[row] = nullptr;

        y += row_height;

        if (button == nullptr) {
            continue;
        }

        CycleFilter_DrawRowImage(image, width, row_height, false, row);
        button->CopyUp(image.data());
        CycleFilter_DrawRowImage(image, width, row_height, true, row);
        button->CopyDown(image.data());

        button->SetFlags(0x20);
        button->SetRValue(CycleFilter_KeyRow + row);
        button->SetPValue(GNW_INPUT_PRESS + CycleFilter_KeyRow + row);
        button->RegisterButton(map->id);
        button->Enable();

        GameManager_CycleFilterPanel.buttons[row] = button;
    }

    Text_SetFont(font);
    win_draw_rect(map->id, &GameManager_CycleFilterPanel.bounds);
}

static void CycleFilter_ClosePanel() {
    if (!GameManager_CycleFilterPanel.open) {
        return;
    }

    GameManager_CycleFilterPanel.open = false;

    for (int32_t row = 0; row < CYCLE_CATEGORY_COUNT; ++row) {
        delete GameManager_CycleFilterPanel.buttons[row];
        GameManager_CycleFilterPanel.buttons[row] = nullptr;
    }

    if (GameManager_DisplayControlsInitialized) {
        GameManager_UpdateDrawBounds();
    }
}

static void CycleFilter_OpenPanel() {
    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    WindowInfo* const cat_btn = WindowManager_GetWindow(WINDOW_CYCLE_CATEGORY_BUTTON);
    const int32_t row_height = Checklist_GetRowHeight();
    const auto font = Text_GetFont();
    int32_t name_width = 0;

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t prefix_width = Text_GetWidth("[*] ");

    for (int32_t row = 0; row < CYCLE_CATEGORY_COUNT; ++row) {
        name_width = std::max(name_width, prefix_width + Text_GetWidth(CycleButtons_GetName(row)));
    }

    const int32_t count_width = Text_GetWidth("999");
    const int32_t width = 8 + name_width + 8 + count_width + 8;

    Text_SetFont(font);

    const int32_t height = CYCLE_CATEGORY_COUNT * row_height;
    int32_t ulx = std::max(map->window.ulx, cat_btn->window.lrx + 2);
    int32_t uly = std::max(map->window.uly, cat_btn->window.uly);

    if (ulx + width - 1 > map->window.lrx) {
        ulx = map->window.lrx - width + 1;
    }

    if (uly + height > map->window.lry) {
        uly = map->window.lry - height;
    }

    GameManager_CycleFilterPanel.bounds = {ulx, uly, ulx + width - 1, uly + height - 1};
    GameManager_CycleFilterPanel.open = true;

    CycleFilter_BuildButtons();
}

static bool CycleFilter_IsPanelOpen() { return GameManager_CycleFilterPanel.open; }

static bool CycleFilter_IsMouseOverPanel(int32_t x, int32_t y) {
    if (!GameManager_CycleFilterPanel.open) {
        return false;
    }

    const Rect& b = GameManager_CycleFilterPanel.bounds;

    return x >= b.ulx && x <= b.lrx && y >= b.uly && y <= b.lry;
}

static void CycleFilter_SelectRow(int32_t row) {
    if (!GameManager_CycleFilterPanel.open || row < 0 || row >= CYCLE_CATEGORY_COUNT) {
        return;
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    if (GameManager_IsShiftKeyPressed || input_is_shift_pressed_at_input()) {
        /* Shift+click: toggle this category in the multi-select mask and keep popup open */
        CycleButtons_ToggleCategoryInMask(row);
        GameManager_UpdateCycleCategoryButton();
        CycleFilter_BuildButtons();

        const uint32_t mask = CycleButtons_GetCategoryMask();
        const auto text = std::format("{}: {}", _(df19), CycleButtons_CountInMask(mask, GameManager_PlayerTeam));
        MessageManager_DrawMessage(text.c_str(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

    } else {
        /* Normal click: select single category and close popup */
        CycleButtons_SetCategoryMask(1u << row);
        GameManager_UpdateCycleCategoryButton();
        CycleFilter_ClosePanel();

        const auto text =
            std::format("{}: {}", CycleButtons_GetName(row), CycleButtons_Count(row, GameManager_PlayerTeam));
        MessageManager_DrawMessage(text.c_str(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
    }
}

void GameManager_MenuClickCycleCategory(int32_t direction) {
    if (!GameManager_IsCycleAllowed()) {
        return;
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    if (direction > 0) {
        if (GameManager_CycleFilterPanel.open) {
            CycleFilter_ClosePanel();
        } else {
            Checklist_ClosePanel();
            CycleFilter_OpenPanel();
        }
        return;
    }

    /* Right-click still quick-steps to the previous single category */
    CycleFilter_ClosePanel();
    const int32_t category = CycleButtons_GetNeighbourCategory(CycleButtons_GetCategory(), direction);

    CycleButtons_SetCategory(category);
    GameManager_UpdateCycleCategoryButton();

    const auto text =
        std::format("{}: {}", CycleButtons_GetName(category), CycleButtons_Count(category, GameManager_PlayerTeam));

    MessageManager_DrawMessage(text.c_str(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

/* Selecting a factory holding a finished unit via the cycle buttons or the Tasks list enters placement mode directly
 * (selecting the stored unit inside the factory so its exit squares blink, as clicking the factory on the map does).
 */
static UnitInfo* GameManager_GetCycleSelectionUnit(UnitInfo* unit, bool* is_blocked_factory_unit = nullptr) {
    if (is_blocked_factory_unit) {
        *is_blocked_factory_unit = false;
    }

    if (unit && unit->team == GameManager_PlayerTeam && (unit->flags & STATIONARY) &&
        FactoryState_IsFactoryType(unit->GetUnitType()) && unit->GetOrder() == ORDER_BUILD &&
        unit->GetOrderState() == ORDER_STATE_UNIT_READY) {
        if (UnitInfo* const built = unit->GetParent();
            built && built->team == unit->team && built->GetOrder() == ORDER_IDLE &&
            built->GetOrderState() == ORDER_STATE_STORE) {
            if (is_blocked_factory_unit) {
                int16_t grid_x = unit->grid_x;
                int16_t grid_y = unit->grid_y;

                *is_blocked_factory_unit =
                    !Access_FindReachableSpot(built->GetUnitType(), built, &grid_x, &grid_y, 1, 1, 0);
            }

            return built;
        }
    }

    return unit;
}

void GameManager_MenuClickCycleUnit(int32_t direction) {
    if (!GameManager_IsCycleAllowed()) {
        return;
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    const uint32_t mask = CycleButtons_GetCategoryMask();
    CycleTarget target;

    if (!CycleButtons_FindTargetInMask(mask, GameManager_PlayerTeam, GameManager_SelectedUnit.Get(), direction,
                                       &target)) {
        const int32_t category = CycleButtons_GetCategory();
        const bool is_single = (mask & (mask - 1u)) == 0;
        MessageManager_DrawMessage(is_single ? CycleButtons_GetEmptyMessage(category) : _(df1a), MESSAGE_BOX_INFO,
                                   MESSAGE_BOX_MODELESS);
        return;
    }

    GameManager_ManagePlayerAction();
    GameManager_DeinitPopupButtons(false);
    GameManager_UpdateDrawBounds();
    GameManager_UpdateMainMapView(MAP_VIEW_CENTER, target.grid_x, target.grid_y);

    /* "3 of 20: Idle builders", the place of the step and the category it is in */
    char place[120];

    SDL_snprintf(place, sizeof(place), _(e29b), target.index, target.count,
                 target.category >= 0 ? CycleButtons_GetName(target.category) : "");

    if (target.unit) {
        bool is_blocked_factory_unit = false;

        GameManager_MenuUnitSelect(GameManager_GetCycleSelectionUnit(target.unit, &is_blocked_factory_unit));

        if (is_blocked_factory_unit) {
            const auto text = std::format("{}\n{}", place, _(c710));

            MessageManager_DrawMessage(text.c_str(), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
        } else {
            MessageManager_DrawMessage(place, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
        }

    } else {
        /* item 261: an enemy out of sight (its square when it fired) or a unit that was destroyed there */
        const bool is_attacker = target.category == CYCLE_CATEGORY_ATTACKERS;
        const auto text = std::format("{}\n{} {:03}-{:03}", place, is_attacker ? _(e268) : _(e269), target.grid_x + 1,
                                      target.grid_y + 1);

        MessageManager_DrawMessage(text.c_str(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
    }

    GameManager_DrawCycleCount(false);
}

/* The end of turn checklist (item 50), see the plan: a small drop-down button left of the End Turn button that opens
 * a list of what is unfinished, with a count per line and a Go click per line that selects and centers on the next
 * unit of that line, the same way the cycle buttons do it. The switch is "end_turn_checklist" (Controls, Panel
 * buttons); "end_turn_confirm" (Displays, Warnings) asks at End Turn when things are unfinished.
 */

/* the lines of the checklist: the categories of the cycle buttons plus the mines that lose production (item 48), in
 * the order of the panel (see taskorder.hpp)
 */
static constexpr int32_t Checklist_RowCount{9};
/* the line that is not a cycle button category */
static constexpr int32_t Checklist_RowWastedProduction{-1};
static constexpr int32_t Checklist_RowKinds[Checklist_RowCount] = {
    CYCLE_CATEGORY_WAITING_BUILDERS,     CYCLE_CATEGORY_IDLE_BUILDERS, CYCLE_CATEGORY_IDLE_SURVEYORS,
    CYCLE_CATEGORY_WAITING_IN_FACTORIES, CYCLE_CATEGORY_MOVES_LEFT,    CYCLE_CATEGORY_IDLE_FACTORIES,
    CYCLE_CATEGORY_SWITCHED_OFF,         CYCLE_CATEGORY_DAMAGED,       Checklist_RowWastedProduction};
static const std::vector<TaskGroup> Checklist_RowGroups{
    TASK_GROUP_UNITS,     TASK_GROUP_UNITS,     TASK_GROUP_UNITS,    TASK_GROUP_UNITS,   TASK_GROUP_UNITS,
    TASK_GROUP_BUILDINGS, TASK_GROUP_BUILDINGS, TASK_GROUP_PROBLEMS, TASK_GROUP_PROBLEMS};

struct ChecklistPanel {
    bool open{false};
    Button* buttons[Checklist_RowCount]{};
    /* the headings of the groups, buttons without a click value for the same reason as the box below */
    Button* headings[TASK_GROUP_COUNT]{};
    /* the lines as they were ordered when the panel opened: a line whose count changes does not move away from the
     * mouse
     */
    std::vector<TaskLine> lines;
    Rect bounds{};
    /* the line clicked last and the small "3 of 9" box right of the panel at the height of that line; the box is a
     * button without a click value, so that it is drawn again after every redraw of the map like the lines are
     */
    int32_t last_row{-1};
    Button* display{nullptr};
    Rect display_bounds{};
    int32_t display_index{0};
    int32_t display_count{0};
    uint32_t display_unit_id{0};
    uint64_t display_time_stamp{0};
};

static struct ChecklistPanel GameManager_ChecklistPanel;
/* the panel of buttons as it is behind the checklist button, to put back when it is switched off */
static std::unique_ptr<Image> GameManager_ChecklistButtonBackground;

static bool Checklist_IsOn() { return ResourceManager_GetSettings()->GetNumericValue("end_turn_checklist", 1) != 0; }

/* the count of the line, and the next unit of the line after \p selected in the order of the unit ids */
static int32_t Checklist_GetCount(int32_t row) {
    switch (Checklist_RowKinds[row]) {
        case Checklist_RowWastedProduction:
            return DrawMap_CountLosingCargoUnits();

        default:
            return CycleButtons_Count(Checklist_RowKinds[row], GameManager_PlayerTeam);
    }
}

static UnitInfo* Checklist_FindUnit(int32_t row, UnitInfo* selected) {
    switch (Checklist_RowKinds[row]) {
        case Checklist_RowWastedProduction:
            return DrawMap_FindLosingCargoUnit(selected);

        default:
            return CycleButtons_FindUnit(Checklist_RowKinds[row], GameManager_PlayerTeam, selected, 1);
    }
}

static const char* Checklist_GetName(int32_t row) {
    switch (Checklist_RowKinds[row]) {
        case Checklist_RowWastedProduction:
            return _(dda4);

        default:
            return CycleButtons_GetName(Checklist_RowKinds[row]);
    }
}

static const char* Checklist_GetEmptyMessage(int32_t row) {
    switch (Checklist_RowKinds[row]) {
        case Checklist_RowWastedProduction:
            return _(dda5);

        default:
            return CycleButtons_GetEmptyMessage(Checklist_RowKinds[row]);
    }
}

/* the number of unfinished things of all lines together, for the "end_turn_confirm" prompt; a factory with nothing
 * to build (item 119) is a hint, not something unfinished
 */
static int32_t Checklist_CountUnfinished() {
    int32_t count = 0;

    for (int32_t row = 0; row < Checklist_RowCount; ++row) {
        if (Checklist_RowKinds[row] != CYCLE_CATEGORY_IDLE_FACTORIES) {
            count += Checklist_GetCount(row);
        }
    }

    return count;
}

/* The pictures of the buttons of the top bar (checklist, Move Units) are made from the blank pictures of the End Turn
 * button: the left and right edges (the bevel) are copied, the middle is repeated for the rest of the width, and a
 * different height is reached by repeating rows (nearest pixel). The pressed picture of End Turn is the one of the red
 * team, taken without its caption.
 */
static constexpr int32_t TopBar_EdgeWidth{6};

void GameManager_DrawTopBarImage(std::vector<uint8_t>& image, int32_t width, int32_t height, bool down) {
    const auto source_image = reinterpret_cast<struct ImageSimpleHeader*>(
        ResourceManager_LoadResource(static_cast<ResourceID>(ENDTRN_U + (down ? 1 : 0))));
    const int32_t source_width = source_image->width;
    const int32_t source_height = source_image->height;
    const uint8_t* source = &source_image->transparent_color;

    /* the red team image of the pressed button has the caption of the game screen once it was drawn */
    if (down && GameManager_EndTurnBlankImage.size() == static_cast<size_t>(source_width) * source_height) {
        source = GameManager_EndTurnBlankImage.data();
    }

    /* the picture is larger in a larger window, and its edge with it */
    const int32_t edge = std::min(static_cast<int32_t>(TopBar_EdgeWidth * WindowManager_GetScale()), source_width / 4);
    const int32_t middle = source_width - 2 * edge;

    image.assign(static_cast<size_t>(width) * height, 0);

    for (int32_t y = 0; y < height; ++y) {
        const int32_t source_y = y * source_height / height;

        for (int32_t x = 0; x < width; ++x) {
            int32_t source_x;

            if (x < edge) {
                source_x = x;

            } else if (x >= width - edge) {
                source_x = source_width - (width - x);

            } else {
                /* the middle part of the picture repeated */
                source_x = edge + (x - edge) % middle;
            }

            image[static_cast<size_t>(y) * width + x] =
                source[static_cast<size_t>(source_y) * source_width + std::clamp(source_x, 0, source_width - 1)];
        }
    }
}

/* creates a button of the top bar the way End Turn is made: its pictures without text and the caption in the same
 * font and color; the flag 0x4 of End Turn only has a meaning for toggle buttons, there is no need for it here
 */
static Button* GameManager_CreateTopBarButton(WindowInfo* window, const char* caption) {
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;
    std::vector<uint8_t> image;
    Button* const button = new (std::nothrow) Button(window->window.ulx, window->window.uly, width, height);

    if (button == nullptr) {
        return nullptr;
    }

    GameManager_DrawTopBarImage(image, width, height, false);
    button->CopyUp(image.data());
    GameManager_DrawTopBarImage(image, width, height, true);
    button->CopyDown(image.data());

    button->SetFlags(0x20);

    const auto font = Text_GetFont();

    /* the small capitals, whose widths give the buttons their places (topbar.hpp) */
    Text_SetFont(GNW_TEXT_FONT_2);
    button->SetCaption(caption, 0, 0, FontColor(0xA0, 0xA2, 0xE6), FontColor(0xA0, 0xA2, 0xE6));
    Text_SetFont(font);

    return button;
}

/* the margin of the captions inside a line */
static constexpr int32_t Checklist_TextMargin{8};

static int32_t Checklist_GetRowHeight() {
    WindowInfo* const end_turn = WindowManager_GetWindow(WINDOW_ENDTURN_BUTTON);

    /* the height of End Turn with the window scale applied like the buttons: 21 pixels unscaled */
    return end_turn->window.lry - end_turn->window.uly + 1;
}

static const char* Checklist_GetGroupName(TaskGroup group) {
    switch (group) {
        case TASK_GROUP_BUILDINGS:
            return _(e2c8);

        case TASK_GROUP_PROBLEMS:
            return _(e2c9);

        default:
            return _(e2c7);
    }
}

/* the headings are about half as high as the lines */
static int32_t Checklist_GetHeadingHeight() { return Checklist_GetRowHeight() / 2 + 1; }

static int32_t Checklist_GetLineHeight(const TaskLine& line) {
    return line.row < 0 ? Checklist_GetHeadingHeight() : Checklist_GetRowHeight();
}

/* the top of the line of the open panel */
static int32_t Checklist_GetRowUly(int32_t row) {
    int32_t uly = GameManager_ChecklistPanel.bounds.uly;

    for (const TaskLine& line : GameManager_ChecklistPanel.lines) {
        if (line.row == row) {
            break;
        }

        uly += Checklist_GetLineHeight(line);
    }

    return uly;
}

/* the 1-based position of \p unit among the units of the line, in the order the line steps through; 0 if the unit is
 * not one of them
 */
static int32_t Checklist_GetIndex(int32_t row, UnitInfo* unit) {
    switch (Checklist_RowKinds[row]) {
        case Checklist_RowWastedProduction:
            return DrawMap_GetLosingCargoIndex(unit);

        default:
            return CycleButtons_GetIndex(Checklist_RowKinds[row], GameManager_PlayerTeam, unit);
    }
}

/* The picture of a line: made like the Tasks button from the pictures of End Turn, with the caption on the left and
 * the count on the right, both drawn into the picture (a button caption is a single text); faded when there is nothing
 * to do. The font is set by the caller.
 */
static void Checklist_DrawRowImage(std::vector<uint8_t>& image, int32_t width, int32_t height, bool down, int32_t row) {
    const int32_t task_count = Checklist_GetCount(row);
    const FontColor color = task_count > 0 ? FontColor(0xA0, 0xA2, 0xE6) : Fonts_FadedColor;
    const std::string count = std::format("{}", task_count);
    const int32_t text_y = (height - Text_GetHeight()) / 2;
    WindowInfo window{};

    GameManager_DrawTopBarImage(image, width, height, down);

    window.buffer = image.data();
    window.width = width;

    Text_TextLine(&window, Checklist_GetName(row), Checklist_TextMargin, text_y, width, false, color);

    const int32_t count_width = Text_GetWidth(count.c_str());

    Text_TextLine(&window, count.c_str(), width - Checklist_TextMargin - count_width, text_y, count_width + 2, false,
                  color);
}

/* the heading of a group: small light letters on black */
static Button* Checklist_CreateHeading(TaskGroup group, int32_t ulx, int32_t uly, int32_t width) {
    const int32_t height = Checklist_GetHeadingHeight();
    std::vector<uint8_t> image(static_cast<size_t>(width) * height, COLOR_BLACK);
    Button* const button = new (std::nothrow) Button(ulx, uly, width, height);

    if (button == nullptr) {
        return nullptr;
    }

    const auto font = Text_GetFont();

    Text_SetFont(GNW_TEXT_FONT_2);
    Text_TextBox(image.data(), width, Checklist_GetGroupName(group), Checklist_TextMargin, 0,
                 width - Checklist_TextMargin, height, 0xA2);
    Text_SetFont(font);

    button->CopyUp(image.data());
    button->CopyDown(image.data());
    button->RegisterButton(WindowManager_GetWindow(WINDOW_MAIN_MAP)->id);
    button->Enable();

    return button;
}

/* creates the buttons of the lines again in the bounds of the panel (the counts change with every click); the click
 * is handled by GameManager_ProcessKey through the key values, not by a callback, as the panel deletes its buttons
 */
static void Checklist_BuildButtons() {
    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t row_height = Checklist_GetRowHeight();
    const int32_t width = GameManager_ChecklistPanel.bounds.lrx - GameManager_ChecklistPanel.bounds.ulx + 1;
    const int32_t ulx = GameManager_ChecklistPanel.bounds.ulx;
    const auto font = Text_GetFont();
    int32_t y = GameManager_ChecklistPanel.bounds.uly;

    Text_SetFont(GNW_TEXT_FONT_5);

    for (const TaskLine& line : GameManager_ChecklistPanel.lines) {
        const int32_t row = line.row;

        if (row < 0) {
            delete GameManager_ChecklistPanel.headings[line.group];
            GameManager_ChecklistPanel.headings[line.group] = Checklist_CreateHeading(line.group, ulx, y, width);

            y += Checklist_GetHeadingHeight();

            continue;
        }

        std::vector<uint8_t> image;
        Button* const button = new (std::nothrow) Button(ulx, y, width, row_height);

        delete GameManager_ChecklistPanel.buttons[row];
        GameManager_ChecklistPanel.buttons[row] = nullptr;

        y += row_height;

        if (button == nullptr) {
            continue;
        }

        Checklist_DrawRowImage(image, width, row_height, false, row);
        button->CopyUp(image.data());
        Checklist_DrawRowImage(image, width, row_height, true, row);
        button->CopyDown(image.data());

        button->SetFlags(0x20);
        button->SetRValue(Checklist_KeyRow + row);
        button->SetPValue(GNW_INPUT_PRESS + Checklist_KeyRow + row);
        button->RegisterButton(map->id);
        button->Enable();

        GameManager_ChecklistPanel.buttons[row] = button;
    }

    Text_SetFont(font);

    win_draw_rect(map->id, &GameManager_ChecklistPanel.bounds);
}

/* removes the position box; the map under it is drawn again */
static void Checklist_ClearDisplay() {
    if (GameManager_ChecklistPanel.display != nullptr) {
        delete GameManager_ChecklistPanel.display;
        GameManager_ChecklistPanel.display = nullptr;

        if (GameManager_DisplayControlsInitialized) {
            GameManager_UpdateDrawBounds();
        }
    }

    GameManager_ChecklistPanel.display_index = 0;
    GameManager_ChecklistPanel.display_count = 0;
    GameManager_ChecklistPanel.display_unit_id = 0;
}

/* The position display "3 of 9" right of the panel at the height of the line clicked last, in the style of the turn
 * counter (black box, font 5, colour 0xA2). It shows while the selected unit belongs to that line. It is a button
 * without a click value in the map window, so every redraw of the map (which paints over the buffer behind it) is
 * followed by the button being drawn again, as for the lines of the panel; nothing has to be drawn per frame.
 */
static void Checklist_UpdateDisplay(bool force) {
    ChecklistPanel& panel = GameManager_ChecklistPanel;
    UnitInfo* const unit = GameManager_SelectedUnit.Get();
    const uint32_t unit_id = unit != nullptr ? unit->GetId() : 0;
    const uint64_t now = timer_get();

    if (!panel.open || panel.last_row < 0) {
        return;
    }

    /* a change of the selected unit is seen at once, a change of the line's contents within half a second */
    if (!force && unit_id == panel.display_unit_id && timer_elapsed_time(panel.display_time_stamp) < 500) {
        return;
    }

    panel.display_unit_id = unit_id;
    panel.display_time_stamp = now;

    const int32_t index = unit != nullptr ? Checklist_GetIndex(panel.last_row, unit) : 0;

    if (index <= 0) {
        Checklist_ClearDisplay();
        panel.display_unit_id = unit_id;
        panel.display_time_stamp = now;

        return;
    }

    const int32_t count = Checklist_GetCount(panel.last_row);

    if (panel.display != nullptr && panel.display_index == index && panel.display_count == count) {
        return;
    }

    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const auto font = Text_GetFont();

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t row_height = Checklist_GetRowHeight();
    char text[40];

    SDL_snprintf(text, sizeof(text), _(ddf7), 999, 999);

    const int32_t width = Text_GetWidth(text) + 10;
    int32_t ulx = panel.bounds.lrx + 3;
    const int32_t uly = Checklist_GetRowUly(panel.last_row);

    /* no room right of the panel: left of it */
    if (ulx + width - 1 > map->window.lrx) {
        ulx = panel.bounds.ulx - 2 - width;
    }

    std::vector<uint8_t> image(static_cast<size_t>(width) * row_height, COLOR_BLACK);

    SDL_snprintf(text, sizeof(text), _(ddf7), index, count);

    Text_TextBox(image.data(), width, text, 0, 0, width, row_height, 0xA2, true);
    Text_SetFont(font);

    if (panel.display == nullptr) {
        panel.display = new (std::nothrow) Button(ulx, uly, width, row_height);

        if (panel.display == nullptr) {
            return;
        }

        panel.display->CopyUp(image.data());
        panel.display->CopyDown(image.data());
        panel.display->RegisterButton(map->id);
        panel.display->Enable();

    } else {
        panel.display->CopyUp(image.data());
        panel.display->CopyDown(image.data());
        panel.display->Disable();
        panel.display->Enable();
    }

    panel.display_bounds = {ulx, uly, ulx + width - 1, uly + row_height - 1};
    panel.display_index = index;
    panel.display_count = count;

    win_draw_rect(map->id, &panel.display_bounds);
}

/* the click on a line of the panel: select and center on the next unit of that line, as the Next cycle button does;
 * the panel stays open for the next click, with the new counts and the position of the unit in the line
 */
static void Checklist_SelectRow(int32_t row) {
    if (!GameManager_ChecklistPanel.open || row < 0 || row >= Checklist_RowCount) {
        return;
    }

    UnitInfo* const unit = Checklist_FindUnit(row, GameManager_SelectedUnit.Get());

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    GameManager_ChecklistPanel.last_row = row;

    if (unit == nullptr) {
        MessageManager_DrawMessage(Checklist_GetEmptyMessage(row), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

    } else {
        bool is_blocked_factory_unit = false;

        GameManager_ManagePlayerAction();
        GameManager_DeinitPopupButtons(false);
        GameManager_UpdateDrawBounds();
        GameManager_UpdateMainMapView(MAP_VIEW_CENTER, unit->grid_x, unit->grid_y);
        GameManager_MenuUnitSelect(GameManager_GetCycleSelectionUnit(unit, &is_blocked_factory_unit));

        if (is_blocked_factory_unit) {
            MessageManager_DrawMessage(_(c710), MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
        }
    }

    Checklist_BuildButtons();
    Checklist_UpdateDisplay(true);
}

/* closes the panel; the map under it is drawn again (a copy taken when the panel opened would be out of date once the
 * map scrolled or units moved)
 */
static void Checklist_ClosePanel() {
    if (!GameManager_ChecklistPanel.open) {
        return;
    }

    GameManager_ChecklistPanel.open = false;
    GameManager_ChecklistPanel.last_row = -1;

    for (int32_t row = 0; row < Checklist_RowCount; ++row) {
        delete GameManager_ChecklistPanel.buttons[row];
        GameManager_ChecklistPanel.buttons[row] = nullptr;
    }

    for (auto& heading : GameManager_ChecklistPanel.headings) {
        delete heading;
        heading = nullptr;
    }

    delete GameManager_ChecklistPanel.display;
    GameManager_ChecklistPanel.display = nullptr;
    GameManager_ChecklistPanel.display_index = 0;
    GameManager_ChecklistPanel.display_count = 0;
    GameManager_ChecklistPanel.display_unit_id = 0;

    if (GameManager_DisplayControlsInitialized) {
        GameManager_UpdateDrawBounds();
    }
}

/* opens the panel with a line per kind of unfinished thing, under the Tasks button */
static void Checklist_OpenPanel() {
    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    WindowInfo* const end_turn = WindowManager_GetWindow(WINDOW_ENDTURN_BUTTON);
    const auto font = Text_GetFont();
    std::vector<int32_t> counts;
    int32_t name_width = 0;

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t row = 0; row < Checklist_RowCount; ++row) {
        name_width = std::max(name_width, Text_GetWidth(Checklist_GetName(row)));
        counts.push_back(Checklist_GetCount(row));
    }

    GameManager_ChecklistPanel.lines = TaskOrder_GetLines(Checklist_RowGroups, counts);

    /* the count column is wide enough for 3 digits, so that the panel keeps its width while the counts change */
    const int32_t count_width = Text_GetWidth("999");
    const int32_t width = 8 + name_width + 8 + count_width + 8;

    Text_SetFont(font);

    /* the lines touch, their bevels separate them; the panel drops down under the Tasks button, its left edge at the
     * button's
     */
    int32_t height = 0;

    for (const TaskLine& line : GameManager_ChecklistPanel.lines) {
        height += Checklist_GetLineHeight(line);
    }

    WindowInfo* const checklist_button = WindowManager_GetWindow(WINDOW_CHECKLIST_BUTTON);
    int32_t ulx = checklist_button->window.ulx;
    int32_t uly = end_turn->window.lry + 2;

    if (ulx + width - 1 > map->window.lrx) {
        ulx = map->window.lrx - width + 1;
    }

    if (ulx < map->window.ulx) {
        ulx = map->window.ulx;
    }

    if (uly + height > map->window.lry) {
        uly = map->window.lry - height;
    }

    GameManager_ChecklistPanel.bounds = {ulx, uly, ulx + width - 1, uly + height - 1};
    GameManager_ChecklistPanel.open = true;
    GameManager_ChecklistPanel.last_row = -1;

    Checklist_BuildButtons();
}

/* Draws the Move Units and Tasks buttons (and the open Tasks panel with its position box) again over the map. They span
 * y 2-22 of the screen, the map window starts at y 18: the map drawn while the buttons did not exist (after a full
 * screen menu, Files, the dialogs of Preferences) paints over their bottom 5 rows in the screen buffer, and the
 * buttons are only drawn again by a screen refresh of their own rectangle. Every refresh of a map rectangle draws the
 * buttons it covers again (GNW_button_refresh), so the map redraw itself is not the problem, the return from the menus
 * is: it is called when the main menu is enabled again.
 */
void GameManager_RedrawTopBarButtons() {
    for (const int32_t index :
         {MENU_GUI_ITEM_MOVE_UNITS_BUTTON, MENU_GUI_ITEM_CHECKLIST_BUTTON, MENU_GUI_ITEM_WATCH_AI_BUTTON,
          MENU_GUI_ITEM_FAST_AI_BUTTON, MENU_GUI_ITEM_BEHAVIOR_BUTTON, MENU_GUI_ITEM_EVENTS_BUTTON}) {
        if (GameManager_MenuItems[index].button != nullptr) {
            WindowInfo* const window = WindowManager_GetWindow(GameManager_MenuItems[index].wid);
            Rect bounds = window->window;

            win_draw_rect(window->id, &bounds);
        }
    }

    if (GameManager_CycleFilterPanel.open) {
        WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);

        win_draw_rect(map->id, &GameManager_CycleFilterPanel.bounds);
    }

    Behavior_RedrawPanel();

    if (GameManager_ChecklistPanel.open) {
        WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);

        win_draw_rect(map->id, &GameManager_ChecklistPanel.bounds);

        if (GameManager_ChecklistPanel.display != nullptr) {
            win_draw_rect(map->id, &GameManager_ChecklistPanel.display_bounds);
        }
    }
}

void Checklist_Toggle() {
    if (GameManager_CycleFilterPanel.open) {
        WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);

        win_draw_rect(map->id, &GameManager_CycleFilterPanel.bounds);
    }

    if (GameManager_ChecklistPanel.open) {
        Checklist_ClosePanel();
        CycleFilter_ClosePanel();

    } else {
        /* the Behavior panel drops down at the same place */
        Behavior_ClosePanel();

        ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
        Checklist_OpenPanel();
    }
}

/* the click on the checklist button of the panel of buttons */
static void GameManager_MenuClickChecklistButton() {
    if (!GameManager_IsCycleAllowed()) {
        return;
    }

    Checklist_Toggle();
}

/* whether the drop-down panel of the checklist is open, for the Escape handling */
static bool Checklist_IsPanelOpen() { return GameManager_ChecklistPanel.open; }

/* the mouse (screen coordinates) is over the open panel */
static bool Checklist_IsMouseOverPanel(int32_t x, int32_t y) {
    const Rect& bounds = GameManager_ChecklistPanel.bounds;
    const Rect& display = GameManager_ChecklistPanel.display_bounds;

    if (!GameManager_ChecklistPanel.open) {
        return false;
    }

    return (x >= bounds.ulx && x <= bounds.lrx && y >= bounds.uly && y <= bounds.lry) ||
           (GameManager_ChecklistPanel.display != nullptr && x >= display.ulx && x <= display.lrx && y >= display.uly &&
            y <= display.lry);
}

/* Creates the checklist button from the menu item; the panel of buttons calls it in its init loop. */
static void Checklist_CreateButton(int32_t index) {
    MenuGuiItem& item = GameManager_MenuItems[index];
    WindowInfo* const window = WindowManager_GetWindow(item.wid);
    WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;

    /* the panel behind the button, taken once per game screen: the buttons are created again while their old
     * pictures are still on the screen, a later copy would hold the button itself
     */
    if (!GameManager_ChecklistButtonBackground) {
        GameManager_ChecklistButtonBackground =
            std::make_unique<Image>(window->window.ulx, window->window.uly, width, height);
        GameManager_ChecklistButtonBackground->Copy(screen);
    }

    delete item.button;

    item.button = GameManager_CreateTopBarButton(window, TopBar_GetCaption(TOP_BAR_TASKS));

    if (item.button == nullptr) {
        return;
    }

    item.button->SetRValue(1000 + item.wid);
    item.button->SetPValue(GNW_INPUT_PRESS + item.wid);
    item.button->RegisterButton(window->id);

    if (!GameManager_IsMainMenuEnabled && GameManager_DisplayControlsInitialized) {
        item.button->Disable();
    }
}

/* the counts of the open Tasks panel are drawn again (item 262: a unit was ignored) */
static void Checklist_RefreshCounts() {
    if (GameManager_ChecklistPanel.open) {
        Checklist_BuildButtons();
    }
}

/* Creates or removes the checklist button when the setting changed; a removed button closes the panel. */
static void Checklist_UpdateButton() {
    if (!GameManager_DisplayControlsInitialized) {
        return;
    }

    MenuGuiItem& item = GameManager_MenuItems[MENU_GUI_ITEM_CHECKLIST_BUTTON];

    if (Checklist_IsOn() && item.button == nullptr) {
        Checklist_CreateButton(MENU_GUI_ITEM_CHECKLIST_BUTTON);

    } else if (!Checklist_IsOn() && item.button != nullptr) {
        Checklist_ClosePanel();
        CycleFilter_ClosePanel();

        WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

        delete item.button;
        item.button = nullptr;

        if (GameManager_ChecklistButtonBackground) {
            Rect bounds = {
                GameManager_ChecklistButtonBackground->GetULX(), GameManager_ChecklistButtonBackground->GetULY(),
                GameManager_ChecklistButtonBackground->GetULX() + GameManager_ChecklistButtonBackground->GetWidth() - 1,
                GameManager_ChecklistButtonBackground->GetULY() + GameManager_ChecklistButtonBackground->GetHeight() -
                    1};

            GameManager_ChecklistButtonBackground->Write(screen);
            win_draw_rect(screen->id, &bounds);
        }
    }
}

/* ---- item 229: the Behavior button and panel ----
 *
 * A button of the top bar right of Tasks opens a panel under it with a line per unit type that has modes (the type's
 * name left, its default mode right, see behaviordefaults.hpp); a click on a line opens a second column right of the
 * panel (left of it where there is no room) with the modes of the type, the default marked as pressed; a click on a
 * mode makes it the default of the player's team for new units of the type. The panel is made like the Tasks panel:
 * lines drawn from the pictures of End Turn, as buttons whose clicks come back as key values (GameManager_ProcessKey).
 */
struct BehaviorPanel {
    bool open{false};
    Button* buttons[BEHAVIOR_KIND_COUNT]{};
    Rect bounds{};
    /* the type whose modes show, -1 for none */
    int32_t kind{-1};
    Button* mode_buttons[BEHAVIOR_MODE_COUNT]{};
    BehaviorMode modes[BEHAVIOR_MODE_COUNT]{};
    int32_t mode_count{0};
    Rect mode_bounds{};
    /* item 273: when it opened (the press that opened it does not close it) */
    uint64_t open_time{0};
};

static struct BehaviorPanel GameManager_BehaviorPanel;
/* the top bar as it is behind the Behavior button, to put back when it is switched off */
static std::unique_ptr<Image> GameManager_BehaviorButtonBackground;

static bool Behavior_IsOn() {
    return BehaviorDefaults_IsAvailable() && ResourceManager_GetSettings()->GetNumericValue("behavior_button", 1) != 0;
}

/* a line of the panel: \p left at the left, \p right at the right (may be empty), in the style of the Tasks lines */
static void Behavior_DrawRowImage(std::vector<uint8_t>& image, int32_t width, int32_t height, bool down,
                                  const char* left, const char* right) {
    const FontColor color(0xA0, 0xA2, 0xE6);
    const int32_t text_y = (height - Text_GetHeight()) / 2;
    WindowInfo window{};

    GameManager_DrawTopBarImage(image, width, height, down);

    window.buffer = image.data();
    window.width = width;

    Text_TextLine(&window, left, Checklist_TextMargin, text_y, width, false, color);

    if (right && right[0]) {
        const int32_t right_width = Text_GetWidth(right);

        Text_TextLine(&window, right, width - Checklist_TextMargin - right_width, text_y, right_width + 2, false,
                      color);
    }
}

static Button* Behavior_MakeRowButton(int32_t ulx, int32_t uly, int32_t width, int32_t height, bool pressed,
                                      const char* left, const char* right, int32_t key) {
    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    std::vector<uint8_t> image;
    Button* const button = new (std::nothrow) Button(ulx, uly, width, height);

    if (button == nullptr) {
        return nullptr;
    }

    Behavior_DrawRowImage(image, width, height, pressed, left, right);
    button->CopyUp(image.data());
    Behavior_DrawRowImage(image, width, height, true, left, right);
    button->CopyDown(image.data());

    button->SetFlags(0x20);
    button->SetRValue(key);
    button->SetPValue(GNW_INPUT_PRESS + key);
    button->RegisterButton(map->id);
    button->Enable();

    return button;
}

static void Behavior_DeleteModeButtons() {
    BehaviorPanel& panel = GameManager_BehaviorPanel;

    for (auto& button : panel.mode_buttons) {
        delete button;
        button = nullptr;
    }

    panel.mode_count = 0;
    panel.mode_bounds = {};
}

/* creates the lines of the panel and, with a type picked, its column of modes */
static void Behavior_BuildButtons() {
    BehaviorPanel& panel = GameManager_BehaviorPanel;
    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    const int32_t row_height = Checklist_GetRowHeight();
    const int32_t width = panel.bounds.lrx - panel.bounds.ulx + 1;
    const auto font = Text_GetFont();

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t kind = 0; kind < BEHAVIOR_KIND_COUNT; ++kind) {
        delete panel.buttons[kind];

        panel.buttons[kind] =
            Behavior_MakeRowButton(panel.bounds.ulx, panel.bounds.uly + kind * row_height, width, row_height,
                                   kind == panel.kind, BehaviorDefaults_GetKindName(static_cast<BehaviorKind>(kind)),
                                   BehaviorDefaults_GetModeName(BehaviorDefaults_GetMode(
                                       GameManager_PlayerTeam, static_cast<BehaviorKind>(kind))),
                                   Behavior_KeyRow + kind);
    }

    Behavior_DeleteModeButtons();

    if (panel.kind >= 0) {
        const BehaviorKind kind = static_cast<BehaviorKind>(panel.kind);
        const BehaviorMode current = BehaviorDefaults_GetMode(GameManager_PlayerTeam, kind);
        int32_t mode_width = 0;

        panel.mode_count = BehaviorDefaults_GetModes(kind, panel.modes);

        for (int32_t index = 0; index < panel.mode_count; ++index) {
            mode_width = std::max(mode_width, Text_GetWidth(BehaviorDefaults_GetModeName(panel.modes[index])));
        }

        mode_width += 2 * Checklist_TextMargin;

        int32_t ulx = panel.bounds.lrx + 3;
        int32_t uly = panel.bounds.uly + panel.kind * row_height;

        /* no room right of the panel: left of it */
        if (ulx + mode_width - 1 > map->window.lrx) {
            ulx = panel.bounds.ulx - 3 - mode_width;
        }

        if (uly + panel.mode_count * row_height - 1 > map->window.lry) {
            uly = map->window.lry - panel.mode_count * row_height + 1;
        }

        for (int32_t index = 0; index < panel.mode_count; ++index) {
            panel.mode_buttons[index] = Behavior_MakeRowButton(
                ulx, uly + index * row_height, mode_width, row_height, panel.modes[index] == current,
                BehaviorDefaults_GetModeName(panel.modes[index]), "", Behavior_KeyMode + index);
        }

        panel.mode_bounds = {ulx, uly, ulx + mode_width - 1, uly + panel.mode_count * row_height - 1};
    }

    Text_SetFont(font);

    win_draw_rect(map->id, &panel.bounds);

    if (panel.mode_count > 0) {
        win_draw_rect(map->id, &panel.mode_bounds);
    }
}

/* closes the panel; the map under it is drawn again */
static void Behavior_ClosePanel() {
    BehaviorPanel& panel = GameManager_BehaviorPanel;

    if (!panel.open) {
        return;
    }

    panel.open = false;
    panel.kind = -1;

    for (auto& button : panel.buttons) {
        delete button;
        button = nullptr;
    }

    Behavior_DeleteModeButtons();

    if (GameManager_DisplayControlsInitialized) {
        GameManager_UpdateDrawBounds();
    }
}

/* opens the panel under the Behavior button, its right edge at the button's when there is no room to the right */
static void Behavior_OpenPanel() {
    BehaviorPanel& panel = GameManager_BehaviorPanel;
    WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
    WindowInfo* const end_turn = WindowManager_GetWindow(WINDOW_ENDTURN_BUTTON);
    WindowInfo* const behavior_button = WindowManager_GetWindow(WINDOW_BEHAVIOR_BUTTON);
    const int32_t row_height = Checklist_GetRowHeight();
    const auto font = Text_GetFont();
    int32_t name_width = 0;
    int32_t mode_width = 0;

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t kind = 0; kind < BEHAVIOR_KIND_COUNT; ++kind) {
        name_width = std::max(name_width, Text_GetWidth(BehaviorDefaults_GetKindName(static_cast<BehaviorKind>(kind))));
    }

    for (int32_t mode = 0; mode < BEHAVIOR_MODE_COUNT; ++mode) {
        mode_width = std::max(mode_width, Text_GetWidth(BehaviorDefaults_GetModeName(static_cast<BehaviorMode>(mode))));
    }

    Text_SetFont(font);

    const int32_t width = Checklist_TextMargin + name_width + 12 + mode_width + Checklist_TextMargin;
    const int32_t height = BEHAVIOR_KIND_COUNT * row_height;
    int32_t ulx = behavior_button->window.ulx;
    int32_t uly = end_turn->window.lry + 2;

    if (ulx + width - 1 > map->window.lrx) {
        ulx = map->window.lrx - width + 1;
    }

    ulx = std::max(ulx, static_cast<int32_t>(map->window.ulx));

    if (uly + height > map->window.lry) {
        uly = map->window.lry - height;
    }

    panel.bounds = {ulx, uly, ulx + width - 1, uly + height - 1};
    panel.open = true;
    panel.kind = -1;
    panel.open_time = timer_get();

    Behavior_BuildButtons();
}

static void Behavior_Toggle() {
    if (GameManager_BehaviorPanel.open) {
        Behavior_ClosePanel();

    } else {
        /* the Tasks panel drops down at the same place */
        Checklist_ClosePanel();
        CycleFilter_ClosePanel();

        ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
        Behavior_OpenPanel();
    }
}

/* the click on a line of the panel: the modes of its type show (a second click hides them) */
static void Behavior_SelectKind(int32_t kind) {
    BehaviorPanel& panel = GameManager_BehaviorPanel;

    if (!panel.open || kind < 0 || kind >= BEHAVIOR_KIND_COUNT) {
        return;
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    if (panel.mode_count > 0) {
        /* the column of modes of the type picked before is drawn over by the map */
        GameManager_UpdateDrawBounds();
    }

    panel.kind = panel.kind == kind ? -1 : kind;

    Behavior_BuildButtons();
}

/* the click on a mode: the default of the type for the player's team */
static void Behavior_SelectMode(int32_t index) {
    BehaviorPanel& panel = GameManager_BehaviorPanel;

    if (!panel.open || panel.kind < 0 || index < 0 || index >= panel.mode_count) {
        return;
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    const BehaviorKind kind = static_cast<BehaviorKind>(panel.kind);

    BehaviorDefaults_SetMode(GameManager_PlayerTeam, kind, panel.modes[index]);

    /* item 234: with Shift the units of the kind the player has now get the mode too */
    if ((SDL_GetModState() & SDL_KMOD_SHIFT) != 0) {
        const int32_t count = BehaviorDefaults_ApplyToAll(GameManager_PlayerTeam, kind);
        char text[200];

        SDL_snprintf(text, sizeof(text), _(e246), BehaviorDefaults_GetKindName(kind), count,
                     BehaviorDefaults_GetModeName(panel.modes[index]));

        MessageManager_DrawMessage(text, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

        if (GameManager_SelectedUnit) {
            GameManager_UpdateInfoDisplay(&*GameManager_SelectedUnit);
        }
    }

    GameManager_UpdateDrawBounds();

    panel.kind = -1;

    Behavior_BuildButtons();
}

static bool Behavior_IsPanelOpen() { return GameManager_BehaviorPanel.open; }

static bool Behavior_IsMouseOverPanel(int32_t x, int32_t y) {
    const BehaviorPanel& panel = GameManager_BehaviorPanel;
    const auto inside = [x, y](const Rect& bounds) {
        return x >= bounds.ulx && x <= bounds.lrx && y >= bounds.uly && y <= bounds.lry;
    };

    return panel.open && (inside(panel.bounds) || (panel.mode_count > 0 && inside(panel.mode_bounds)));
}

/* item 234: the mouse is over the column of modes */
static bool Behavior_IsMouseOverModes(int32_t x, int32_t y) {
    const BehaviorPanel& panel = GameManager_BehaviorPanel;

    return panel.open && panel.mode_count > 0 && x >= panel.mode_bounds.ulx && x <= panel.mode_bounds.lrx &&
           y >= panel.mode_bounds.uly && y <= panel.mode_bounds.lry;
}

/* item 273: the panel opened in the last quarter second, by the press still going on (the button reacts a little
 * outside its window)
 */
static bool Behavior_IsJustOpened() { return timer_elapsed_time(GameManager_BehaviorPanel.open_time) < 250; }

/* item 273: the mouse is over the Behavior button of the top bar */
static bool Behavior_IsMouseOverButton(int32_t x, int32_t y) {
    WindowInfo* const button = WindowManager_GetWindow(WINDOW_BEHAVIOR_BUTTON);

    return button && x >= button->window.ulx && x <= button->window.lrx && y >= button->window.uly &&
           y <= button->window.lry;
}

static void Behavior_RedrawPanel() {
    const BehaviorPanel& panel = GameManager_BehaviorPanel;

    if (panel.open) {
        WindowInfo* const map = WindowManager_GetWindow(WINDOW_MAIN_MAP);
        Rect bounds = panel.bounds;

        win_draw_rect(map->id, &bounds);

        if (panel.mode_count > 0) {
            bounds = panel.mode_bounds;

            win_draw_rect(map->id, &bounds);
        }
    }
}

static void Behavior_CreateButton(int32_t index) {
    MenuGuiItem& item = GameManager_MenuItems[index];
    WindowInfo* const window = WindowManager_GetWindow(item.wid);
    WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;

    /* taken once per game screen, see Checklist_CreateButton */
    if (!GameManager_BehaviorButtonBackground) {
        GameManager_BehaviorButtonBackground =
            std::make_unique<Image>(window->window.ulx, window->window.uly, width, height);
        GameManager_BehaviorButtonBackground->Copy(screen);
    }

    delete item.button;

    item.button = GameManager_CreateTopBarButton(window, TopBar_GetCaption(TOP_BAR_BEHAVIOR));

    if (item.button == nullptr) {
        return;
    }

    item.button->SetRValue(1000 + item.wid);
    item.button->SetPValue(GNW_INPUT_PRESS + item.wid);
    item.button->RegisterButton(window->id);

    if (!GameManager_IsMainMenuEnabled && GameManager_DisplayControlsInitialized) {
        item.button->Disable();
    }
}

/* Creates or removes the Behavior button when the setting changed; a removed button closes the panel. */
static void Behavior_UpdateButton() {
    if (!GameManager_DisplayControlsInitialized) {
        return;
    }

    MenuGuiItem& item = GameManager_MenuItems[MENU_GUI_ITEM_BEHAVIOR_BUTTON];

    if (Behavior_IsOn() && item.button == nullptr) {
        Behavior_CreateButton(MENU_GUI_ITEM_BEHAVIOR_BUTTON);

    } else if (!Behavior_IsOn() && item.button != nullptr) {
        Behavior_ClosePanel();

        WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

        delete item.button;
        item.button = nullptr;

        if (GameManager_BehaviorButtonBackground) {
            Rect bounds = {
                GameManager_BehaviorButtonBackground->GetULX(), GameManager_BehaviorButtonBackground->GetULY(),
                GameManager_BehaviorButtonBackground->GetULX() + GameManager_BehaviorButtonBackground->GetWidth() - 1,
                GameManager_BehaviorButtonBackground->GetULY() + GameManager_BehaviorButtonBackground->GetHeight() - 1};

            GameManager_BehaviorButtonBackground->Write(screen);
            win_draw_rect(screen->id, &bounds);
        }
    }
}

/* The Move Units button (item 43): a button left of the checklist button that continues the paths of the player's units
 * that ran out of movement, "Done" does the same for the selected unit. It only moves, End Turn stays separate. The
 * switch is "move_units_button" (Controls, Panel buttons); the button is not there in network games.
 */
static std::unique_ptr<Image> GameManager_MoveUnitsButtonBackground;

/* items 200 and 201: what the screen shows where the Watch and the Fast buttons are, see Checklist_CreateButton */
static std::unique_ptr<Image> GameManager_AiButtonBackgrounds[2];

static bool MoveUnits_IsOn() {
    return !Remote_IsNetworkGame && ResourceManager_GetSettings()->GetNumericValue("move_units_button", 1) != 0;
}

/* A unit that stopped because it ran out of movement keeps its order (move or move to attack), its path, and waits in
 * the order state "executing order" (see GroundPath::Execute); with movement points again it can continue.
 */
static bool MoveUnits_CanResume(UnitInfo* unit) {
    if (unit->team != GameManager_PlayerTeam || unit->hits == 0) {
        return false;
    }

    /* units stored in another unit are idle in the store state, they have no move order */
    if (unit->GetOrder() != ORDER_MOVE && unit->GetOrder() != ORDER_MOVE_TO_ATTACK) {
        return false;
    }

    if (unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER || unit->path == nullptr || unit->speed <= 0 ||
        unit->GetUnitList()) {
        return false;
    }

    return unit->path->GetEndX() != unit->grid_x || unit->path->GetEndY() != unit->grid_y;
}

static int32_t MoveUnits_ForEachResumable(SmartList<UnitInfo>& list, bool resume) {
    int32_t count = 0;

    for (auto it = list.Begin(), it_end = list.End(); it != it_end; ++it) {
        UnitInfo* const unit = it->Get();

        if (MoveUnits_CanResume(unit)) {
            if (!resume || UnitsManager_ResumePath(unit)) {
                ++count;
            }
        }
    }

    return count;
}

/* Item 79: with "queued_moves_time" 0 (Controls, Moves: "Other units move at" Start of turn) the queued moves of the
 * player's units go on by themselves at the start of the team's turn, as the Move Units button would move them; with 1
 * (End of turn, the default and the original game) they wait for End Turn, the Move Units button or Done. Auto units
 * have their own options (auto_move_time_*, see autounits.hpp). Once per turn of the team, when the turn has begun and
 * nothing is moving or firing; not in network games, and not right after a load.
 */
static void MoveUnits_ProcessStartOfTurn() {
    const uint16_t team = GameManager_PlayerTeam;

    if (team >= PLAYER_TEAM_MAX || !MoveUnits_StartOfTurnPending[team]) {
        return;
    }

    if (Remote_IsNetworkGame || ResourceManager_GetSettings()->GetNumericValue("queued_moves_time", 1) != 0) {
        MoveUnits_StartOfTurnPending[team] = false;
        return;
    }

    if (GameManager_GameState != GAME_STATE_8_IN_GAME || !GameManager_IsMainMenuEnabled ||
        UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER || UnitsManager_TeamInfo[team].finished_turn ||
        !GameManager_IsActiveTurn(team) || Access_AreTaskEventsPending()) {
        return;
    }

    MoveUnits_StartOfTurnPending[team] = false;

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* const unit = it->Get();

            if (!AutoUnits_IsAuto(unit) && MoveUnits_CanResume(unit)) {
                UnitsManager_ResumePath(unit);
            }
        }
    }
}

static void GameManager_MenuClickMoveUnitsButton() {
    if (!GameManager_IsMainMenuEnabled || GameManager_GameState == GAME_STATE_7_SITE_SELECT ||
        UnitsManager_TeamInfo[GameManager_PlayerTeam].team_type != TEAM_TYPE_PLAYER ||
        UnitsManager_TeamInfo[GameManager_PlayerTeam].finished_turn ||
        (GameManager_PlayMode == PLAY_MODE_TURN_BASED && GameManager_ActiveTurnTeam != GameManager_PlayerTeam)) {
        return;
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    if (Access_AreTaskEventsPending()) {
        MessageManager_DrawMessage(_(dde2), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
        return;
    }

    const int32_t count = MoveUnits_ForEachResumable(UnitsManager_MobileLandSeaUnits, false) +
                          MoveUnits_ForEachResumable(UnitsManager_MobileAirUnits, false);

    if (count == 0) {
        MessageManager_DrawMessage(_(dde0), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
        return;
    }

    const int32_t resumed = MoveUnits_ForEachResumable(UnitsManager_MobileLandSeaUnits, true) +
                            MoveUnits_ForEachResumable(UnitsManager_MobileAirUnits, true);
    char text[80];

    SDL_snprintf(text, sizeof(text), resumed == 1 ? _(dde3) : _(dde1), resumed);
    MessageManager_DrawMessage(text, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

/* Creates the Move Units button from the menu item; the panel of buttons calls it in its init loop. */
static void MoveUnits_CreateButton(int32_t index) {
    MenuGuiItem& item = GameManager_MenuItems[index];
    WindowInfo* const window = WindowManager_GetWindow(item.wid);
    WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;

    /* taken once per game screen, see Checklist_CreateButton */
    if (!GameManager_MoveUnitsButtonBackground) {
        GameManager_MoveUnitsButtonBackground =
            std::make_unique<Image>(window->window.ulx, window->window.uly, width, height);
        GameManager_MoveUnitsButtonBackground->Copy(screen);
    }

    delete item.button;

    item.button = GameManager_CreateTopBarButton(window, TopBar_GetCaption(TOP_BAR_MOVE));

    if (item.button == nullptr) {
        return;
    }

    item.button->SetRValue(1000 + item.wid);
    item.button->SetPValue(GNW_INPUT_PRESS + item.wid);
    item.button->RegisterButton(window->id);

    if (!GameManager_IsMainMenuEnabled && GameManager_DisplayControlsInitialized) {
        item.button->Disable();
    }
}

/* Items 200 and 201: the Watch and Fast buttons of the top bar, left of Move Units. Watch switches watching the
 * computer players (setting "watch_ai": the slowdown and map centring of "slow_ai_in_view" and "slow_ai_in_scan"), Fast
 * the fast computer turns ("fast_computer_turns", item 66). Both are read on every tick, so a click during a computer
 * turn acts at once. The button is down while its switch is on. Switch "ai_turn_buttons"; not in network games, which
 * have neither.
 */
static bool AiButtons_IsOn() {
    return !Remote_IsNetworkGame && ResourceManager_GetSettings()->GetNumericValue("ai_turn_buttons", 1) != 0;
}

static bool AiButtons_IsWatchOn() { return ResourceManager_GetSettings()->GetNumericValue("watch_ai", 1) != 0; }

static bool AiButtons_IsFastOn() {
    return ResourceManager_GetSettings()->GetNumericValue("fast_computer_turns", 1) != 0;
}

/* A toggle button of the top bar like Survey or Hits: the window system shows the pressed picture as soon as it is
 * clicked, and the pressed picture is the one of Survey in the size of this button with the same colors of the caption,
 * so the switch reads as on.
 */
static Button* GameManager_CreateTopBarToggle(WindowInfo* window, const char* caption, int32_t value) {
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;
    std::vector<uint8_t> image;
    Button* const button = new (std::nothrow) Button(window->window.ulx, window->window.uly, width, height);

    if (button == nullptr) {
        return nullptr;
    }

    GameManager_DrawTopBarImage(image, width, height, false);
    button->CopyUp(image.data());

    {
        const auto source = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(
            static_cast<ResourceID>(GameManager_MenuItems[MENU_GUI_ITEM_SURVEY_BUTTON].gfx + 1)));

        /* the button in the picture, right of it and below it the picture shows the panel */
        constexpr int32_t survey_width{51};
        constexpr int32_t survey_height{15};

        image = ButtonPicture_Stretch(&source->transparent_color, source->width,
                                      std::min<int32_t>(source->width, survey_width),
                                      std::min<int32_t>(source->height, survey_height), width, height);
    }

    button->CopyDown(image.data());

    button->SetFlags(0x21);

    {
        const auto font = Text_GetFont();

        Text_SetFont(GNW_TEXT_FONT_2);
        button->SetCaption(caption, 0, 0, FontColor(0xA0, 0xA2, 0xE6), FontColor(0xA2, 0xA3, 0x24));
        Text_SetFont(font);
    }

    button->SetRValue(value);
    button->SetPValue(value);

    return button;
}

static void AiButtons_CreateButton(int32_t index) {
    MenuGuiItem& item = GameManager_MenuItems[index];
    WindowInfo* const window = WindowManager_GetWindow(item.wid);
    WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    const int32_t width = window->window.lrx - window->window.ulx + 1;
    const int32_t height = window->window.lry - window->window.uly + 1;
    const bool is_watch = index == MENU_GUI_ITEM_WATCH_AI_BUTTON;
    auto& background = GameManager_AiButtonBackgrounds[is_watch ? 0 : 1];

    /* taken once per game screen, see Checklist_CreateButton */
    if (!background) {
        background = std::make_unique<Image>(window->window.ulx, window->window.uly, width, height);
        background->Copy(screen);
    }

    delete item.button;

    const bool on = is_watch ? AiButtons_IsWatchOn() : AiButtons_IsFastOn();

    item.button = GameManager_CreateTopBarToggle(
        window, TopBar_GetCaption(is_watch ? TOP_BAR_WATCH : TOP_BAR_FAST), 1000 + item.wid);

    if (item.button == nullptr) {
        return;
    }

    item.button->RegisterButton(window->id);
    item.button->Enable();
    item.button->SetRestState(on);

    /* GameManager_EnableMainMenu sets the rest state of the menu buttons from this */
    item.disabled = on;

    /* they stay enabled while the main menu is off for the computer turns, they are for those (see
     * GameManager_DisableMainMenu)
     */
}

/* Creates or removes the two buttons when the setting changed, and shows the switches as they are now. */
static void AiButtons_UpdateButtons() {
    if (!GameManager_DisplayControlsInitialized) {
        return;
    }

    for (const int32_t index : {MENU_GUI_ITEM_WATCH_AI_BUTTON, MENU_GUI_ITEM_FAST_AI_BUTTON}) {
        MenuGuiItem& item = GameManager_MenuItems[index];
        auto& background = GameManager_AiButtonBackgrounds[index == MENU_GUI_ITEM_WATCH_AI_BUTTON ? 0 : 1];

        if (AiButtons_IsOn() && item.button == nullptr) {
            AiButtons_CreateButton(index);

        } else if (!AiButtons_IsOn() && item.button != nullptr) {
            WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

            delete item.button;
            item.button = nullptr;

            if (background) {
                Rect bounds = {background->GetULX(), background->GetULY(),
                               background->GetULX() + background->GetWidth() - 1,
                               background->GetULY() + background->GetHeight() - 1};

                background->Write(screen);
                win_draw_rect(screen->id, &bounds);
            }

        } else if (item.button != nullptr) {
            AiButtons_CreateButton(index);
        }
    }
}

/* the button or the key of Watch or Fast: the switch changes and is kept in the settings */
static void AiButtons_Toggle(int32_t index) {
    if (Remote_IsNetworkGame) {
        return;
    }

    const bool is_watch = index == MENU_GUI_ITEM_WATCH_AI_BUTTON;
    const bool on = !(is_watch ? AiButtons_IsWatchOn() : AiButtons_IsFastOn());
    auto settings = ResourceManager_GetSettings();

    settings->SetNumericValue(is_watch ? "watch_ai" : "fast_computer_turns", on ? 1 : 0);
    (void)settings->Save();

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);

    /* a click has already pressed or raised the toggle button; a key press shows the new state the same way */
    GameManager_MenuItems[index].disabled = on;

    if (GameManager_MenuItems[index].button) {
        GameManager_MenuItems[index].button->SetRestState(on);
    }

    MessageManager_DrawMessage(is_watch ? (on ? _(df2b) : _(df2c)) : (on ? _(df2d) : _(df2e)), MESSAGE_BOX_INFO,
                               MESSAGE_BOX_MODELESS);
}

/* The Events button left of End Turn opens and closes the events panel (eventspanel.hpp) at the right edge of the map
 * and is down while the panel is open. It is there while the panel is switched on (setting "events_panel").
 */
static std::unique_ptr<Image> GameManager_EventsButtonBackground;

static void EventsButton_Create() {
    MenuGuiItem& item = GameManager_MenuItems[MENU_GUI_ITEM_EVENTS_BUTTON];
    WindowInfo* const window = WindowManager_GetWindow(item.wid);

    /* taken once per game screen, see Checklist_CreateButton */
    if (!GameManager_EventsButtonBackground) {
        GameManager_EventsButtonBackground = std::make_unique<Image>(
            window->window.ulx, window->window.uly, window->window.lrx - window->window.ulx + 1,
            window->window.lry - window->window.uly + 1);
        GameManager_EventsButtonBackground->Copy(WindowManager_GetWindow(WINDOW_MAIN_WINDOW));
    }

    delete item.button;

    item.button = GameManager_CreateTopBarToggle(window, TopBar_GetCaption(TOP_BAR_EVENTS), 1000 + item.wid);

    if (item.button == nullptr) {
        return;
    }

    item.disabled = EventsPanel_IsOpen();

    item.button->RegisterButton(window->id);
    item.button->Enable();
    item.button->SetRestState(item.disabled);

    if (!GameManager_IsMainMenuEnabled && GameManager_DisplayControlsInitialized) {
        item.button->Disable();
    }
}

/* creates or removes the button when the setting changed */
static void EventsButton_Update() {
    if (!GameManager_DisplayControlsInitialized) {
        return;
    }

    MenuGuiItem& item = GameManager_MenuItems[MENU_GUI_ITEM_EVENTS_BUTTON];

    if (EventsPanel_IsOn() && item.button == nullptr) {
        EventsButton_Create();

    } else if (!EventsPanel_IsOn() && item.button != nullptr) {
        delete item.button;
        item.button = nullptr;

        if (const auto& background = GameManager_EventsButtonBackground) {
            WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
            Rect bounds = {background->GetULX(), background->GetULY(),
                           background->GetULX() + background->GetWidth() - 1,
                           background->GetULY() + background->GetHeight() - 1};

            background->Write(screen);
            win_draw_rect(screen->id, &bounds);
        }
    }
}

/* the button is down while the panel is open, also when the arrow of the panel closed it */
static void EventsButton_ShowState() {
    MenuGuiItem& item = GameManager_MenuItems[MENU_GUI_ITEM_EVENTS_BUTTON];

    if (item.button != nullptr && (item.disabled != 0) != EventsPanel_IsOpen()) {
        item.disabled = EventsPanel_IsOpen();
        item.button->SetRestState(item.disabled);
    }
}

/* the button or the key of the panel */
static void EventsButton_Toggle() {
    MenuGuiItem& item = GameManager_MenuItems[MENU_GUI_ITEM_EVENTS_BUTTON];

    EventsPanel_Toggle();

    if (EventsPanel_IsOn() && EventsPanel_IsOpen()) {
        /* the events panel would only come after these */
        Checklist_ClosePanel();
        CycleFilter_ClosePanel();
        Behavior_ClosePanel();
    }

    /* a click has already pressed or raised the toggle button, also when the panel did not follow */
    if (item.button != nullptr) {
        item.disabled = EventsPanel_IsOpen();
        item.button->SetRestState(item.disabled);
    }
}

/* Creates or removes the Move Units button when the setting changed. */
static void MoveUnits_UpdateButton() {
    if (!GameManager_DisplayControlsInitialized) {
        return;
    }

    MenuGuiItem& item = GameManager_MenuItems[MENU_GUI_ITEM_MOVE_UNITS_BUTTON];

    if (MoveUnits_IsOn() && item.button == nullptr) {
        MoveUnits_CreateButton(MENU_GUI_ITEM_MOVE_UNITS_BUTTON);

    } else if (!MoveUnits_IsOn() && item.button != nullptr) {
        WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

        delete item.button;
        item.button = nullptr;

        if (GameManager_MoveUnitsButtonBackground) {
            Rect bounds = {
                GameManager_MoveUnitsButtonBackground->GetULX(), GameManager_MoveUnitsButtonBackground->GetULY(),
                GameManager_MoveUnitsButtonBackground->GetULX() + GameManager_MoveUnitsButtonBackground->GetWidth() - 1,
                GameManager_MoveUnitsButtonBackground->GetULY() + GameManager_MoveUnitsButtonBackground->GetHeight() -
                    1};

            GameManager_MoveUnitsButtonBackground->Write(screen);
            win_draw_rect(screen->id, &bounds);
        }
    }
}

/* Ends the player's turn the way a click on the End Turn button does, with the optional "end_turn_confirm" prompt
 * (item 50) when the end of turn checklist counts unfinished things. The prompt asks first, before anything of the
 * turn end happens.
 */
static void GameManager_TryEndTurn() {
    if (ResourceManager_GetSettings()->GetNumericValue("end_turn_confirm", 0) != 0) {
        const int32_t unfinished = Checklist_CountUnfinished();

        if (unfinished > 0) {
            char text[80];

            SDL_snprintf(text, sizeof(text), _(dda6), unfinished);

            if (!OKCancelMenu_Menu(text)) {
                return;
            }
        }
    }

    ResourceManager_GetSoundManager().PlaySfx(MBUTT0);
    GameManager_FinishPickedLines();
    GameManager_ResetRenderState();

    if (!GameManager_RefreshOrders(GameManager_PlayerTeam, GameManager_RequestMenuExit)) {
        GameManager_MenuClickEndTurnButton(true);
    }
}

void GameManager_MenuInitButtons(bool mode) {
    WindowInfo* window;
    int32_t r_value;
    int32_t p_value;
    uint32_t flags;
    const auto mission = ResourceManager_GetMissionManager()->GetMission();
    const auto mission_description = mission->GetDescription();

    window = WindowManager_GetWindow(WINDOW_CORNER_FLIC);

    if (mission_description.empty() || Remote_IsNetworkGame) {
        GameManager_MenuItems[MENU_GUI_ITEM_CHAT_BUTTON].gfx = CHAT_OFF;
        GameManager_MenuItems[MENU_GUI_ITEM_CHAT_BUTTON].label = _(ea1a);

    } else {
        GameManager_MenuItems[MENU_GUI_ITEM_CHAT_BUTTON].gfx = GOAL_OFF;
        GameManager_MenuItems[MENU_GUI_ITEM_CHAT_BUTTON].label = _(cdbf);
    }

    if (mode) {
        TopBar_PlaceButtons();
    }

    for (uint32_t i = 0; i < sizeof(GameManager_MenuItems) / sizeof(struct MenuGuiItem); ++i) {
        delete GameManager_MenuItems[i].button;
        GameManager_MenuItems[i].button = nullptr;

        /* the buttons of the top bar belong to the game screen, not to the landing site screen (item 131) */
        if (i == MENU_GUI_ITEM_CHECKLIST_BUTTON) {
            if (mode && Checklist_IsOn()) {
                Checklist_CreateButton(i);
            }

            continue;
        }

        if (i == MENU_GUI_ITEM_MOVE_UNITS_BUTTON) {
            if (mode && MoveUnits_IsOn()) {
                MoveUnits_CreateButton(i);
            }

            continue;
        }

        if (i == MENU_GUI_ITEM_BEHAVIOR_BUTTON) {
            if (mode && Behavior_IsOn()) {
                Behavior_CreateButton(i);
            }

            continue;
        }

        if (i == MENU_GUI_ITEM_EVENTS_BUTTON) {
            if (mode && EventsPanel_IsOn()) {
                EventsButton_Create();
            }

            continue;
        }

        if (i == MENU_GUI_ITEM_WATCH_AI_BUTTON || i == MENU_GUI_ITEM_FAST_AI_BUTTON) {
            if (mode && AiButtons_IsOn()) {
                AiButtons_CreateButton(i);
            }

            continue;
        }

        if (GameManager_IsCycleButtonItem(i)) {
            if (CycleButtons_IsOn()) {
                GameManager_CreateCycleButton(i);
            }

            continue;
        }

        if (i != MENU_GUI_ITEM_ENDTURN_BUTTON || mode) {
            window = WindowManager_GetWindow(GameManager_MenuItems[i].wid);

            GameManager_MenuItems[i].button = new (std::nothrow)
                Button(GameManager_MenuItems[i].gfx, static_cast<ResourceID>(GameManager_MenuItems[i].gfx + 1),
                       window->window.ulx, window->window.uly);
            r_value = 1000 + GameManager_MenuItems[i].wid;
            p_value = r_value;

            flags = 0x20;
            Text_SetFont(GNW_TEXT_FONT_2);

            if (i == MENU_GUI_ITEM_ENDTURN_BUTTON) {
                flags |= 0x4;
                Text_SetFont(GNW_TEXT_FONT_5);
            }

            if (i <= MENU_GUI_ITEM_CHAT_BUTTON) {
                p_value = GNW_INPUT_PRESS + GameManager_MenuItems[i].wid;
            } else {
                flags |= 0x1;
            }

            GameManager_MenuItems[i].button->SetFlags(flags);
            GameManager_MenuItems[i].button->SetRValue(r_value);
            GameManager_MenuItems[i].button->SetPValue(p_value);

            if (GameManager_MenuItems[i].label) {
                if (i == MENU_GUI_ITEM_ENDTURN_BUTTON) {
                    GameManager_MenuItems[i].button->SetCaption(
                        GameManager_MenuItems[i].label, GameManager_MenuItemLabelOffsets[i].x,
                        GameManager_MenuItemLabelOffsets[i].y, FontColor(0xA0, 0xA2, 0xE6),
                        FontColor(0xA0, 0xA2, 0xE6));
                } else {
                    GameManager_MenuItems[i].button->SetCaption(
                        GameManager_MenuItems[i].label, GameManager_MenuItemLabelOffsets[i].x,
                        GameManager_MenuItemLabelOffsets[i].y, FontColor(0xA2, 0xA7, 0xE6),
                        FontColor(0xA2, 0xA3, 0x24));
                }
            }

            GameManager_MenuItems[i].button->RegisterButton(window->id);

            if (i == MENU_GUI_ITEM_ENDTURN_BUTTON) {
                GameManager_MenuItems[i].button->Disable();
            }

            GameManager_MenuItems[i].button->Enable();
        }
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    /* new buttons start with the plain pictures */
    if (GameManager_HeldCircles & GAMEMANAGER_HELD_SURVEY_TOGGLE) {
        GameManager_UpdateSurveyButtonMarks();
    }

    /* the image of the red team without its caption, the first time the captions are drawn */
    {
        auto image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(R_ENDT_D));
        const size_t size = static_cast<size_t>(image->width) * image->height;

        if (GameManager_EndTurnBlankImage.size() != size) {
            GameManager_EndTurnBlankImage.assign(&image->transparent_color, &image->transparent_color + size);
        }

        for (int32_t team = PLAYER_TEAM_LEGACY_COUNT; team < PLAYER_TEAM_ALIEN; ++team) {
            auto& team_image = GameManager_EndTurnTeamImages[team - PLAYER_TEAM_LEGACY_COUNT];
            WindowInfo wininfo;

            team_image = GameManager_EndTurnBlankImage;

            wininfo.id = window->id;
            wininfo.buffer = team_image.data();
            wininfo.window.ulx = 0;
            wininfo.window.uly = 0;
            wininfo.window.lrx = image->width;
            wininfo.window.lry = image->height;
            wininfo.width = image->width;

            const int32_t color = ResourceManager_GetTeamDisplayColor(team);

            Text_TextBox(&wininfo, _(aeb0), 0, 0, image->width, image->height, true, true,
                         FontColor(color, color, 0x3F));
        }
    }

    /* R_ENDT_D, G_ENDT_D, B_ENDT_D and W_ENDT_D */
    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_LEGACY_COUNT; ++i) {
        struct ImageSimpleHeader* image;
        WindowInfo wininfo;
        int32_t color;

        image = reinterpret_cast<struct ImageSimpleHeader*>(
            ResourceManager_LoadResource(static_cast<ResourceID>(R_ENDT_D + i)));

        wininfo.id = window->id;
        wininfo.buffer = &image->transparent_color;
        wininfo.window.ulx = 0;
        wininfo.window.uly = 0;
        wininfo.window.lrx = image->width;
        wininfo.window.lry = image->height;
        wininfo.width = image->width;

        if (i == PLAYER_TEAM_GRAY) {
            color = 0xFF;
        } else {
            color = i + 1;
        }

        Text_TextBox(&wininfo, _(aeb0), 0, 0, image->width, image->height, true, true, FontColor(color, color, 0x3F));
    }
}

void GameManager_MenuDeinitButtons() {
    for (uint32_t i = 0; i < sizeof(GameManager_MenuItems) / sizeof(struct MenuGuiItem); ++i) {
        delete GameManager_MenuItems[i].button;
        GameManager_MenuItems[i].button = nullptr;
    }
}

void GameManager_DrawBuilderUnitStatusMessage(UnitInfo* unit) {
    SmartString string;
    const char* const GameManager_EventStrings_FinishedBuilding[] = {_(1200), _(74d3), _(8c62)};
    const char* const GameManager_EventStrings_FinishedConstruction[] = {_(276c), _(d82e), _(01d0)};

    if (unit->GetUnitType() == BULLDOZR) {
        string.Sprintf(80, _(af4a), unit->build_time);

    } else if (unit->IsHoldingFinishedUnit()) {
        const Unit& base_unit1 = ResourceManager_GetUnit(unit->GetUnitType());
        const Unit& base_unit2 = ResourceManager_GetUnit(unit->GetParent()->GetUnitType());

        if (unit->flags & STATIONARY) {
            string.Sprintf(200, GameManager_EventStrings_FinishedBuilding[base_unit2.GetGender()],
                           base_unit2.GetSingularName().data(), base_unit2.GetSingularName().data());
        } else {
            string.Sprintf(200, GameManager_EventStrings_FinishedConstruction[base_unit1.GetGender()],
                           base_unit2.GetSingularName().data(), base_unit1.GetSingularName().data());
        }

    } else {
        SmartObjectArray<ResourceID> build_list = unit->GetBuildList();

        SDL_assert(build_list.GetCount() > 0);

        if (unit->GetOrder() == ORDER_CANCEL_BUILD || unit->IsBuildSuspended()) {
            string.Sprintf(200, _(cdf8), ResourceManager_GetUnit(*build_list[0]).GetSingularName().data(),
                           unit->build_time);

        } else {
            int32_t turns_to_build;

            unit->GetTurnsToBuild(*build_list[0], unit->GetBuildRate(), &turns_to_build);

            string.Sprintf(200, _(ee24), ResourceManager_GetUnit(*build_list[0]).GetSingularName().data(),
                           turns_to_build);
        }
    }

    MessageManager_DrawMessage(string.GetCStr(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

void GameManager_DrawDisabledUnitStatusMessage(UnitInfo* unit) {
    SmartString string;

    string.Sprintf(200, _(bda4), unit->disabled_turns_remaining);

    MessageManager_DrawMessage(string.GetCStr(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

void GameManager_PlayUnitStatusVoice(UnitInfo* unit) {
    bool is_ammo_low;
    bool is_ammo_depleted;
    bool is_movement_exhausted;
    bool is_damaged;
    bool is_critical;

    int32_t unit_ammo;
    int32_t unit_hits;

    is_ammo_low = false;
    is_ammo_depleted = false;
    is_movement_exhausted = false;
    is_damaged = false;
    is_critical = false;

    ResourceManager_GetSoundManager().PlayVoice(V_START, V_START2, -1);

    unit_ammo = unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO);

    if (unit_ammo) {
        is_ammo_depleted = unit->ammo == 0;
        is_ammo_low = unit->ammo <= (unit_ammo / 4);
    }

    if (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) {
        is_movement_exhausted = unit->speed == 0;
    }

    unit_hits = unit->GetBaseValues()->GetAttribute(ATTRIB_HITS);

    if (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT | STATIONARY)) {
        is_damaged = unit->hits <= (unit_hits / 2);
        is_critical = unit->hits <= (unit_hits / 4);
    }

    if (is_ammo_depleted) {
        ResourceManager_GetSoundManager().PlayVoice(V_M142, V_F142);

    } else if (is_ammo_low) {
        ResourceManager_GetSoundManager().PlayVoice(V_M138, V_F138);
    }

    if (is_movement_exhausted) {
        ResourceManager_GetSoundManager().PlayVoice(V_M145, V_F145);
    }

    if (is_critical) {
        ResourceManager_GetSoundManager().PlayVoice(V_M154, V_F155);

    } else if (is_damaged) {
        ResourceManager_GetSoundManager().PlayVoice(V_M150, V_F151);
    }

    if (!is_ammo_depleted && !is_ammo_low && !is_movement_exhausted && !is_damaged) {
        if (unit->GetUnitType() == SURVEYOR) {
            ResourceManager_GetSoundManager().PlayVoice(V_M191, V_F192);

        } else if (unit->GetOrder() == ORDER_MOVE_TO_ATTACK) {
            ResourceManager_GetSoundManager().PlayVoice(V_M196, V_F198);

        } else if (unit->IsOnSentry() && (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT))) {
            ResourceManager_GetSoundManager().PlayVoice(V_M158, V_F158);

        } else if ((unit->GetOrder() == ORDER_AWAIT || unit->GetOrder() == ORDER_MOVE) && unit->GetLayingState() == 2) {
            ResourceManager_GetSoundManager().PlayVoice(V_M181, V_F182);

        } else if ((unit->GetOrder() == ORDER_AWAIT || unit->GetOrder() == ORDER_MOVE) && unit->GetLayingState() == 1) {
            ResourceManager_GetSoundManager().PlayVoice(V_M186, V_F187);

        } else if (unit->GetOrder() == ORDER_CLEAR) {
            ResourceManager_GetSoundManager().PlayVoice(V_M171, V_F171);

        } else if (unit->GetOrder() == ORDER_BUILD) {
            if (unit->GetOrderState() == ORDER_STATE_BUILDING_READY) {
                ResourceManager_GetSoundManager().PlayVoice(V_M162, V_F165);

            } else if (unit->GetOrderState() == ORDER_STATE_UNIT_READY) {
                ResourceManager_GetSoundManager().PlayVoice(V_M166, V_F169);

            } else {
                ResourceManager_GetSoundManager().PlayVoice(V_M284, V_F284);
            }

        } else if (unit->GetUnitType() == RESEARCH && unit->IsSwitchedOn() &&
                   UnitsManager_TeamInfo[unit->team].research_topics[unit->research_topic].turns_to_complete == 0) {
            ResourceManager_GetSoundManager().PlayVoice(V_M093, V_F093);

        } else if (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) {
            ResourceManager_GetSoundManager().PlayVoice(V_M001, V_F004);
        }
    }
}

void GameManager_DrawUnitStatusMessage(UnitInfo* unit) {
    const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

    if (unit->IsDisabled() && unit->team != PLAYER_TEAM_ALIEN) {
        GameManager_DrawDisabledUnitStatusMessage(unit);
    }

    if (mission_category == MISSION_CATEGORY_TRAINING) {
        MessageManager_DrawMessage(ResourceManager_GetUnit(unit->GetUnitType()).GetTutorialDescription().data(),
                                   MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
    }

    if (unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_CLEAR || unit->GetOrder() == ORDER_CANCEL_BUILD ||
        unit->IsBuildSuspended()) {
        GameManager_DrawBuilderUnitStatusMessage(unit);

    } else if (unit->team == GameManager_PlayerTeam && mission_category != MISSION_CATEGORY_TRAINING &&
               ResourceManager_GetSettings()->GetNumericValue("auto_unit_reasons", 1)) {
        /* item 341: what an automatic unit does or waits for */
        const std::string reason = AutoReason_GetMessage(unit);

        if (!reason.empty()) {
            char name[100];

            unit->GetDisplayName(name, sizeof(name));

            MessageManager_DrawMessage((std::string(name) + ": " + reason).c_str(), MESSAGE_BOX_INFO,
                                       MESSAGE_BOX_MODELESS);
        }
    }
}

void GameManager_MenuDeinitDisplayControls() {
    if (GameManager_DisplayControlsInitialized) {
        delete Gamemanager_FlicButton;
        Gamemanager_FlicButton = nullptr;

        /* the click button of the turn overview and the checklist panel belong to this game screen (items 57, 50) */
        GameManager_TurnOverviewClearButton();
        Gamemanager_TurnOverviewShowing = false;
        Gamemanager_TurnOverviewPage = 0;
        EventsPanel_Hide();
        Checklist_ClosePanel();
        CycleFilter_ClosePanel();
        Behavior_ClosePanel();
        GameManager_ChecklistButtonBackground.reset();
        GameManager_MoveUnitsButtonBackground.reset();
        GameManager_BehaviorButtonBackground.reset();
        GameManager_AiButtonBackgrounds[0].reset();
        GameManager_AiButtonBackgrounds[1].reset();
        GameManager_EventsButtonBackground.reset();

        GameManager_MenuDeinitButtons();

        for (uint32_t i = 0; i < sizeof(GameManager_MenuDisplayControls) / sizeof(struct MenuDisplayControl); ++i) {
            delete GameManager_MenuDisplayControls[i].image;
            GameManager_MenuDisplayControls[i].image = nullptr;

            delete GameManager_MenuDisplayControls[i].button;
            GameManager_MenuDisplayControls[i].button = nullptr;
        }

        GameManager_DisplayControlsInitialized = false;
        GameManager_IsMainMenuEnabled = false;
    }
}

void GameManager_SpawnNewUnits(uint16_t team, SmartList<UnitInfo>* units, uint32_t* counts) {
    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        /* a factory an infiltrator disabled does not build on */
        if ((*it).team == team && (*it).build_time && (*it).IsBuildRunning() && !(*it).IsDisabled()) {
            if ((*it).build_time <= (*it).GetBuildRate()) {
                (*it).build_time = 0;

                if ((*it).GetUnitType() != BULLDOZR) {
                    ++counts[(*it).GetConstructedUnitType()];
                }

                (*it).SpawnNewUnit();

            } else {
                (*it).build_time -= (*it).GetBuildRate();
            }
        }
    }
}

char* GameManager_PrependMessageChunk(const char* chunk, char* message) {
    memmove(&message[strlen(chunk)], message, strlen(message) + 1);
    memcpy(message, chunk, strlen(chunk));

    return message;
}

void GameManager_ReportNewUnitsMessage(uint32_t* counts, const std::string& lead_text) {
    const char* const GameManager_EventStrings_NewSingular[] = {_(c64e), _(8d3e), _(9df3)};
    const char* const GameManager_EventStrings_NewPlural[] = {_(5e9c), _(6fe5), _(2488)};
    uint32_t unit_count = 0;
    uint32_t different_type_count = 0;
    bool flag = false;
    char message[3000];
    char chunk[400];

    message[0] = '\0';

    for (int32_t unit_type = UNIT_END - 1; unit_type >= 0; --unit_type) {
        if (counts[unit_type]) {
            if (BuildMenu_GetTurnsToBuild(static_cast<ResourceID>(unit_type), GameManager_PlayerTeam) > 1) {
                flag = true;
            }

            unit_count += counts[unit_type];
            ++different_type_count;

            if (counts[unit_type] > 1) {
                sprintf(chunk,
                        GameManager_EventStrings_NewPlural[ResourceManager_GetUnit(static_cast<ResourceID>(unit_type))
                                                               .GetGender()],
                        counts[unit_type],
                        ResourceManager_GetUnit(static_cast<ResourceID>(unit_type)).GetPluralName().data());

            } else {
                sprintf(chunk,
                        GameManager_EventStrings_NewSingular[ResourceManager_GetUnit(static_cast<ResourceID>(unit_type))
                                                                 .GetGender()],
                        ResourceManager_GetUnit(static_cast<ResourceID>(unit_type)).GetSingularName().data());
            }

            if (different_type_count == 1) {
                Text_AppendUtf8(message, chunk, sizeof(message));

            } else {
                if (different_type_count == 2) {
                    Text_AppendUtf8(chunk, _(e3ee), sizeof(chunk));

                } else {
                    Text_AppendUtf8(chunk, _(0a07), sizeof(chunk));
                }

                SDL_assert(strlen(chunk) + strlen(message) < sizeof(message) + 1);

                GameManager_PrependMessageChunk(chunk, message);
            }
        }
    }

    if (unit_count > 0) {
        message[0] = toupper(message[0]);

        if (unit_count == 1) {
            Text_AppendUtf8(message, _(a8bd), sizeof(message));
            Text_AppendUtf8(message, _(e3cd), sizeof(message));

            if (flag) {
                ResourceManager_GetSoundManager().PlayVoice(V_M215, V_F217);
            }

        } else {
            Text_AppendUtf8(message, _(2cd0), sizeof(message));
            Text_AppendUtf8(message, _(9753), sizeof(message));

            if (flag) {
                ResourceManager_GetSoundManager().PlayVoice(V_M206, V_F207);
            }
        }
    }

    sprintf(chunk, _(9733), GameManager_TurnCounter);

    GameManager_PrependMessageChunk(chunk, message);

    /* the lead in eco-spheres or score changed hands (item 265), what the last turn left unused (item 342) */
    if (!lead_text.empty()) {
        const size_t length = strlen(message);

        if (length > 0 && message[length - 1] != '\n') {
            Text_AppendUtf8(message, "\n", sizeof(message));
        }

        Text_AppendUtf8(message, lead_text.c_str(), sizeof(message));

        /* no empty line at the end of the box */
        const size_t end = strlen(message);

        if (end > 0 && message[end - 1] == '\n') {
            message[end - 1] = '\0';
        }
    }

    MessageManager_DrawMessage(message, MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS, false, true);
}

void GameManager_ProgressBuildState(uint16_t team) {
    uint32_t unit_counters[UNIT_END];

    /* the marks of the turn before the last one go (item 114) */
    if (team < ATTACK_MARKER_TEAM_COUNT) {
        AttackMarkers_Teams[team].StartTurn();
    }

    CombatCycle_StartTurn(team);

    /* the line of the events panel between the turns of the others and the own one */
    TurnEvents_StartTurn(team, GameManager_TurnCounter);

    /* the attack history of the auto units of a human team: old attacks go (item 165) */
    AutoHistory_StartTurn(team);

    ResearchMenu_NewTurn(team);

    memset(unit_counters, 0, sizeof(unit_counters));

    GameManager_SpawnNewUnits(team, &UnitsManager_GroundCoverUnits, unit_counters);
    GameManager_SpawnNewUnits(team, &UnitsManager_MobileLandSeaUnits, unit_counters);
    GameManager_SpawnNewUnits(team, &UnitsManager_StationaryUnits, unit_counters);
    GameManager_SpawnNewUnits(team, &UnitsManager_MobileAirUnits, unit_counters);

    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER || GameManager_PlayerTeam == team) {
        GameManager_ReportNewUnitsMessage(
            unit_counters, LeadAlerts_CheckTurnStart(team) + IdleCost_GetMessage(team, GameManager_TurnCounter - 1));
    }

    const auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();

    for (auto it = complexes.Begin(), it_end = complexes.End(); it != it_end; ++it) {
        Access_UpdateResourcesTotal(it->Get());
        GameManager_OptimizeProduction(team, it->Get(), false, true);
    }

    GameManager_GameState = GAME_STATE_8_IN_GAME;
}

void GameManager_DrawProximityZones(int32_t grid_x, int32_t grid_y) {
    const int32_t center_x = grid_x * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2;
    const int32_t center_y = grid_y * GFX_MAP_TILE_SIZE + GFX_MAP_TILE_SIZE / 2;
    int32_t ini_proximity_range;
    int32_t ini_exclude_range;
    Rect bounds;

    GameManager_UpdateDrawBounds();

    GameManager_SiteCell = Point(grid_x, grid_y);
    GameManager_SiteExclusionRadius = 0;
    GameManager_SiteProximityRadius = 0;

    ini_proximity_range = ResourceManager_GetSettings()->GetNumericValue("proximity_range");
    ini_exclude_range = ResourceManager_GetSettings()->GetNumericValue("exclude_range");

    for (int32_t proximity_range = 1; proximity_range <= ini_proximity_range; ++proximity_range) {
        GameManager_SiteProximityRadius = proximity_range;

        if (GameManager_SiteExclusionRadius < ini_exclude_range) {
            ++GameManager_SiteExclusionRadius;
        }

        bounds.ulx = center_x - (proximity_range << 6);
        bounds.lrx = center_x + (proximity_range << 6);
        bounds.uly = center_y - (proximity_range << 6);
        bounds.lry = center_y + (proximity_range << 6);

        GameManager_AddDrawBounds(&bounds);

        while (!GameManager_ProcessTick(false)) {
            MouseEvent::ProcessInput();
        }
    }
}

Point GameManager_GetMinimapPosition() {
    const double scale = WindowManager_GetScale();
    double map_scale;
    WindowInfo* minimap = WindowManager_GetWindow(WINDOW_MINIMAP);
    Point minimap_position;
    constexpr int32_t minimap_slot_size{112};
    Rect minimap_bounds;
    Point mouse_position{GameManager_MouseX, GameManager_MouseY};
    Point window_offset{ResourceManager_MinimapWindowOffset};

    if (GameManager_DisplayButtonMinimap2x) {
        window_offset.x /= 2;
        window_offset.y /= 2;
    }

    minimap_bounds.ulx = minimap->window.ulx + ResourceManager_MinimapWindowOffset.x;
    minimap_bounds.uly = minimap->window.uly + ResourceManager_MinimapWindowOffset.y;
    minimap_bounds.lrx = minimap_bounds.ulx + ResourceManager_MinimapWindowSize.x + 1;
    minimap_bounds.lry = minimap_bounds.uly + ResourceManager_MinimapWindowSize.y + 1;

    if (Access_IsInsideBounds(&minimap_bounds, &mouse_position)) {
        minimap_position.x = (GameManager_MouseX - minimap->window.ulx - ResourceManager_MinimapWindowOffset.x) / scale;
        minimap_position.y = (GameManager_MouseY - minimap->window.uly - ResourceManager_MinimapWindowOffset.y) / scale;

        if (ResourceManager_MapSize.x >= ResourceManager_MapSize.y) {
            map_scale = ResourceManager_MapSize.x / static_cast<double>(minimap_slot_size);

        } else {
            map_scale = ResourceManager_MapSize.y / static_cast<double>(minimap_slot_size);
        }

        minimap_position.x *= map_scale;
        minimap_position.y *= map_scale;

        minimap_position.x = std::min(ResourceManager_MapSize.x - 1, std::max<int32_t>(0, minimap_position.x));
        minimap_position.y = std::min(ResourceManager_MapSize.y - 1, std::max<int32_t>(0, minimap_position.y));

        if (GameManager_DisplayButtonMinimap2x) {
            minimap_position.x = (minimap_position.x / 2) + GameManager_GridCenterOffset.x;
            minimap_position.y = (minimap_position.y / 2) + GameManager_GridCenterOffset.y;
        }

    } else {
        minimap_position.x = -1;
        minimap_position.y = -1;
    }

    return minimap_position;
}

bool GameManager_IsActiveTurn(uint16_t team) {
    return (GameManager_PlayMode != PLAY_MODE_TURN_BASED || GameManager_ActiveTurnTeam == team);
}

/* Whether the player at this computer gives orders now: the team whose turn it is plays here and its turn goes on; in
 * simultaneous moves until every team has ended the turn.
 */
bool GameManager_IsPlayerTurn() {
    return !(GameManager_GameState == GAME_STATE_9_END_TURN && GameManager_PlayMode != PLAY_MODE_SIMULTANEOUS_MOVES) &&
           UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type == TEAM_TYPE_PLAYER;
}

/* Whether the player gives the unit an order now: in the player's turn, to a unit that takes the player's orders.
 */
bool GameManager_IsPlayerOrderAdmitted(UnitInfo* unit) {
    return GameManager_IsPlayerTurn() && OrderGate_Admit(unit, ORDER_ISSUER_PLAYER, GameManager_PlayerTeam);
}

/* Whether the unit's popup opens, by the mouse or by its keys: for a unit that the player gives an order now, but not
 * for a group on the move, nor for a builder that chooses a site or waits on the site of the building it finished. A
 * click on such a unit does not reach its popup either.
 */
bool GameManager_IsPopupAdmitted(UnitInfo* unit) {
    return GameManager_IsPlayerOrderAdmitted(unit) && !Access_IsGroupOrderInterrupted(unit) &&
           (!(unit->flags & MOBILE_LAND_UNIT) ||
            (unit->GetOrderState() != ORDER_STATE_UNIT_READY && unit->GetOrderState() != ORDER_STATE_SELECT_SITE));
}

/* Whether the team ends its turn now: it is the team's turn, and the team has not ended it yet.
 */
bool GameManager_CanEndTurn(uint16_t team) {
    return !UnitsManager_TeamInfo[team].finished_turn && GameManager_IsActiveTurn(team);
}

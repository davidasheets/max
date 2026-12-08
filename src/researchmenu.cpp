/* Copyright (c) 2022 M.A.X. Port Team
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

#include "researchmenu.hpp"

#include <algorithm>
#include <cmath>

#include "cursor.hpp"
#include "drawmap.hpp"
#include "game_manager.hpp"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "remote.hpp"
#include "reportstats.hpp"
#include "researchbalance.hpp"
#include "researchcost.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "sound_manager.hpp"
#include "text.hpp"
#include "units_manager.hpp"
#include "window.hpp"
#include "window_manager.hpp"

static void ResearchMenu_OnClick_Left(ButtonID bid, intptr_t value);
static void ResearchMenu_OnClick_Right(ButtonID bid, intptr_t value);
static void ResearchMenu_OnClick_Slider(ButtonID bid, intptr_t value);

static void ResearchMenu_OnClick_Done(ButtonID bid, intptr_t value);
static void ResearchMenu_OnClick_Help(ButtonID bid, intptr_t value);
static void ResearchMenu_OnClick_Cancel(ButtonID bid, intptr_t value);

static void ResearchMenu_ApplyUpgrades(uint16_t team, uint8_t research_topic);

/* the keys the checkboxes and the buttons of the screen give (items 141 and 157): the checkbox of topic n gives
 * RESEARCH_KEY_DEFAULT_ON + n when it is checked and RESEARCH_KEY_DEFAULT_OFF + n when it is unchecked
 */
constexpr int32_t RESEARCH_KEY_DEFAULT_ON = 1110;
constexpr int32_t RESEARCH_KEY_DEFAULT_OFF = 1120;
constexpr int32_t RESEARCH_KEY_POINTS_ON = 1130;
constexpr int32_t RESEARCH_KEY_POINTS_OFF = 1131;
constexpr int32_t RESEARCH_KEY_TURNS_ON = 1132;
constexpr int32_t RESEARCH_KEY_TURNS_OFF = 1133;

class ResearchMenu;

class ResearchControl {
    ResearchMenu* research_menu;
    uint8_t topic_index;
    uint16_t topic_value;
    Button* button_upgrade_right;
    Button* button_upgrade_left;
    Button* button_slider;
    Image* image_labs_count_bg;
    Image* image_turns_bg;
    Image* image_labs_slider_bg;
    Image* image_default_bg;
    Button* button_default;

    friend void ResearchMenu_OnClick_Left(ButtonID bid, intptr_t value);
    friend void ResearchMenu_OnClick_Right(ButtonID bid, intptr_t value);
    friend void ResearchMenu_OnClick_Slider(ButtonID bid, intptr_t value);

public:
    ResearchControl();
    ~ResearchControl();

    void Init(ResearchMenu* menu, uint8_t research_topic_index, uint16_t research_topic_value);
    void RefreshScreen(bool redraw);
    void Update(int32_t value);
    void UpdateButtons();
    uint16_t GetValue() const;
    void SetValue(uint16_t value);
    void SetDefault(bool checked, bool redraw);
};

class ResearchMenu : public Window {
    uint16_t team;
    uint16_t free_capacity;
    uint16_t active_research_centers;
    bool exit_loop;

    Button* button_cancel;
    Button* button_done;
    Button* button_help;
    Button* button_points;
    Button* button_turns;

    /* the choices of the screen, stored for the team with Done (items 141 and 157) */
    int32_t default_topic;
    ResearchBalanceMode balance_mode;

    ResearchControl topics[RESEARCH_TOPIC_COUNT];

    friend void ResearchMenu_OnClick_Done(ButtonID bid, intptr_t value);
    friend void ResearchMenu_OnClick_Help(ButtonID bid, intptr_t value);
    friend void ResearchMenu_OnClick_Cancel(ButtonID bid, intptr_t value);

public:
    ResearchMenu(uint16_t team);
    ~ResearchMenu();

    uint16_t GetFreeCapacity() const;
    uint16_t GetTeam() const;
    uint16_t GetActiveResearchersCount() const;
    int32_t GetDefaultTopic() const;
    void UpdateTopics(int32_t difference);
    void Run();

    void ProcessKey(int32_t key);
    void SetDefaultTopic(int32_t topic);
    void SetBalanceMode(ResearchBalanceMode mode, bool spread);
    void Spread();
    void AllocationChangedByHand();
};

const ResourceID ResearchMenu_TopicIcons[] = {I_HRDATK, I_SHOTS, I_RANGE, I_ARMOR, I_HITS, I_SPEED, I_SCAN, I_GOLD};

void ResearchMenu_Menu(UnitInfo* unit) {
    ResearchMenu_RespreadIfPending(unit->team);

    ResearchMenu(unit->team).Run();
}

void ResearchMenu_UpdateResearchProgress(uint16_t team, int32_t research_topic, int32_t allocation) {
    ResearchTopic* topic;
    int32_t topic_factor;
    int32_t turns_to_complete;
    double base;

    topic = &UnitsManager_TeamInfo[team].research_topics[research_topic];

    topic_factor = ResourceManager_GetSettings()->GetNumericValue(menu_research_factor_setting[research_topic]);

    base = (static_cast<double>(topic->research_level) / 10.0) + 1.0;

    turns_to_complete = ((std::pow(base + 0.1, 7.5) * 256.0) / static_cast<double>(topic_factor)) -
                        ((std::pow(base, 7.5) * 256.0) / static_cast<double>(topic_factor));

    topic->allocation += allocation;

    SDL_assert(topic->allocation >= 0);

    if (topic->allocation && topic->turns_to_complete == 0) {
        topic->turns_to_complete = turns_to_complete;
    }

    if (topic->allocation == 0 && topic->turns_to_complete == turns_to_complete) {
        topic->turns_to_complete = 0;
    }
}

/* Items 141 and 157 help the human player of this computer only: the computer players and the other players of a
 * network game are not touched (their centers are counted as the original game does).
 */
static bool ResearchMenu_IsHelped(uint16_t team) {
    return team == GameManager_PlayerTeam && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER;
}

static bool ResearchMenu_IsDefaultTopicOn() {
    return ResourceManager_GetSettings()->GetNumericValue("research_default_topic", 1) != 0;
}

static bool ResearchMenu_AreBalanceButtonsOn() {
    return ResourceManager_GetSettings()->GetNumericValue("research_balance_buttons", 1) != 0;
}

/* the centers of \p team that research a topic and are counted in its allocation: switched on and started (a center
 * that was just switched on is counted when its allocation was added, see \p include)
 */
static std::vector<UnitInfo*> ResearchMenu_GetCenters(uint16_t team, const UnitInfo* include, const UnitInfo* exclude) {
    std::vector<UnitInfo*> centers;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const unit = it->Get();

        if (unit->team == team && unit->GetUnitType() == RESEARCH && unit->GetOrder() == ORDER_POWER_ON &&
            unit != exclude && (unit->GetOrderState() != ORDER_STATE_INIT || unit == include) &&
            unit->research_topic < RESEARCH_TOPIC_COUNT) {
            centers.push_back(unit);
        }
    }

    return centers;
}

/* what the level in progress of each topic still needs, the numbers of the screen's Turns column */
static ResearchBalance_Allocation ResearchMenu_GetTurnsLeft(uint16_t team) {
    ResearchBalance_Allocation turns_left{};

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        const ResearchTopic& topic = UnitsManager_TeamInfo[team].research_topics[i];
        const int32_t factor = ResourceManager_GetSettings()->GetNumericValue(menu_research_factor_setting[i]);

        turns_left[i] = ResearchCost_GetTurnsLeft(topic.research_level, topic.turns_to_complete, factor);
    }

    return turns_left;
}

static ResearchBalance_Allocation ResearchMenu_Spread(uint16_t team, ResearchBalanceMode mode,
                                                      const ResearchBalance_Allocation& current) {
    return mode == RESEARCH_BALANCE_TURNS ? ResearchBalance_Turns(current, ResearchMenu_GetTurnsLeft(team))
                                          : ResearchBalance_Points(current);
}

/* gives a center that has no topic yet the default topic (or the topic being researched most while a spread is on);
 * true if it changed the topic of the center
 */
static bool ResearchMenu_AssignTopic(UnitInfo* unit) {
    const uint8_t topic_before = unit->research_topic;

    if (!ResearchBalance_IsNew(unit->team, unit->GetId())) {
        return false;
    }

    /* the center has no topic yet; once it is switched on it has one, and keeps it when it is switched off and on */
    ResearchBalance_ForgetNew(unit->team, unit->GetId());

    if (!ResearchMenu_IsHelped(unit->team)) {
        return false;
    }

    const int32_t default_topic = ResearchBalance_GetDefaultTopic(unit->team);

    if (ResearchMenu_IsDefaultTopicOn() && default_topic >= 0 && default_topic < RESEARCH_TOPIC_COUNT) {
        unit->research_topic = default_topic;

    } else if (ResearchMenu_AreBalanceButtonsOn() && ResearchBalance_GetMode(unit->team) != RESEARCH_BALANCE_OFF) {
        /* a spread over the topics being researched: the new center joins the topic with most of them */
        int32_t counts[RESEARCH_TOPIC_COUNT] = {};
        int32_t best = -1;

        for (const UnitInfo* center : ResearchMenu_GetCenters(unit->team, nullptr, unit)) {
            ++counts[center->research_topic];
        }

        for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
            if (counts[i] > 0 && (best < 0 || counts[i] > counts[best])) {
                best = i;
            }
        }

        if (best >= 0) {
            unit->research_topic = best;
        }
    }

    return unit->research_topic != topic_before;
}

/* a topic of the team finished a level and the centers are not spread again yet (item 209) */
static bool ResearchMenu_RespreadPending[PLAYER_TEAM_MAX];

/* spreads the centers of the team again while the Points or Turns button is on; true if a center got another topic */
static bool ResearchMenu_RebalanceCenters(uint16_t team, const UnitInfo* include, const UnitInfo* exclude) {
    const ResearchBalanceMode mode = ResearchBalance_GetMode(team);

    if (!ResearchMenu_IsHelped(team) || !ResearchMenu_AreBalanceButtonsOn() || mode == RESEARCH_BALANCE_OFF) {
        return false;
    }

    std::vector<UnitInfo*> centers = ResearchMenu_GetCenters(team, include, exclude);
    ResearchBalance_Allocation current{};

    /* the center that was just switched on is moved first, the others stay where they are as far as they can */
    std::stable_partition(centers.begin(), centers.end(), [include](const UnitInfo* unit) { return unit != include; });

    for (const UnitInfo* unit : centers) {
        ++current[unit->research_topic];
    }

    const ResearchBalance_Allocation target = ResearchMenu_Spread(team, mode, current);
    ResearchBalance_Allocation room = target;
    std::vector<UnitInfo*> movers;

    for (UnitInfo* unit : centers) {
        if (room[unit->research_topic] > 0) {
            --room[unit->research_topic];

        } else {
            movers.push_back(unit);
        }
    }

    size_t next = 0;

    for (int32_t topic = 0; topic < RESEARCH_TOPIC_COUNT && next < movers.size(); ++topic) {
        for (; room[topic] > 0 && next < movers.size(); --room[topic], ++next) {
            UnitInfo* const unit = movers[next];

            ResearchMenu_UpdateResearchProgress(team, unit->research_topic, -1);
            unit->research_topic = topic;
            ResearchMenu_UpdateResearchProgress(team, unit->research_topic, 1);

            unit->RefreshScreen();
        }
    }

    if (next > 0) {
        SDL_Log("Research: team %i spreads its %i research centers again (%s), %i moved.", team + 1,
                static_cast<int32_t>(centers.size()), mode == RESEARCH_BALANCE_TURNS ? "Turns" : "Points",
                static_cast<int32_t>(next));
    }

    return next > 0;
}

/* The allocation of the team goes to the other players as the Done of the screen sends it: the other computers count
 * the centers by the topic they know, the packet sets the allocation of the topics as it is now.
 */
static void ResearchMenu_SendAllocation(uint16_t team) {
    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_09(team);
    }
}

void ResearchMenu_PowerOn(UnitInfo* unit) {
    const bool assigned = ResearchMenu_AssignTopic(unit);

    ResearchMenu_UpdateResearchProgress(unit->team, unit->research_topic, 1);

    if (ResearchMenu_RebalanceCenters(unit->team, unit, nullptr) || assigned) {
        ResearchMenu_SendAllocation(unit->team);
    }
}

void ResearchMenu_PowerOff(UnitInfo* unit) {
    if (ResearchMenu_RebalanceCenters(unit->team, nullptr, unit)) {
        ResearchMenu_SendAllocation(unit->team);
    }
}

void ResearchMenu_ApplyUpgrades(uint16_t team, uint8_t research_topic) {
    uint32_t research_level;
    TeamUnits* team_units;

    research_level = UnitsManager_TeamInfo[team].research_topics[research_topic].research_level;

    team_units = UnitsManager_TeamInfo[team].team_units;

    for (int32_t unit_type = 0; unit_type < UNIT_END; ++unit_type) {
        SmartPointer<UnitValues> unit_values1 = team_units->GetBaseUnitValues(unit_type);
        SmartPointer<UnitValues> unit_values2 =
            new (std::nothrow) UnitValues(*team_units->GetCurrentUnitValues(unit_type));
        uint16_t value1{0};
        uint16_t* value2{nullptr};
        int32_t old_value;
        int32_t new_value;

        switch (research_topic) {
            case RESEARCH_TOPIC_ATTACK: {
                value1 = unit_values1->GetAttribute(ATTRIB_ATTACK);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_ATTACK);
            } break;

            case RESEARCH_TOPIC_SHOTS: {
                value1 = unit_values1->GetAttribute(ATTRIB_ROUNDS);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_ROUNDS);
            } break;

            case RESEARCH_TOPIC_RANGE: {
                value1 = unit_values1->GetAttribute(ATTRIB_RANGE);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_RANGE);
            } break;

            case RESEARCH_TOPIC_ARMOR: {
                value1 = unit_values1->GetAttribute(ATTRIB_ARMOR);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_ARMOR);
            } break;

            case RESEARCH_TOPIC_HITS: {
                value1 = unit_values1->GetAttribute(ATTRIB_HITS);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_HITS);
            } break;

            case RESEARCH_TOPIC_SPEED: {
                value1 = unit_values1->GetAttribute(ATTRIB_SPEED);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_SPEED);
            } break;

            case RESEARCH_TOPIC_SCAN: {
                value1 = unit_values1->GetAttribute(ATTRIB_SCAN);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_SCAN);
            } break;

            case RESEARCH_TOPIC_COST: {
                value1 = unit_values1->GetAttribute(ATTRIB_TURNS);
                value2 = unit_values2->GetAttributeAddress(ATTRIB_TURNS);
            } break;

            default: {
                /* not a research topic, nothing to upgrade */
                return;
            } break;
        }

        if (research_topic == RESEARCH_TOPIC_COST) {
            old_value = (((research_level + 9) / 2) + value1 * 10) / (research_level + 9);
            new_value = (((research_level + 10) / 2) + value1 * 10) / (research_level + 10);

            old_value = std::max(old_value, 1);
            new_value = std::max(new_value, 1);

        } else {
            old_value = ((research_level - 1) * value1) / 10;
            new_value = (research_level * value1) / 10;
        }

        if (research_topic == RESEARCH_TOPIC_HITS || research_topic == RESEARCH_TOPIC_SPEED) {
            old_value = std::min(old_value, UINT16_MAX);
            new_value = std::min(new_value, UINT16_MAX);
        }

        if (new_value != old_value) {
            *value2 += new_value - old_value;

            unit_values2->UpdateVersion();
            unit_values2->MarkAsNotInUse();

            UnitsManager_TeamInfo[team].team_units->SetCurrentUnitValues(unit_type, *unit_values2);

            DrawMap_InvalidateUpgradeMarkers();
        }
    }
}

void ResearchMenu_NewTurn(uint16_t team) {
    ResearchTopic* topic;
    bool level_finished = false;

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        topic = &UnitsManager_TeamInfo[team].research_topics[i];

        if (topic->allocation > 0) {
            topic->turns_to_complete -= topic->allocation;

            if (topic->turns_to_complete <= 0) {
                topic->turns_to_complete = 0;

                ++topic->research_level;
                level_finished = true;

                ResearchMenu_ApplyUpgrades(team, i);

                if (team == GameManager_PlayerTeam) {
                    ResourceManager_GetSoundManager().PlayVoice(V_M093, V_F093);

                    // Refresh research center units to display "Research Complete" text overlay
                    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                         it != it_end; ++it) {
                        UnitInfo* unit = it->Get();
                        if (unit->team == team && unit->GetUnitType() == RESEARCH &&
                            unit->GetOrder() == ORDER_POWER_ON && unit->research_topic == i) {
                            unit->RefreshScreen();
                        }
                    }
                }
            }
        }
    }

    /* the costs of the next level of a topic that finished one are different: the spread is done again, when the
     * player opens the research screen or ends the turn (a center moved onto or off the finished topic would lose its
     * "research complete" text at once)
     */
    if (level_finished) {
        ResearchMenu_RespreadPending[team] = true;
    }
}

void ResearchMenu_RespreadIfPending(uint16_t team) {
    if (team < PLAYER_TEAM_MAX && ResearchMenu_RespreadPending[team]) {
        ResearchMenu_RespreadPending[team] = false;

        if (ResearchMenu_RebalanceCenters(team, nullptr, nullptr)) {
            ResearchMenu_SendAllocation(team);
        }
    }
}

void ResearchMenu_ClearRespreadPending() {
    for (bool& pending : ResearchMenu_RespreadPending) {
        pending = false;
    }
}

int32_t ResearchMenu_CalculateFactor(uint16_t team, int32_t research_topic, ResourceID unit_type) {
    ResearchTopic* topic;
    int32_t result;

    topic = &UnitsManager_TeamInfo[team].research_topics[research_topic];

    if (topic->research_level) {
        SmartPointer<UnitValues> unit_values = UnitsManager_TeamInfo[team].team_units->GetBaseUnitValues(unit_type);
        int32_t value{0};

        switch (research_topic) {
            case RESEARCH_TOPIC_ATTACK: {
                value = unit_values->GetAttribute(ATTRIB_ATTACK);
            } break;

            case RESEARCH_TOPIC_SHOTS: {
                value = unit_values->GetAttribute(ATTRIB_ROUNDS);
            } break;

            case RESEARCH_TOPIC_RANGE: {
                value = unit_values->GetAttribute(ATTRIB_RANGE);
            } break;

            case RESEARCH_TOPIC_ARMOR: {
                value = unit_values->GetAttribute(ATTRIB_ARMOR);
            } break;

            case RESEARCH_TOPIC_HITS: {
                value = unit_values->GetAttribute(ATTRIB_HITS);
            } break;

            case RESEARCH_TOPIC_SPEED: {
                value = unit_values->GetAttribute(ATTRIB_SPEED);
            } break;

            case RESEARCH_TOPIC_SCAN: {
                value = unit_values->GetAttribute(ATTRIB_SCAN);
            } break;

            default: {
                SDL_assert(0);
            } break;
        }

        result = (value * topic->research_level) / 10;

    } else {
        result = 0;
    }

    return result;
}

ResearchControl::ResearchControl()
    : research_menu(nullptr),
      topic_index(-1),
      topic_value(0),
      button_upgrade_right(nullptr),
      button_upgrade_left(nullptr),
      button_slider(nullptr),
      image_labs_count_bg(nullptr),
      image_turns_bg(nullptr),
      image_labs_slider_bg(nullptr),
      image_default_bg(nullptr),
      button_default(nullptr) {}

ResearchControl::~ResearchControl() {
    delete button_upgrade_right;
    delete button_upgrade_left;
    delete button_slider;
    delete image_labs_count_bg;
    delete image_turns_bg;
    delete image_labs_slider_bg;
    delete image_default_bg;
    delete button_default;
}

void ResearchControl::Update(int32_t value) {
    if (value < 0) {
        value = 0;
    }

    if ((value - topic_value) > research_menu->GetFreeCapacity()) {
        value = topic_value + research_menu->GetFreeCapacity();
    }

    if (value != topic_value) {
        int32_t difference;

        difference = topic_value - value;

        topic_value = value;

        RefreshScreen(true);

        research_menu->AllocationChangedByHand();
        research_menu->UpdateTopics(difference);
    }
}

/* the allocation of the screen is set by the Points or Turns button: only the screen's numbers change */
void ResearchControl::SetValue(uint16_t value) {
    if (value != topic_value) {
        topic_value = value;

        RefreshScreen(true);
    }
}

/* the checkbox of the default topic is checked or unchecked; a checked one is named in the middle of the strip under
 * the row, where the numbers of the research details leave room
 */
void ResearchControl::SetDefault(bool checked, bool redraw) {
    if (button_default) {
        WindowInfo window;

        button_default->SetRestState(checked);

        research_menu->FillWindowInfo(&window);

        image_default_bg->Write(&window);

        if (checked) {
            const char* const text = _(dec0);

            Text_SetFont(GNW_TEXT_FONT_5);
            Text_TextLine(&window, text,
                          image_default_bg->GetULX() + (image_default_bg->GetWidth() - Text_GetWidth(text)) / 2,
                          image_default_bg->GetULY(), Text_GetWidth(text) + 2, false);
        }

        if (redraw) {
            image_default_bg->Draw(window.id);
        }
    }
}

void ResearchControl::UpdateButtons() {
    button_upgrade_right->Enable(research_menu->GetFreeCapacity() > 0);
    button_upgrade_left->Enable(topic_value > 0);
}

uint16_t ResearchControl::GetValue() const { return topic_value; }

void ResearchControl::Init(ResearchMenu* menu, uint8_t research_topic_index, uint16_t research_topic_value) {
    WindowInfo window;
    SmartString string;
    int32_t uly_slider;
    uint8_t* icon;
    struct ImageSimpleHeader* image;
    const char* const ResearchMenu_TopicLabels[] = {_(4cd5), _(7382), _(86bc), _(a592),
                                                    _(07f9), _(5857), _(920c), _(dbae)};

    research_menu = menu;
    topic_index = research_topic_index;
    topic_value = research_topic_value;

    uly_slider = topic_index * 28 + 70;

    research_menu->FillWindowInfo(&window);

    /* item 180: shift the topic columns slightly left when the default-topic checkmark column is shown */
    const int32_t col_shift = ResearchMenu_IsDefaultTopicOn() ? 10 : 0;

    button_upgrade_right = new (std::nothrow) Button(UPGRGT_U, UPGRGT_D, 143 - col_shift, uly_slider);
    button_upgrade_right->SetRFunc(&ResearchMenu_OnClick_Right, reinterpret_cast<intptr_t>(this));
    button_upgrade_right->CopyUpDisabled(UPGRGT_X);
    button_upgrade_right->Copy(window.id);
    button_upgrade_right->Enable(research_menu->GetFreeCapacity());
    button_upgrade_right->RegisterButton(window.id);

    button_upgrade_left = new (std::nothrow) Button(UPGLFT_U, UPGLFT_D, 72 - col_shift, uly_slider);
    button_upgrade_left->SetRFunc(&ResearchMenu_OnClick_Left, reinterpret_cast<intptr_t>(this));
    button_upgrade_left->CopyUpDisabled(UPGLFT_X);
    button_upgrade_left->Copy(window.id);
    button_upgrade_left->Enable(topic_value);
    button_upgrade_left->RegisterButton(window.id);

    button_slider = new (std::nothrow) Button(87 - col_shift, uly_slider, 56, 17);
    button_slider->SetPFunc(&ResearchMenu_OnClick_Slider, reinterpret_cast<intptr_t>(this));
    button_slider->RegisterButton(window.id);

    /* item 141: the checkbox right of the Turns column marks the default topic of research centers that are switched
     * on without one; only one topic is checked
     */
    if (ResearchMenu_IsDefaultTopicOn()) {
        button_default = new (std::nothrow) Button(BLDDES_U, BLDDES_D, 337 - col_shift, uly_slider + 2);
        button_default->SetFlags(0x01);
        button_default->SetPValue(RESEARCH_KEY_DEFAULT_ON + topic_index);
        button_default->SetRValue(RESEARCH_KEY_DEFAULT_OFF + topic_index);
        button_default->SetSfx(KCARG0);
        button_default->RegisterButton(window.id);

        image_default_bg = new (std::nothrow) Image(100 - col_shift, uly_slider + 17, 140, 12);
        image_default_bg->Copy(&window);
    }

    image_labs_count_bg = new (std::nothrow) Image(28 - col_shift, uly_slider + 3, 32, 10);
    image_labs_count_bg->Copy(&window);

    image_turns_bg = new (std::nothrow) Image(293 - col_shift, uly_slider + 3, 40, 10);
    image_turns_bg->Copy(&window);

    image_labs_slider_bg = new (std::nothrow) Image(91 - col_shift, uly_slider, 48, 17);
    image_labs_slider_bg->Copy(&window);

    Text_SetFont(GNW_TEXT_FONT_5);

    SetDefault(research_menu->GetDefaultTopic() == topic_index, false);

    Text_TextBox(&window, ResearchMenu_TopicLabels[topic_index], 185 - col_shift, uly_slider, 49, 15, false, true);

    /* item 120: in the strip under the row (the rows are 28 pixels apart, the controls of a row 17 pixels high) the
     * research center turns still needed for the next level and all the turns spent on the topic so far, under the
     * Labs and the Turns columns. The game keeps the level and the turns left, the turns spent follow from the cost of
     * the levels (see researchcost.hpp). The turns to the next level at the allocation are the number in the Turns
     * column, and only the allocation changes with the slider, so the strip is drawn once.
     */
    if (ResourceManager_GetSettings()->GetNumericValue("research_details", 1) != 0) {
        const ResearchTopic& topic_state = UnitsManager_TeamInfo[research_menu->GetTeam()].research_topics[topic_index];
        const int32_t factor =
            ResourceManager_GetSettings()->GetNumericValue(menu_research_factor_setting[topic_index]);
        const int64_t spent =
            ResearchCost_GetTotalSpent(topic_state.research_level, topic_state.turns_to_complete, factor);
        char text[100];

        SDL_snprintf(text, sizeof(text), _(de92),
                     ResearchCost_GetTurnsLeft(topic_state.research_level, topic_state.turns_to_complete, factor));
        Text_TextLine(&window, text, 28 - col_shift, uly_slider + 17, Text_GetWidth(text) + 2, false);

        SDL_snprintf(text, sizeof(text), _(de95), static_cast<int32_t>(std::min<int64_t>(spent, INT32_MAX)));
        Text_TextLine(&window, text, (333 - col_shift) - Text_GetWidth(text), uly_slider + 17, Text_GetWidth(text) + 2,
                      false);
    }

    icon = ResourceManager_LoadResource(ResearchMenu_TopicIcons[topic_index]);
    image = reinterpret_cast<struct ImageSimpleHeader*>(icon);

    WindowManager_DecodeSimpleImage(image, (170 - col_shift) - (image->width / 2), (uly_slider + 7) - (image->height / 2),
                                    true, &window);

    string.Sprintf(10, "+%i%%",
                   UnitsManager_TeamInfo[research_menu->GetTeam()].research_topics[topic_index].research_level * 10);

    Text_Blit(&window.buffer[((278 - col_shift) + (uly_slider + 3) * window.width) - Text_GetWidth(string.GetCStr())],
              string.GetCStr(), 40, window.width, 0xA2);

    RefreshScreen(false);
}

void ResearchControl::RefreshScreen(bool redraw) {
    ResearchTopic* topic;
    WindowInfo window;
    int32_t offset;
    struct ImageSimpleHeader* sprite;

    topic = &UnitsManager_TeamInfo[research_menu->GetTeam()].research_topics[topic_index];

    Text_SetFont(GNW_TEXT_FONT_5);

    research_menu->FillWindowInfo(&window);

    image_labs_count_bg->Write(&window);

    ReportStats_DrawNumber(&window.buffer[window.width * image_labs_count_bg->GetULY() + image_labs_count_bg->GetULX() +
                                          image_labs_count_bg->GetWidth() - 1],
                           topic_value, image_labs_count_bg->GetWidth(), window.width, 0xA2);

    image_turns_bg->Write(&window);

    if (topic_value > 0) {
        int32_t turns;

        ResearchMenu_UpdateResearchProgress(research_menu->GetTeam(), topic_index, 1);

        turns = (topic_value + topic->turns_to_complete - 1) / topic_value;

        ResearchMenu_UpdateResearchProgress(research_menu->GetTeam(), topic_index, -1);

        ReportStats_DrawNumber(&window.buffer[window.width * image_turns_bg->GetULY() + image_turns_bg->GetULX() +
                                              image_turns_bg->GetWidth() - 1],
                               turns, image_turns_bg->GetWidth(), window.width, 0xA2);
    }

    sprite = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(PRFSLIDE));

    offset = image_labs_slider_bg->GetWidth() - sprite->width;

    image_labs_slider_bg->Write(&window);

    if (research_menu->GetActiveResearchersCount()) {
        offset = (offset * topic_value) / research_menu->GetActiveResearchersCount();
    } else {
        offset = 0;
    }

    WindowManager_DecodeSimpleImage(sprite, image_labs_slider_bg->GetULX() + offset, image_labs_slider_bg->GetULY(),
                                    true, &window);

    if (redraw) {
        image_labs_count_bg->Draw(window.id);
        image_turns_bg->Draw(window.id);
        image_labs_slider_bg->Draw(window.id);
    }
}

void ResearchMenu_OnClick_Left(ButtonID bid, intptr_t value) {
    ResearchControl* control;

    control = reinterpret_cast<ResearchControl*>(value);

    control->Update(control->topic_value - 1);
}

void ResearchMenu_OnClick_Right(ButtonID bid, intptr_t value) {
    ResearchControl* control;

    control = reinterpret_cast<ResearchControl*>(value);

    control->Update(control->topic_value + 1);
}

void ResearchMenu_OnClick_Slider(ButtonID bid, intptr_t value) {
    ResearchControl* control;

    control = reinterpret_cast<ResearchControl*>(value);

    if (control->research_menu->GetActiveResearchersCount() > 0) {
        int32_t width;
        int32_t mouse_x;
        int32_t mouse_y;

        width = control->image_labs_slider_bg->GetWidth();

        control->research_menu->GetCursorPosition(mouse_x, mouse_y);

        mouse_x =
            ((mouse_x - control->image_labs_slider_bg->GetULX()) * control->research_menu->GetActiveResearchersCount() +
             width / 2) /
            width;

        control->Update(mouse_x);
    }
}

void ResearchMenu_OnClick_Done(ButtonID bid, intptr_t value) {
    uint16_t research_topics[RESEARCH_TOPIC_COUNT];
    ResearchMenu* control;

    control = reinterpret_cast<ResearchMenu*>(value);

    control->exit_loop = true;

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        research_topics[i] = control->topics[i].GetValue();
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == control->team && (*it).GetUnitType() == RESEARCH && (*it).GetOrder() == ORDER_POWER_ON) {
            if (research_topics[(*it).research_topic] > 0) {
                --research_topics[(*it).research_topic];

            } else {
                int32_t index;

                for (index = 0; index < RESEARCH_TOPIC_COUNT && !research_topics[index]; ++index) {
                }

                if (index == RESEARCH_TOPIC_COUNT) {
                    UnitsManager_SetNewOrder(it->Get(), ORDER_POWER_OFF, ORDER_STATE_INIT);

                } else {
                    ResearchMenu_UpdateResearchProgress(control->team, (*it).research_topic, -1);

                    (*it).research_topic = index;

                    ResearchMenu_UpdateResearchProgress(control->team, (*it).research_topic, 1);

                    --research_topics[index];
                }
            }
        }
    }

    if (ResearchMenu_IsDefaultTopicOn()) {
        ResearchBalance_SetDefaultTopic(control->team, control->default_topic);
    }

    if (ResearchMenu_AreBalanceButtonsOn()) {
        ResearchBalance_SetMode(control->team, control->balance_mode);
    }

    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_09(control->team);
    }
}

void ResearchMenu_OnClick_Help(ButtonID bid, intptr_t value) { HelpMenu_Menu("RESEARCH_SETUP", WINDOW_MAIN_MAP); }

void ResearchMenu_OnClick_Cancel(ButtonID bid, intptr_t value) {
    ResearchMenu* control;

    control = reinterpret_cast<ResearchMenu*>(value);

    control->exit_loop = true;
}

ResearchMenu::ResearchMenu(uint16_t team) : Window(RSRCHPIC, GameManager_GetDialogWindowCenterMode()), team(team) {
    WindowInfo window;
    uint16_t research_topics[RESEARCH_TOPIC_COUNT];

    Cursor_SetCursor(CURSOR_HAND);

    GameManager_DisableMainMenu();

    Add();
    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);

    Text_TextBox(window.buffer, window.width, _(3609), 95, 19, 170, 13, COLOR_GREEN, true);

    Text_SetFont(GNW_TEXT_FONT_1);

    const int32_t col_shift = ResearchMenu_IsDefaultTopicOn() ? 10 : 0;

    Text_TextLine(&window, _(d181), 23 - col_shift, 52, 125, true);
    Text_TextLine(&window, _(e228), 184 - col_shift, 52, 90, true);
    Text_TextLine(&window, _(9892), 282 - col_shift, 52, 60, true);

    Text_SetFont(GNW_TEXT_FONT_5);

    button_cancel = new (std::nothrow) Button(DPTBAYUP, DPTBAYDN, 92, 294);
    button_cancel->Copy(window.id);
    button_cancel->SetCaption(_(74d9));
    button_cancel->SetRFunc(&ResearchMenu_OnClick_Cancel, reinterpret_cast<intptr_t>(this));
    button_cancel->RegisterButton(window.id);

    button_help = new (std::nothrow) Button(DPTHP_UP, DPTHP_DN, 167, 294);
    button_help->SetRFunc(&ResearchMenu_OnClick_Help, reinterpret_cast<intptr_t>(this));
    button_help->RegisterButton(window.id);

    button_done = new (std::nothrow) Button(DPTBAYUP, DPTBAYDN, 194, 294);
    button_done->Copy(window.id);
    button_done->SetCaption(_(0bd5));
    button_done->SetRFunc(&ResearchMenu_OnClick_Done, reinterpret_cast<intptr_t>(this));
    button_done->RegisterButton(window.id);

    free_capacity = 0;
    active_research_centers = 0;
    exit_loop = false;

    /* items 141 and 157: what the team chose last time; the choices are stored with Done */
    default_topic = ResearchBalance_GetDefaultTopic(team);
    balance_mode = ResearchBalance_GetMode(team);
    button_points = nullptr;
    button_turns = nullptr;

    if (ResearchMenu_AreBalanceButtonsOn()) {
        button_points = new (std::nothrow) Button(DPTBAYUP, DPTBAYDN, 14, 13);
        button_points->Copy(window.id);
        button_points->SetCaption(_(debe));
        button_points->SetFlags(0x01);
        button_points->SetPValue(RESEARCH_KEY_POINTS_ON);
        button_points->SetRValue(RESEARCH_KEY_POINTS_OFF);
        button_points->SetSfx(MBUTT0);
        button_points->RegisterButton(window.id);
        button_points->SetRestState(balance_mode == RESEARCH_BALANCE_POINTS);

        button_turns = new (std::nothrow) Button(DPTBAYUP, DPTBAYDN, 276, 13);
        button_turns->Copy(window.id);
        button_turns->SetCaption(_(debf));
        button_turns->SetFlags(0x01);
        button_turns->SetPValue(RESEARCH_KEY_TURNS_ON);
        button_turns->SetRValue(RESEARCH_KEY_TURNS_OFF);
        button_turns->SetSfx(MBUTT0);
        button_turns->RegisterButton(window.id);
        button_turns->SetRestState(balance_mode == RESEARCH_BALANCE_TURNS);

    } else {
        balance_mode = RESEARCH_BALANCE_OFF;
    }

    if (!ResearchMenu_IsDefaultTopicOn()) {
        default_topic = -1;
    }

    memset(research_topics, 0, sizeof(research_topics));

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team && (*it).GetUnitType() == RESEARCH && (*it).GetOrder() == ORDER_POWER_ON) {
            ++active_research_centers;
            ++research_topics[(*it).research_topic];
        }
    }

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        topics[i].Init(this, i, research_topics[i]);
    }

    win_draw(window.id);
}

ResearchMenu::~ResearchMenu() {
    delete button_cancel;
    delete button_help;
    delete button_done;
    delete button_points;
    delete button_turns;

    GameManager_EnableMainMenu(&*GameManager_SelectedUnit);
    GameManager_ProcessTick(true);
}

uint16_t ResearchMenu::GetFreeCapacity() const { return free_capacity; }

uint16_t ResearchMenu::GetTeam() const { return team; }

uint16_t ResearchMenu::GetActiveResearchersCount() const { return active_research_centers; }

int32_t ResearchMenu::GetDefaultTopic() const { return default_topic; }

void ResearchMenu::UpdateTopics(int32_t difference) {
    free_capacity += difference;

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        topics[i].UpdateButtons();
    }
}

/* the checkbox of a topic is checked or unchecked (item 141), the Points or the Turns button is pressed (item 157) */
void ResearchMenu::ProcessKey(int32_t key) {
    if (key >= RESEARCH_KEY_DEFAULT_ON && key < RESEARCH_KEY_DEFAULT_ON + RESEARCH_TOPIC_COUNT) {
        SetDefaultTopic(key - RESEARCH_KEY_DEFAULT_ON);

    } else if (key >= RESEARCH_KEY_DEFAULT_OFF && key < RESEARCH_KEY_DEFAULT_OFF + RESEARCH_TOPIC_COUNT) {
        if (default_topic == key - RESEARCH_KEY_DEFAULT_OFF) {
            SetDefaultTopic(-1);
        }

    } else if (key == RESEARCH_KEY_POINTS_ON) {
        SetBalanceMode(RESEARCH_BALANCE_POINTS, true);

    } else if (key == RESEARCH_KEY_TURNS_ON) {
        SetBalanceMode(RESEARCH_BALANCE_TURNS, true);

    } else if (key == RESEARCH_KEY_POINTS_OFF) {
        if (balance_mode == RESEARCH_BALANCE_POINTS) {
            SetBalanceMode(RESEARCH_BALANCE_OFF, false);
        }

    } else if (key == RESEARCH_KEY_TURNS_OFF) {
        if (balance_mode == RESEARCH_BALANCE_TURNS) {
            SetBalanceMode(RESEARCH_BALANCE_OFF, false);
        }
    }
}

/* only one topic is the default: the checkbox of the one that was checked before is unchecked */
void ResearchMenu::SetDefaultTopic(int32_t topic) {
    default_topic = topic;

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        topics[i].SetDefault(i == topic, true);
    }
}

/* only one of the Points and Turns buttons is on; a button that is switched on spreads the research centers at once */
void ResearchMenu::SetBalanceMode(ResearchBalanceMode mode, bool spread) {
    balance_mode = mode;

    if (button_points) {
        button_points->SetRestState(mode == RESEARCH_BALANCE_POINTS);
    }

    if (button_turns) {
        button_turns->SetRestState(mode == RESEARCH_BALANCE_TURNS);
    }

    if (spread && mode != RESEARCH_BALANCE_OFF) {
        Spread();
    }
}

/* the centers are spread over the topics that have some now, those that are not given a topic (free) too */
void ResearchMenu::Spread() {
    ResearchBalance_Allocation current{};
    int32_t first = -1;

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        current[i] = topics[i].GetValue();

        if (first < 0 && current[i] > 0) {
            first = i;
        }
    }

    if (first < 0) {
        return;
    }

    current[first] += free_capacity;

    const ResearchBalance_Allocation target = ResearchMenu_Spread(team, balance_mode, current);
    int32_t total = 0;

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        topics[i].SetValue(target[i]);
        total += target[i];
    }

    free_capacity = active_research_centers - total;

    for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
        topics[i].UpdateButtons();
    }
}

/* the player moved a slider or pressed an arrow: the allocation is the player's again */
void ResearchMenu::AllocationChangedByHand() {
    if (balance_mode != RESEARCH_BALANCE_OFF) {
        SetBalanceMode(RESEARCH_BALANCE_OFF, false);
    }
}

void ResearchMenu::Run() {
    exit_loop = false;
    int32_t key;

    while (!exit_loop) {
        key = get_input();

        if (GameManager_RequestMenuExit || key == GNW_KB_KEY_ESCAPE) {
            exit_loop = true;
        }

        ProcessKey(key);

        GameManager_ProcessState(true);
    }
}

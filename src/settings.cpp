/* Copyright (c) 2025 M.A.X. Port Team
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

#include "settings.hpp"

#include <SDL3/SDL.h>

#include <fstream>
#include <nlohmann/json-schema.hpp>
#include <nlohmann/json.hpp>

#include "aiteams.hpp"
#include "atomicfile.hpp"
#include "autoplay.hpp"
#include "color.h"
#include "resource_manager.hpp"
#include "utf8.hpp"

using json = nlohmann::ordered_json;
using validator = nlohmann::json_schema::json_validator;

static const std::vector<std::pair<std::string, Settings::SettingDefinition>> setting_defaults = {
    {"debug", {0, "DEBUG"}},
    {"all_visible", {0, "DEBUG"}},
    {"disable_fire", {0, "DEBUG"}},
    {"quick_build", {0, "DEBUG"}},
    {"real_time", {0, "DEBUG"}},
    {"exclude_range", {3, "DEBUG"}},
    {"proximity_range", {14, "DEBUG"}},
    {"log_file_debug", {0, "DEBUG"}},
    {"ai_log_filter", {std::string(""), "DEBUG"}},
    {"ai_log_entry_limit", {65535, "DEBUG"}},
    {"order_log", {0, "DEBUG"}},
    {"timer_mode", {1, "DEBUG"}},
    {"raw_normal_low", {0, "DEBUG"}},
    {"raw_normal_high", {5, "DEBUG"}},
    {"raw_concentrate_low", {13, "DEBUG"}},
    {"raw_concentrate_high", {16, "DEBUG"}},
    {"raw_concentrate_seperation", {23, "DEBUG"}},
    {"raw_concentrate_diffusion", {6, "DEBUG"}},
    {"fuel_normal_low", {2, "DEBUG"}},
    {"fuel_normal_high", {3, "DEBUG"}},
    {"fuel_concentrate_low", {12, "DEBUG"}},
    {"fuel_concentrate_high", {16, "DEBUG"}},
    {"fuel_concentrate_seperation", {24, "DEBUG"}},
    {"fuel_concentrate_diffusion", {5, "DEBUG"}},
    {"gold_normal_low", {0, "DEBUG"}},
    {"gold_normal_high", {0, "DEBUG"}},
    {"gold_concentrate_low", {10, "DEBUG"}},
    {"gold_concentrate_high", {16, "DEBUG"}},
    {"gold_concentrate_seperation", {32, "DEBUG"}},
    {"gold_concentrate_diffusion", {5, "DEBUG"}},
    {"mixed_resource_seperation", {40, "DEBUG"}},
    {"min_resources", {9, "DEBUG"}},
    {"max_resources", {20, "DEBUG"}},
    {"attack_factor", {16, "DEBUG"}},
    {"shots_factor", {16, "DEBUG"}},
    {"range_factor", {8, "DEBUG"}},
    {"armor_factor", {32, "DEBUG"}},
    {"hits_factor", {32, "DEBUG"}},
    {"speed_factor", {16, "DEBUG"}},
    {"scan_factor", {8, "DEBUG"}},
    {"cost_factor", {8, "DEBUG"}},
    {"steal_percent", {30, "DEBUG"}},
    {"disable_percent", {50, "DEBUG"}},
    {"max_percent", {90, "DEBUG"}},
    {"step_percent", {10, "DEBUG"}},
    {"repair_turns", {10, "DEBUG"}},
    {"alien_seperation", {60, "DEBUG"}},
    {"alien_unit_value", {0, "DEBUG"}},
    {"red_team_strategy", {std::string("random"), "DEBUG"}},
    {"green_team_strategy", {std::string("random"), "DEBUG"}},
    {"blue_team_strategy", {std::string("random"), "DEBUG"}},
    {"gray_team_strategy", {std::string("random"), "DEBUG"}},
    {"yellow_team_strategy", {std::string("random"), "DEBUG"}},
    {"orange_team_strategy", {std::string("random"), "DEBUG"}},
    {"purple_team_strategy", {std::string("random"), "DEBUG"}},
    {"indigo_team_strategy", {std::string("random"), "DEBUG"}},
    {"alien_team_strategy", {std::string("random"), "DEBUG"}},
    {"player_name", {std::string("Player 1"), "SETUP"}},
    {"player_clan", {0, "SETUP"}},
    {"intro_movie", {1, "SETUP"}},
    {"music_level", {100, "SETUP"}},
    {"movie_level", {100, "SETUP"}},
    {"fx_sound_level", {100, "SETUP"}},
    {"voice_level", {100, "SETUP"}},
    {"disable_music", {0, "SETUP"}},
    {"disable_fx", {0, "SETUP"}},
    {"disable_voice", {0, "SETUP"}},
    {"disable_movie", {0, "SETUP"}},
    {"auto_save", {1, "SETUP"}},
    {"autosave_backups", {6, "PREFERENCES"}},
    {"game_file_number", {1, "SETUP"}},
    {"demo_turns", {5, "SETUP"}},
    {"enhanced_graphics", {1, "SETUP"}},
    {"last_campaign", {1, "SETUP"}},
    {"language", {std::string("en-US"), "SETUP"}},
    {"voiceover", {std::string("en-US"), "SETUP"}},
    {"game_data", {std::string("."), "SETUP"}},
    {"mouse_wheel_sensitivity", {3, "SETUP"}},
    {"disable_subtitles", {0, "SETUP"}},
    {"subtitle_text_color", {static_cast<int32_t>(0xFFFFFFFF), "SETUP"}},
    {"subtitle_outline_color", {static_cast<int32_t>(0xFF000000), "SETUP"}},
    {"subtitle_bg_color", {0x00000000, "SETUP"}},
    {"complex_grid_overlay", {0, "SETUP"}},
    {"screenshot_format", {std::string("png"), "SETUP"}},
    {"world", {0, "OPTIONS"}},
    {"world_custom", {std::string(""), "OPTIONS"}},
    {"random_map_button", {1, "RANDOM_MAP"}},
    {"random_map_tile_set", {-1, "RANDOM_MAP"}},
    {"random_map_width", {112, "RANDOM_MAP"}},
    {"random_map_height", {112, "RANDOM_MAP"}},
    {"random_map_symmetry", {0, "RANDOM_MAP"}},
    {"random_map_strength", {0, "RANDOM_MAP"}},
    {"random_map_land", {40, "RANDOM_MAP"}},
    {"random_map_border", {0, "RANDOM_MAP"}},
    {"random_map_blobs", {5, "RANDOM_MAP"}},
    {"random_map_rocks", {8, "RANDOM_MAP"}},
    {"map_editor_button", {1, "RANDOM_MAP"}},
    {"ai_loadout_button", {1, "PREFERENCES"}},
    {"map_editor_zoom", {16, "RANDOM_MAP"}},
    {"map_editor_brush", {0, "RANDOM_MAP"}},
    {"map_editor_tool", {0, "RANDOM_MAP"}},
    {"map_editor_size", {1, "RANDOM_MAP"}},
    {"map_editor_coast", {1, "RANDOM_MAP"}},
    {"map_editor_stamp_filter", {0, "RANDOM_MAP"}},
    {"map_editor_stamp_random", {1, "RANDOM_MAP"}},
    {"timer", {180, "OPTIONS"}},
    {"endturn", {45, "OPTIONS"}},
    {"start_gold", {150, "OPTIONS"}},
    {"play_mode", {1, "OPTIONS"}},
    {"victory_type", {0, "OPTIONS"}},
    {"victory_limit", {50, "OPTIONS"}},
    {"opponent", {1, "OPTIONS"}},
    {"raw_resource", {1, "OPTIONS"}},
    {"fuel_resource", {1, "OPTIONS"}},
    {"gold_resource", {1, "OPTIONS"}},
    {"alien_derelicts", {0, "OPTIONS"}},
    {"distant_opponents_percent", {0, "OPTIONS"}},
    {"distant_opponents_ai", {0, "OPTIONS"}},
    {"choose_computer_sites", {0, "OPTIONS"}},
    {"eliminate_units", {0, "OPTIONS"}},
    {"eliminate_turns", {2, "OPTIONS"}},
    {"eliminate_humans", {0, "OPTIONS"}},
    {"repair_upgrades", {0, "OPTIONS"}},
    {"supply_busy_builders", {1, "OPTIONS"}},
    {"target_clearing_bulldozers", {1, "OPTIONS"}},
    {"line_builders_wait", {1, "OPTIONS"}},
    {"transport_builders", {1, "OPTIONS"}},
    {"mining_spare_capacity", {1, "OPTIONS"}},
    {"turrets_abort_attack", {0, "OPTIONS"}},
    {"turrets_target_buildings", {0, "OPTIONS"}},
    {"units_target_buildings", {0, "OPTIONS"}},
    {"building_attack_button", {0, "OPTIONS"}},
    {"auto_transfer", {0, "OPTIONS"}},
    {"auto_transfer_button", {0, "OPTIONS"}},
    {"constructor_roads", {0, "OPTIONS"}},
    {"constructor_platforms", {0, "OPTIONS"}},
    {"constructor_bridges", {0, "OPTIONS"}},
    {"small_mining_station", {0, "OPTIONS"}},
    {"ai_favorite", {0, "OPTIONS"}},
    {"ai_favorite_chance", {50, "OPTIONS"}},
    {"ai_favorite_gold", {60, "OPTIONS"}},
    {"ai_favorite_by_strategy", {0, "OPTIONS"}},
    {"ai_favorite_tank", {1, "OPTIONS"}},
    {"ai_favorite_launcher", {1, "OPTIONS"}},
    {"ai_favorite_assault_gun", {1, "OPTIONS"}},
    {"ai_favorite_bomber", {1, "OPTIONS"}},
    {"ai_favorite_scout", {1, "OPTIONS"}},
    {"ai_repair_upgrades", {1, "OPTIONS"}},
    {"ai_auto_transfer", {0, "OPTIONS"}},
    {"ai_auto_supply", {0, "OPTIONS"}},
    {"constructor_series", {1, "PREFERENCES"}},
    {"original_game", {0, "OPTIONS"}},
    {"auto_bulldozers", {1, "OPTIONS"}},
    {"auto_repair", {1, "OPTIONS"}},
    {"auto_supply", {1, "OPTIONS"}},
    {"auto_scouting", {1, "OPTIONS"}},
    {"surveyor_coverage", {0, "OPTIONS"}},
    {"auto_area_draw", {1, "OPTIONS"}},
    {"turn_overview", {0, "OPTIONS"}},
    {"repair_lost_units", {1, "OPTIONS"}},
    {"safe_save", {1, "OPTIONS"}},
    {"game_record", {1, "OPTIONS"}},
    {"ai_rescout_turns", {0, "OPTIONS"}},
    {"ai_watch_bases", {0, "OPTIONS"}},
    {"ai_watch_spacing", {0, "OPTIONS"}},
    {"ai_watch_risky_path", {0, "OPTIONS"}},
    {"ai_watch_keep", {0, "OPTIONS"}},
    {"ai_watch_single_requests", {0, "OPTIONS"}},
    {"ai_economy_surplus_raw", {0, "AI_ECONOMY"}},
    {"ai_economy_surplus_fuel", {0, "AI_ECONOMY"}},
    {"ai_economy_surplus_gold", {0, "AI_ECONOMY"}},
    {"ai_economy_stockpile", {100, "AI_ECONOMY"}},
    {"ai_economy_factory_divisor", {3, "AI_ECONOMY"}},
    {"ai_economy_factory_turns", {0, "AI_ECONOMY"}},
    {"ai_economy_first", {0, "AI_ECONOMY"}},
    {"ai_economy_min_mines", {0, "AI_ECONOMY"}},
    {"ai_economy_mine_turns", {0, "AI_ECONOMY"}},
    {"ai_economy_max_mines", {0, "AI_ECONOMY"}},
    {"ai_economy_surveyors", {1, "AI_ECONOMY"}},
    {"ai_economy_survey_coordination", {0, "AI_ECONOMY"}},
    {"ai_economy_defense_depth", {1, "AI_ECONOMY"}},
    {"ai_economy_defense_orders", {1, "AI_ECONOMY"}},
    {"ai_economy_builders", {0, "AI_ECONOMY"}},
    {"ai_economy_first_factory", {0, "AI_ECONOMY"}},
    {"ai_economy_mines_per_factory", {0, "AI_ECONOMY"}},
    {"ai_economy_mine_cover", {0, "AI_ECONOMY"}},
    {"ai_economy_material_priority", {0, "AI_ECONOMY"}},
    {"ai_economy_survey_first", {0, "AI_ECONOMY"}},
    {"ai_economy_build_speed", {0, "AI_ECONOMY"}},
    {"ai_economy_early_defense", {0, "AI_ECONOMY"}},
    {"ai_economy_artillery", {0, "AI_ECONOMY"}},
    {"ai_economy_radar_cover", {0, "AI_ECONOMY"}},
    {"ai_economy_ecospheres_early", {0, "AI_ECONOMY"}},
    {"ai_economy_ecosphere_ratio", {0, "AI_ECONOMY"}},
    {"ai_economy_repair_giveup", {0, "AI_ECONOMY"}},
    {"ai_economy_stealth_watch", {0, "AI_ECONOMY"}},
    {"ai_economy_attack_margin", {0, "AI_ECONOMY"}},
    {"ai_economy_attack_gather", {0, "AI_ECONOMY"}},
    {"ai_economy_points_chase", {0, "AI_ECONOMY"}},
    {"ai_economy_ecosphere_cover", {0, "AI_ECONOMY"}},
    {"ai_economy_factory_spare", {0, "AI_ECONOMY"}},
    {"ai_research_attack", {100, "AI_RESEARCH"}},
    {"ai_research_shots", {100, "AI_RESEARCH"}},
    {"ai_research_range", {100, "AI_RESEARCH"}},
    {"ai_research_armor", {100, "AI_RESEARCH"}},
    {"ai_research_hits", {100, "AI_RESEARCH"}},
    {"ai_research_speed", {100, "AI_RESEARCH"}},
    {"ai_research_scan", {100, "AI_RESEARCH"}},
    {"ai_research_cost", {0, "AI_RESEARCH"}},
    {"effects", {1, "PREFERENCES"}},
    {"click_scroll", {1, "PREFERENCES"}},
    {"quick_scroll", {16, "PREFERENCES"}},
    {"fast_movement", {1, "PREFERENCES"}},
    {"follow_unit", {0, "PREFERENCES"}},
    {"auto_select", {0, "PREFERENCES"}},
    {"auto_survey_coordination", {1, "PREFERENCES"}},
    {"enemy_halt", {1, "PREFERENCES"}},
    {"mark_off_buildings", {0, "PREFERENCES"}},
    {"mark_off_generators", {0, "PREFERENCES"}},
    {"mark_rubble", {0, "PREFERENCES"}},
    {"show_rubble_material", {0, "PREFERENCES"}},
    {"flash_rubble_bulldozer", {1, "PREFERENCES"}},
    {"mark_upgradable_buildings", {0, "PREFERENCES"}},
    {"mark_upgradable_units", {0, "PREFERENCES"}},
    {"mark_idle_constructors", {0, "PREFERENCES"}},
    {"mark_idle_engineers", {0, "PREFERENCES"}},
    {"mark_idle_surveyors", {0, "PREFERENCES"}},
    {"mark_in_selected_enemy_range", {1, "PREFERENCES"}},
    {"mark_in_enemy_range", {0, "PREFERENCES"}},
    {"mark_hidden_in_enemy_range", {0, "PREFERENCES"}},
    {"mark_lost_production", {1, "PREFERENCES"}},
    {"mark_full_storage", {1, "PREFERENCES"}},
    {"storage_bar_buildings", {0, "PREFERENCES"}},
    {"storage_bar_units", {0, "PREFERENCES"}},
    {"storage_bar_mining", {3, "PREFERENCES"}},
    {"auto_badge", {1, "PREFERENCES"}},
    {"ignored_badge", {1, "PREFERENCES"}},
    {"sentry_badge", {1, "PREFERENCES"}},
    {"sentry_badge_turret_u", {0, "PREFERENCES"}},
    {"end_turn_checklist", {1, "PREFERENCES"}},
    {"end_turn_confirm", {0, "PREFERENCES"}},
    {"move_units_button", {1, "PREFERENCES"}},
    {"behavior_button", {1, "PREFERENCES"}},
    {"behavior_defaults", {std::string("{}"), "PREFERENCES"}},
    {"build_hotkeys", {std::string("[]"), "PREFERENCES"}},
    {"build_hotkeys_on", {1, "PREFERENCES"}},
    {"build_hotkeys_clear", {0, "PREFERENCES"}},
    {"follow_button", {1, "PREFERENCES"}},
    {"follow_line", {1, "PREFERENCES"}},
    {"factory_rally", {1, "PREFERENCES"}},
    {"rally_line", {1, "PREFERENCES"}},
    {"research_details", {1, "PREFERENCES"}},
    {"research_default_topic", {1, "PREFERENCES"}},
    {"research_balance_buttons", {1, "PREFERENCES"}},
    {"remember_display_buttons", {1, "PREFERENCES"}},
    {"display_buttons", {0, "PREFERENCES"}},
    {"display_zoom", {0, "PREFERENCES"}},
    {"show_other_build_lines", {1, "PREFERENCES"}},
    {"build_line_numbers", {1, "PREFERENCES"}},
    {"path_style", {0, "PREFERENCES"}},
    {"unit_menu_style", {0, "PREFERENCES"}},
    {"show_unit_names", {0, "PREFERENCES"}},
    {"key_reference", {1, "PREFERENCES"}},
    {"fast_computer_turns", {1, "PREFERENCES"}},
    {"fast_own_end_turn", {0, "PREFERENCES"}},
    {"slow_ai_in_view", {1, "PREFERENCES"}},
    {"slow_ai_in_scan", {0, "PREFERENCES"}},
    {"watch_ai", {1, "PREFERENCES"}},
    {"ai_turn_buttons", {1, "PREFERENCES"}},
    {"wheel_scrolls_lists", {1, "PREFERENCES"}},
    {"auto_units_avoid_danger", {1, "PREFERENCES"}},
    {"auto_units_abandon_action", {1, "PREFERENCES"}},
    {"auto_repair_busy_builders", {0, "PREFERENCES"}},
    {"auto_units_attack_history", {0, "PREFERENCES"}},
    {"auto_units_attack_history_turns", {10, "PREFERENCES"}},
    {"auto_move_time_scouts", {0, "PREFERENCES"}},
    {"auto_move_time_surveyors", {0, "PREFERENCES"}},
    {"auto_move_time_repair", {0, "PREFERENCES"}},
    {"auto_move_time_supply", {0, "PREFERENCES"}},
    {"auto_move_time_bulldozers", {0, "PREFERENCES"}},
    {"queued_moves_time", {1, "PREFERENCES"}},
    {"shift_waypoints", {1, "PREFERENCES"}},
    {"warn_trapped_builder", {1, "PREFERENCES"}},
    {"warn_debris_overflow", {1, "PREFERENCES"}},
    {"crash_report_prompt", {1, "PREFERENCES"}},
    {"bug_report_marking", {1, "PREFERENCES"}},
    {"last_seen_crash", {std::string(""), "PREFERENCES"}},
    {"grid_emphasis", {0, "PREFERENCES"}},
    {"site_info", {1, "PREFERENCES"}},
    {"start_site_parity_button", {1, "PREFERENCES"}},
    {"start_site_parity", {0, "PREFERENCES"}},
    {"clear_survey_numbers", {1, "PREFERENCES"}},
    {"build_countdown", {1, "PREFERENCES"}},
    {"strategic_view", {1, "PREFERENCES"}},
    {"storage_bar_cargo_colors", {0, "PREFERENCES"}},
    {"auto_sentry_turrets", {0, "PREFERENCES"}},
    {"color_off_buildings", {COLOR_RED, "PREFERENCES"}},
    {"color_off_generators", {COLOR_RED, "PREFERENCES"}},
    {"color_debris", {COLOR_BLUE, "PREFERENCES"}},
    {"color_idle_builders", {COLOR_YELLOW, "PREFERENCES"}},
    {"color_idle_engineers", {5, "PREFERENCES"}},
    {"color_idle_surveyors", {45, "PREFERENCES"}},
    {"color_upgradable", {COLOR_GREEN, "PREFERENCES"}},
    {"color_upgradable_units", {COLOR_GREEN, "PREFERENCES"}},
    {"color_in_range", {COLOR_RED, "PREFERENCES"}},
    {"color_hidden_in_range", {48, "PREFERENCES"}},
    {"color_storage_buildings", {3, "PREFERENCES"}},
    {"color_storage_units", {241, "PREFERENCES"}},
    {"color_auto_badge", {44, "PREFERENCES"}},
    {"color_ignored_badge", {4, "PREFERENCES"}},
    {"color_sentry_badge", {2, "PREFERENCES"}},
    {"color_build_countdown", {COLOR_RED_ORANGE, "PREFERENCES"}},
    {"color_full_storage", {COLOR_RED, "PREFERENCES"}},
    {"color_auto_area", {COLOR_YELLOW, "PREFERENCES"}},
    {"color_follow_line", {COLOR_YELLOW, "PREFERENCES"}},
    {"color_rally_point", {44, "PREFERENCES"}},
    {"color_build_lines", {COLOR_GREEN, "PREFERENCES"}},
    {"color_attack_markers", {COLOR_RED, "PREFERENCES"}},
    {"color_range_own_ground", {COLOR_RED, "PREFERENCES"}},
    {"color_range_own_air", {COLOR_CHROME_YELLOW, "PREFERENCES"}},
    {"color_range_own_scan", {COLOR_YELLOW, "PREFERENCES"}},
    {"color_range_enemy_ground", {43, "PREFERENCES"}},
    {"color_range_enemy_air", {45, "PREFERENCES"}},
    {"color_range_enemy_scan", {51, "PREFERENCES"}},
    {"key_fill", {81, "PREFERENCES"}},
    {"key_empty", {69, "PREFERENCES"}},
    {"key_repeat_build", {67, "PREFERENCES"}},
    {"key_ignore", {73, "PREFERENCES"}},
    {"key_clone_build", {75, "PREFERENCES"}},
    {"quick_fill_empty", {1, "PREFERENCES"}},
    {"quick_repeat_build", {1, "PREFERENCES"}},
    {"quick_clone_build", {1, "PREFERENCES"}},
    {"build_speed_price", {1, "PREFERENCES"}},
    {"set_turn_mirror", {1, "PREFERENCES"}},
    {"fill_on_arrival", {1, "PREFERENCES"}},
    {"map_middle_drag", {1, "PREFERENCES"}},
    {"square_build_button", {1, "PREFERENCES"}},
    {"max_material_button", {1, "PREFERENCES"}},
    {"connector_transfer", {1, "PREFERENCES"}},
    {"transfer_proxy", {1, "PREFERENCES"}},
    {"unit_info_lines", {1, "PREFERENCES"}},
    {"upgrade_cost_hints", {1, "PREFERENCES"}},
    {"economy_report", {1, "PREFERENCES"}},
    {"message_filter", {1, "PREFERENCES"}},
    {"message_filter_mask", {31, "PREFERENCES"}},
    {"message_filter_kinds", {4, "PREFERENCES"}},
    {"lead_change_messages", {1, "PREFERENCES"}},
    {"cursor_reasons", {1, "PREFERENCES"}},
    {"auto_unit_reasons", {1, "PREFERENCES"}},
    {"idle_cost_message", {1, "PREFERENCES"}},
    {"range_grid_lines", {0, "PREFERENCES"}},
    {"fog_memory", {0, "PREFERENCES"}},
    {"fog_memory_mines", {0, "PREFERENCES"}},
    {"stop_danger", {0, "PREFERENCES"}},
    {"minimap_attack_markers", {1, "PREFERENCES"}},
    {"start_new_buildings", {1, "PREFERENCES"}},
    {"cycle_buttons", {1, "PREFERENCES"}},
    {"cycle_category", {0, "PREFERENCES"}},
    {"cycle_category_mask", {0, "PREFERENCES"}},
    {"build_rate_checkboxes", {1, "PREFERENCES"}},
    {"build_exact_transfer", {1, "PREFERENCES"}},
    {"chained_paths", {1, "PREFERENCES"}},
    {"line_units_in_way", {0, "PREFERENCES"}},
    {"line_move_own_units", {1, "PREFERENCES"}},
    {"message_turn_column", {1, "PREFERENCES"}},
    {"events_panel", {1, "PREFERENCES"}},
    {"events_panel_open", {0, "PREFERENCES"}},
    {"events_panel_kinds", {15, "PREFERENCES"}},
    {"default_build_rate_builder", {0, "PREFERENCES"}},
    {"default_build_rate_factory", {0, "PREFERENCES"}},
    {"hotkey_own_ground_range", {SDL_SCANCODE_LSHIFT, "HOTKEYS"}},
    {"hotkey_own_air_range", {SDL_SCANCODE_LSHIFT, "HOTKEYS"}},
    {"hotkey_own_scan_range", {0, "HOTKEYS"}},
    {"hotkey_enemy_ground_range", {SDL_SCANCODE_LCTRL, "HOTKEYS"}},
    {"hotkey_enemy_air_range", {SDL_SCANCODE_LCTRL, "HOTKEYS"}},
    {"hotkey_enemy_scan_range", {SDL_SCANCODE_LALT, "HOTKEYS"}},
    {"hotkey_survey_toggle", {SDL_SCANCODE_TAB, "HOTKEYS"}},
    {"hotkey_bug_report", {SDL_SCANCODE_F12, "HOTKEYS"}},
    {"hotkey_group_store", {SDL_SCANCODE_LCTRL, "HOTKEYS"}},
    {"hotkey_group_select", {SDL_SCANCODE_LALT, "HOTKEYS"}},
    {"hotkey_key_list", {SDL_SCANCODE_F9, "HOTKEYS"}},
    {"hotkey_building_set", {SDL_SCANCODE_F10, "HOTKEYS"}},
    {"hotkey_watch_ai", {SDL_SCANCODE_F11, "HOTKEYS"}},
    {"hotkey_fast_ai", {SDL_SCANCODE_INSERT, "HOTKEYS"}},
    {"hotkey_paths_toggle", {SDL_SCANCODE_GRAVE, "HOTKEYS"}},
    {"hotkey_events_panel", {SDL_SCANCODE_HOME, "HOTKEYS"}},
    {"red_team_name", {std::string("Player 1"), "TEAMS"}},
    {"green_team_name", {std::string("Player 2"), "TEAMS"}},
    {"blue_team_name", {std::string("Player 3"), "TEAMS"}},
    {"gray_team_name", {std::string("Player 4"), "TEAMS"}},
    {"alien_team_name", {std::string(" "), "TEAMS"}},
    {"red_team_player", {1, "TEAMS"}},
    {"green_team_player", {2, "TEAMS"}},
    {"blue_team_player", {0, "TEAMS"}},
    {"gray_team_player", {0, "TEAMS"}},
    {"alien_team_player", {0, "TEAMS"}},
    {"red_team_clan", {0, "TEAMS"}},
    {"red_team_computer_clan", {0, "TEAMS"}},
    {"green_team_computer_clan", {0, "TEAMS"}},
    {"blue_team_computer_clan", {0, "TEAMS"}},
    {"gray_team_computer_clan", {0, "TEAMS"}},
    {"red_team_computer_strategy", {0, "TEAMS"}},
    {"red_team_computer_level", {0, "TEAMS"}},
    {"red_team_computer_cheating", {0, "TEAMS"}},
    {"red_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"green_team_computer_strategy", {0, "TEAMS"}},
    {"green_team_computer_level", {0, "TEAMS"}},
    {"green_team_computer_cheating", {0, "TEAMS"}},
    {"green_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"blue_team_computer_strategy", {0, "TEAMS"}},
    {"blue_team_computer_level", {0, "TEAMS"}},
    {"blue_team_computer_cheating", {0, "TEAMS"}},
    {"blue_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"gray_team_computer_strategy", {0, "TEAMS"}},
    {"gray_team_computer_level", {0, "TEAMS"}},
    {"gray_team_computer_cheating", {0, "TEAMS"}},
    {"gray_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"green_team_clan", {0, "TEAMS"}},
    {"blue_team_clan", {0, "TEAMS"}},
    {"gray_team_clan", {0, "TEAMS"}},
    {"alien_team_clan", {0, "TEAMS"}},
    {"yellow_team_name", {std::string("Player 5"), "TEAMS"}},
    {"yellow_team_player", {0, "TEAMS"}},
    {"yellow_team_clan", {0, "TEAMS"}},
    {"yellow_team_computer_clan", {0, "TEAMS"}},
    {"yellow_team_computer_strategy", {0, "TEAMS"}},
    {"yellow_team_computer_level", {0, "TEAMS"}},
    {"yellow_team_computer_cheating", {0, "TEAMS"}},
    {"yellow_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"orange_team_name", {std::string("Player 6"), "TEAMS"}},
    {"orange_team_player", {0, "TEAMS"}},
    {"orange_team_clan", {0, "TEAMS"}},
    {"orange_team_computer_clan", {0, "TEAMS"}},
    {"orange_team_computer_strategy", {0, "TEAMS"}},
    {"orange_team_computer_level", {0, "TEAMS"}},
    {"orange_team_computer_cheating", {0, "TEAMS"}},
    {"orange_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"purple_team_name", {std::string("Player 7"), "TEAMS"}},
    {"purple_team_player", {0, "TEAMS"}},
    {"purple_team_clan", {0, "TEAMS"}},
    {"purple_team_computer_clan", {0, "TEAMS"}},
    {"purple_team_computer_strategy", {0, "TEAMS"}},
    {"purple_team_computer_level", {0, "TEAMS"}},
    {"purple_team_computer_cheating", {0, "TEAMS"}},
    {"purple_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"indigo_team_name", {std::string("Player 8"), "TEAMS"}},
    {"indigo_team_player", {0, "TEAMS"}},
    {"indigo_team_clan", {0, "TEAMS"}},
    {"indigo_team_computer_clan", {0, "TEAMS"}},
    {"indigo_team_computer_strategy", {0, "TEAMS"}},
    {"indigo_team_computer_level", {0, "TEAMS"}},
    {"indigo_team_computer_cheating", {0, "TEAMS"}},
    {"indigo_team_computer_loadout", {std::string(""), "TEAMS"}},
    {"audio_device_name", {std::string("None"), "AUDIO_SETTINGS"}},
    {"audio_device_id", {-1, "AUDIO_SETTINGS"}},
    {"channels_reversed", {0, "AUDIO_SETTINGS"}},
    {"display_index", {0, "GRAPHICS_SETTINGS"}},
    {"screen_mode", {2, "GRAPHICS_SETTINGS"}},
    {"fullscreen_mode", {2, "GRAPHICS_SETTINGS"}},
    {"disable_ar_correction", {0, "GRAPHICS_SETTINGS"}},
    {"scale_quality", {1, "GRAPHICS_SETTINGS"}},
    {"window_width", {640, "GRAPHICS_SETTINGS"}},
    {"window_height", {480, "GRAPHICS_SETTINGS"}},
    {"dialog_center_mode", {0, "GRAPHICS_SETTINGS"}},
    {"max_frame_rate", {0, "GRAPHICS_SETTINGS"}},
    {"transport", {std::string("udp_default"), "NETWORK_SETTINGS"}},
    {"host_address", {std::string("127.0.0.1"), "NETWORK_SETTINGS"}},
    {"host_port", {31554, "NETWORK_SETTINGS"}},
};

/* The fixed settings, and for each team that a computer player may play the switches and copies of the AI economy
 * and AI research settings that give it values of its own (see aiteams.hpp).
 */
static std::vector<std::pair<std::string, Settings::SettingDefinition>> Settings_GetDefinitions() {
    auto definitions = setting_defaults;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const std::string section = AiTeams_GetSection(team);

        definitions.push_back({AiTeams_GetCustomKey(team, "ai_economy"), {0, section}});

        for (const auto& [key, definition] : setting_defaults) {
            if (definition.section == "AI_ECONOMY") {
                definitions.push_back({AiTeams_GetSettingKey(team, key), {definition.default_value, section}});
            }
        }

        definitions.push_back({AiTeams_GetCustomKey(team, "ai_research"), {0, section}});

        for (const auto& [key, definition] : setting_defaults) {
            if (definition.section == "AI_RESEARCH") {
                definitions.push_back({AiTeams_GetSettingKey(team, key), {definition.default_value, section}});
            }
        }
    }

    return definitions;
}

Settings::Settings()
    : m_loaded_settings(std::make_unique<LoadedSettings>()),
      m_setting_definitions(
          std::make_unique<std::vector<std::pair<std::string, SettingDefinition>>>(Settings_GetDefinitions())) {}

Settings::~Settings() { (void)Save(); }

[[nodiscard]] std::string Settings::LoadSchema() { return ResourceManager_ReadEncodedResource(SC_SCHES); }

static bool Settings_IsDefinedKey(const std::vector<std::pair<std::string, Settings::SettingDefinition>>& definitions,
                                  const std::string& key) {
    return std::find_if(definitions.begin(), definitions.end(),
                        [&key](const auto& pair) { return pair.first == key; }) != definitions.end();
}

static bool Settings_IsDefinedSection(
    const std::vector<std::pair<std::string, Settings::SettingDefinition>>& definitions, const std::string& section) {
    return std::find_if(definitions.begin(), definitions.end(), [&section](const auto& pair) {
               return pair.second.section == section;
           }) != definitions.end();
}

static void Settings_RelaxAdditionalProperties(json& schema) {
    if (schema.is_object()) {
        auto it = schema.find("additionalProperties");

        if (it != schema.end() && it->is_boolean() && !it->get<bool>()) {
            schema.erase(it);
        }

        for (auto& [key, value] : schema.items()) {
            Settings_RelaxAdditionalProperties(value);
        }

    } else if (schema.is_array()) {
        for (auto& value : schema) {
            Settings_RelaxAdditionalProperties(value);
        }
    }
}

[[nodiscard]] bool Settings::LoadScript(const std::string& script) {
    bool result{false};

    m_loaded_settings->clear();
    ++m_revision;

    try {
        json jscript = json::parse(script);

        try {
            validator validator;
            json jschema = json::parse(LoadSchema());

            Settings_RelaxAdditionalProperties(jschema);

            validator.set_root_schema(jschema);
            validator.validate(jscript);

        } catch (const std::exception& e) {
            SDL_Log("Error: Settings validation failed: %s.", e.what());
            return false;
        }

        const auto& settings_object = jscript["settings"];

        for (const auto& [section_name, section_data] : settings_object.items()) {
            if (section_data.is_object()) {
                for (const auto& [key, value] : section_data.items()) {
                    auto it = std::find_if(m_setting_definitions->begin(), m_setting_definitions->end(),
                                           [&key](const auto& pair) { return pair.first == key; });

                    if (it != m_setting_definitions->end()) {
                        if (std::holds_alternative<int32_t>(it->second.default_value) && value.is_number_integer()) {
                            (*m_loaded_settings)[key] = value.get<int32_t>();

                        } else if (std::holds_alternative<std::string>(it->second.default_value) && value.is_string()) {
                            (*m_loaded_settings)[key] = value.get<std::string>();
                        }

                    } else if (key == "mark_idle_builders" && value.is_number_integer()) {
                        /* the one switch for idle builders became one for constructors and one for engineers, the old
                         * value carries over to both unless the file has them already
                         */
                        m_loaded_settings->try_emplace("mark_idle_constructors", value.get<int32_t>());
                        m_loaded_settings->try_emplace("mark_idle_engineers", value.get<int32_t>());

                    } else {
                        SDL_Log("Warning: Settings key \"%s\" is not known, it is ignored and will be dropped when the "
                                "settings are saved.",
                                key.c_str());
                    }
                }
            }
        }

        /* upgradable buildings and units had one color, the units start with it */
        if (const auto color = m_loaded_settings->find("color_upgradable"); color != m_loaded_settings->end()) {
            const auto shared_color = color->second;

            m_loaded_settings->try_emplace("color_upgradable_units", shared_color);
        }

        result = true;

        ValidateNames();

    } catch (const json::parse_error& e) {
        SDL_Log("JSON parse error: %s.", e.what());

    } catch (const std::exception& e) {
        SDL_Log("JSON error: %s.", e.what());
    }

    return result;
}

[[nodiscard]] bool Settings::Load() {
    m_filepath = ResourceManager_FilePathGamePref / "settings.json";

    std::ifstream fs(m_filepath.string().c_str());
    bool result{false};

    if (fs) {
        std::string contents((std::istreambuf_iterator<char>(fs)), std::istreambuf_iterator<char>());
        result = LoadScript(contents);

        if (!result) {
            /* Keep the damaged file, so that nothing can write the defaults over it. */
            const std::filesystem::path broken_path = m_filepath.string() + ".broken";
            std::error_code ec;

            fs.close();

            std::filesystem::copy_file(m_filepath, broken_path, std::filesystem::copy_options::overwrite_existing, ec);

            if (ec) {
                SDL_Log("Error: cannot keep the damaged settings file: %s.", ec.message().c_str());

            } else {
                SDL_Log("Error: %s is damaged, a copy is kept as %s.", m_filepath.string().c_str(),
                        broken_path.string().c_str());
            }
        }

    } else {
        SDL_Log("Settings file not found at %s, using defaults.", m_filepath.string().c_str());

        result = true;
    }

    return result;
}

/* Custom maps use world indices past the 24 original planets that are only valid for the current session, the
 * schema of the settings file only accepts the originals. The custom map is remembered by "world_custom" instead.
 */
static json Settings_ToJsonValue(const std::string& key, const Settings::SettingValue& value) {
    if (std::holds_alternative<int32_t>(value)) {
        int32_t number = std::get<int32_t>(value);

        if (key == "world" && (number < 0 || number > 23)) {
            number = 0;
        }

        return number;
    }

    return std::get<std::string>(value);
}

[[nodiscard]] bool Settings::Save() {
    /* autoplay test games never write the settings of the user */
    if (Autoplay_IsOn()) {
        return true;
    }

    std::ifstream infile(m_filepath.string().c_str());
    json jscript;
    bool file_existed = false;

    if (infile) {
        std::string contents((std::istreambuf_iterator<char>(infile)), std::istreambuf_iterator<char>());

        infile.close();

        try {
            jscript = json::parse(contents);
            file_existed = true;

        } catch (const json::parse_error&) {
            return false;
        }

    } else {
        jscript = json::object();
        jscript["$schema"] = "http://json-schema.org/draft-07/schema#";
        jscript["settings"] = json::object();
    }

    if (!jscript.contains("settings") || !jscript["settings"].is_object()) {
        return false;
    }

    auto& settings_obj = jscript["settings"];

    if (file_existed) {
        // Update the settings that the file holds, add those that the game holds and the file lacks, and drop whatever
        // the catalog does not define, so that a renamed or retired setting disappears from the file instead of
        // lingering there forever.
        std::vector<std::string> stale_sections;

        for (auto& [section_name, section_data] : settings_obj.items()) {
            if (!section_data.is_object() || !Settings_IsDefinedSection(*m_setting_definitions, section_name)) {
                stale_sections.push_back(section_name);
                continue;
            }

            std::vector<std::string> stale_keys;

            for (auto& [key, value] : section_data.items()) {
                if (!Settings_IsDefinedKey(*m_setting_definitions, key)) {
                    stale_keys.push_back(key);
                    continue;
                }

                auto it = m_loaded_settings->find(key);

                if (it != m_loaded_settings->end()) {
                    value = Settings_ToJsonValue(key, it->second);
                }
            }

            for (const auto& key : stale_keys) {
                section_data.erase(key);
                SDL_Log("Dropped unknown settings key \"%s\".", key.c_str());
            }
        }

        for (const auto& section_name : stale_sections) {
            settings_obj.erase(section_name);
            SDL_Log("Dropped unknown settings section \"%s\".", section_name.c_str());
        }

        // Add settings that were changed in this session but are missing from the file, e.g. ones that newer
        // versions of the game introduced.
        for (const auto& [key, def] : *m_setting_definitions) {
            auto it = m_loaded_settings->find(key);

            if (it == m_loaded_settings->end()) {
                continue;
            }

            if (!settings_obj.contains(def.section) || !settings_obj[def.section].is_object()) {
                settings_obj[def.section] = json::object();
            }

            if (!settings_obj[def.section].contains(key)) {
                settings_obj[def.section][key] = Settings_ToJsonValue(key, it->second);
            }
        }

    } else {
        // Dump all defaults organized by section
        for (const auto& [key, def] : *m_setting_definitions) {
            if (!settings_obj.contains(def.section)) {
                settings_obj[def.section] = json::object();
            }

            auto it = m_loaded_settings->find(key);

            if (it != m_loaded_settings->end()) {
                // Use loaded value if available
                settings_obj[def.section][key] = Settings_ToJsonValue(key, it->second);

            } else {
                // Use default value
                if (std::holds_alternative<int32_t>(def.default_value)) {
                    settings_obj[def.section][key] = std::get<int32_t>(def.default_value);

                } else if (std::holds_alternative<std::string>(def.default_value)) {
                    settings_obj[def.section][key] = std::get<std::string>(def.default_value);
                }
            }
        }
    }

    // The file is written to a temporary file first, a failed write leaves the existing settings.json untouched
    std::string error;

    if (!AtomicFile_WriteText(m_filepath, jscript.dump(1, '\t') + "\n", error)) {
        SDL_Log("Error: Settings could not be saved: %s.", error.c_str());

        return false;
    }

    return true;
}

/* Looks up the \p T typed default value of \p key, reporting a bad lookup as a programming error.
 *
 * Two lookups are programming errors rather than runtime conditions, and both are silent without this check because
 * the caller just receives its own default value back:
 *
 * - \p key is missing from the definition table. It can never be loaded from settings.json either, as LoadScript()
 *   discards unknown keys, so the setting is permanently stuck at the caller default.
 * - \p key is defined, but not as type \p T. The caller reads a setting that exists through the wrong getter, so it
 *   never observes the configured value.
 *
 * \return The \p T typed default value of \p key, or nullptr if \p key is not defined as type \p T.
 */
template <typename T>
static const T* Settings_FindDefaultValue(
    const std::vector<std::pair<std::string, Settings::SettingDefinition>>& definitions, std::string_view key) {
    auto it = std::find_if(definitions.begin(), definitions.end(),
                           [&key](const auto& pair) { return pair.first == key; });

    if (it == definitions.end()) {
        SDL_Log("Error: Settings key \"%s\" is not defined.", std::string(key).c_str());
        SDL_assert(0);

        return nullptr;
    }

    if (!std::holds_alternative<T>(it->second.default_value)) {
        SDL_Log("Error: Settings key \"%s\" requested as the wrong type, it is defined as %s.",
                std::string(key).c_str(),
                std::holds_alternative<int32_t>(it->second.default_value) ? "numeric" : "string");
        SDL_assert(0);

        return nullptr;
    }

    return &std::get<T>(it->second.default_value);
}

[[nodiscard]] int32_t Settings::GetNumericValue(const std::string& key, int32_t default_value) const {
    auto it = m_loaded_settings->find(key);

    if (it != m_loaded_settings->end() && std::holds_alternative<int32_t>(it->second)) {
        return std::get<int32_t>(it->second);
    }

    const int32_t* const fallback = Settings_FindDefaultValue<int32_t>(*m_setting_definitions, key);

    if (fallback) {
        return *fallback;
    }

    return default_value;
}

[[nodiscard]] int32_t Settings::GetNumericValue(const char* key, int32_t default_value) const {
    struct CacheEntry {
        const Settings* settings;
        uint32_t revision;
        int32_t default_value;
        int32_t value;
        std::string key;
    };

    // literals have fixed addresses, the stored key catches a buffer reused for another key
    thread_local std::unordered_map<const char*, CacheEntry> cache;
    const uint32_t revision = m_revision.load(std::memory_order_acquire);
    CacheEntry& entry = cache[key];

    if (entry.settings != this || entry.revision != revision || entry.default_value != default_value ||
        entry.key != key) {
        entry.settings = this;
        entry.revision = revision;
        entry.default_value = default_value;
        entry.key = key;
        entry.value = GetNumericValue(entry.key, default_value);
    }

    return entry.value;
}

[[nodiscard]] std::string Settings::GetStringValue(const std::string& key, const std::string& default_value) const {
    auto it = m_loaded_settings->find(key);

    if (it != m_loaded_settings->end() && std::holds_alternative<std::string>(it->second)) {
        return std::get<std::string>(it->second);
    }

    const std::string* const fallback = Settings_FindDefaultValue<std::string>(*m_setting_definitions, key);

    if (fallback) {
        return *fallback;
    }

    return default_value;
}

void Settings::SetNumericValue(const std::string& key, int32_t value) {
    auto it = std::find_if(m_setting_definitions->begin(), m_setting_definitions->end(),
                           [&key](const auto& pair) { return pair.first == key; });

    if (it != m_setting_definitions->end() && std::holds_alternative<int32_t>(it->second.default_value)) {
        (*m_loaded_settings)[key] = value;
        ++m_revision;
    }
}

void Settings::SetStringValue(const std::string& key, const std::string& value) {
    auto it = std::find_if(m_setting_definitions->begin(), m_setting_definitions->end(),
                           [&key](const auto& pair) { return pair.first == key; });

    if (it != m_setting_definitions->end() && std::holds_alternative<std::string>(it->second.default_value)) {
        (*m_loaded_settings)[key] = value;
        ++m_revision;
    }
}

void Settings::ValidateNames() {
    static const struct {
        const char* key;
        uint32_t default_name_key;
    } name_settings[] = {
        {"player_name", 0x0cb7},      {"red_team_name", 0xa18e},    {"green_team_name", 0xf3cd},
        {"blue_team_name", 0x2b0e},   {"gray_team_name", 0x7e3b},   {"yellow_team_name", 0xd720},
        {"orange_team_name", 0xd721}, {"purple_team_name", 0xd722}, {"indigo_team_name", 0xd723},
    };

    for (const auto& setting : name_settings) {
        auto it = m_loaded_settings->find(setting.key);

        if (it != m_loaded_settings->end() && std::holds_alternative<std::string>(it->second)) {
            const auto& value = std::get<std::string>(it->second);

            if (utf8_is_blank(value)) {
                const auto& default_name = ResourceManager_GetLanguageEntry(setting.default_name_key);

                (*m_loaded_settings)[setting.key] = default_name;
                ++m_revision;
            }
        }
    }
}

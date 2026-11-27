# Settings audit (item 115)

Every key of `src/settings.cpp` that this port added to the original game, and where a player reaches it. "Port keys" are the keys
of the settings table that `git show d0a31e5^:src/settings.cpp` (the klei1984 code this branch started from; v0.7.2
still had `settings.ini`) does not have.

## Summary

- Port keys in the table: 225, plus 440 generated per-team keys (8 teams x (52 copies of the AI targeting mode and weights, the AI economy values and the AI research weights, and 3 `team<n>_<kind>_custom` switches); see README, AI settings for each computer player).
- Documented in README before this batch: 174 (by key name, or by the dialog label in the AI tables); after: 225.
- With a UI: 216. Without a UI (settings.json only): 9.
- Help text: every row of the Rules, Displays, Controls, Keys, AI Targeting, AI Economy and AI Research dialogs has a description (the line at the bottom of the dialog; all language keys exist in en-US). The other screens use `assets/help.json`; no gap found, `assets/help.json` and `assets/language.json` are unchanged.
- README mentions of keys that do not exist: none that matter (see the end).

## Table

README section = where the key is described (the dialog tables of More Preferences are named "... dialog"). Help: the row description of the dialog, `help.json` for other screens, n/a for pure state or no UI.

| Key | Default | Section | Where changed in the UI | README section | Help |
|---|---|---|---|---|---|
| `yellow_team_strategy` | "random" | DEBUG | NONE (settings.json only, DEBUG section; test aid) | Up to 8 teams | n/a |
| `orange_team_strategy` | "random" | DEBUG | NONE (settings.json only, DEBUG section; test aid) | Up to 8 teams | n/a |
| `purple_team_strategy` | "random" | DEBUG | NONE (settings.json only, DEBUG section; test aid) | Up to 8 teams | n/a |
| `indigo_team_strategy` | "random" | DEBUG | NONE (settings.json only, DEBUG section; test aid) | Up to 8 teams | n/a |
| `autosave_backups` | 6 | PREFERENCES | NONE (settings.json only) | Autosaves | n/a |
| `world_custom` | "" | OPTIONS | written by the game when a custom map is chosen (Planet Select Menu, Custom button); not meant to be edited | Custom maps | n/a |
| `random_map_button` | 1 | RANDOM_MAP | NONE (settings.json only; hides the Generate button) | Random maps | n/a |
| `random_map_tile_set` | -1 | RANDOM_MAP | Random Map screen, option row Tile set (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_width` | 112 | RANDOM_MAP | Random Map screen, option row Width (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_height` | 112 | RANDOM_MAP | Random Map screen, option row Height (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_symmetry` | 0 | RANDOM_MAP | Random Map screen, option row Symmetry (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_strength` | 0 | RANDOM_MAP | Random Map screen, option row Strength (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_land` | 40 | RANDOM_MAP | Random Map screen, option row Land (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_border` | 0 | RANDOM_MAP | Random Map screen, option row Border (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_blobs` | 5 | RANDOM_MAP | Random Map screen, option row Islands/Lakes (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `random_map_rocks` | 8 | RANDOM_MAP | Random Map screen, option row Rocks (state is saved) | Random maps | yes (row hints dd1e-dd2d) |
| `map_editor_button` | 1 | RANDOM_MAP | NONE (settings.json only; hides Edit and Open) | Editing maps | n/a |
| `ai_loadout_button` | 1 | PREFERENCES | NONE (settings.json only; hides the Loadouts button) | Loadouts | n/a |
| `map_editor_zoom` | 16 | RANDOM_MAP | Map Editor tools (state is saved) | Editing maps | yes (help.json MAP_EDITOR_SETUP/EDITOR_TOOLS) |
| `map_editor_brush` | 0 | RANDOM_MAP | Map Editor tools (state is saved) | Editing maps | yes (help.json MAP_EDITOR_SETUP/EDITOR_TOOLS) |
| `map_editor_tool` | 0 | RANDOM_MAP | Map Editor tools (state is saved) | Editing maps | yes (help.json MAP_EDITOR_SETUP/EDITOR_TOOLS) |
| `map_editor_size` | 1 | RANDOM_MAP | Map Editor tools (state is saved) | Editing maps | yes (help.json MAP_EDITOR_SETUP/EDITOR_TOOLS) |
| `map_editor_coast` | 1 | RANDOM_MAP | Map Editor tools (state is saved) | Editing maps | yes (help.json MAP_EDITOR_SETUP/EDITOR_TOOLS) |
| `map_editor_stamp_filter` | 0 | RANDOM_MAP | Map Editor tools (state is saved) | Editing maps | yes (help.json MAP_EDITOR_SETUP/EDITOR_TOOLS) |
| `map_editor_stamp_random` | 1 | RANDOM_MAP | Map Editor tools (state is saved) | Editing maps | yes (help.json MAP_EDITOR_SETUP/EDITOR_TOOLS) |
| `distant_opponents_percent` | 0 | OPTIONS | Options Menu (custom, hot seat), Play Mode panel: slider | Landing sites of computer players (new) | yes (help.json OPTIONS_SETUP/DISTANT_OPPONENTS) |
| `distant_opponents_ai` | 0 | OPTIONS | Options Menu, Play Mode panel: check box Computers apart too | Landing sites of computer players (new) | yes (help.json OPTIONS_SETUP/DISTANT_OPPONENTS) |
| `choose_computer_sites` | 0 | OPTIONS | Options Menu, Play Mode panel: check box Pick computer sites | Landing sites of computer players (new) | yes (help.json OPTIONS_SETUP/DISTANT_OPPONENTS) |
| `eliminate_units` | 0 | OPTIONS | Rules dialog, page Victory, row Eliminate at units | Eliminating nearly dead teams, Rules dialog | yes (row description) |
| `eliminate_turns` | 2 | OPTIONS | Rules dialog, page Victory, row For turns | Eliminating nearly dead teams, Rules dialog | yes (row description) |
| `eliminate_humans` | 0 | OPTIONS | Rules dialog, page Victory, row Human players too | Eliminating nearly dead teams, Rules dialog | yes (row description) |
| `repair_upgrades` | 0 | OPTIONS | Rules dialog, page Units and buildings, row Repair units upgrade | Repair units upgrade units, Rules dialog | yes (row description) |
| `supply_busy_builders` | 1 | OPTIONS | Rules dialog, page Units and buildings, row Supply busy builders | Material for builders at work, Rules dialog | yes (row description) |
| `bulldozer_pile_fix` | 1 | OPTIONS | Rules dialog, page Units and buildings, row Bulldozer pile fix | Bulldozer pile fix, Rules dialog | yes (row description) |
| `target_clearing_bulldozers` | 1 | OPTIONS | Rules dialog, page Units and buildings, row Hit clearing bulldozers | Hit clearing bulldozers, Rules dialog | yes (row description) |
| `line_builders_wait` | 1 | OPTIONS | Rules dialog, page Units and buildings, row Line builders wait | Line builders wait, Rules dialog | yes (row description) |
| `transport_builders` | 1 | OPTIONS | Rules dialog, page Units and buildings, row Pick up builders | Pick up builders, Rules dialog | yes (row description) |
| `factory_keeps_progress` | 1 | OPTIONS | Rules dialog, page Units and buildings, row Factories keep progress | Factories keep progress, Rules dialog | yes (row description) |
| `mining_spare_capacity` | 1 | OPTIONS | Rules dialog, page Units and buildings, row Use spare mining | Use spare mining, Rules dialog | yes (row description) |
| `original_game` | 0 | OPTIONS | More Preferences: check box Original game (also Rules dialog) | Original game | yes (help.json MORE_PREFS_SETUP/ORIGINAL_GAME) |
| `auto_bulldozers` | 1 | OPTIONS | Rules dialog, page Automation, row Auto bulldozers | Auto bulldozers, Rules dialog | yes (row description) |
| `auto_repair` | 1 | OPTIONS | Rules dialog, page Automation, row Auto repair | Auto repair units, Rules dialog | yes (row description) |
| `auto_supply` | 1 | OPTIONS | Rules dialog, page Automation, row Auto supply | Auto supply trucks, Rules dialog | yes (row description) |
| `auto_scouting` | 1 | OPTIONS | Rules dialog, page Automation, row Auto scouting | Auto scouts, Rules dialog | yes (row description) |
| `auto_area_draw` | 1 | OPTIONS | Displays dialog, page Status marks, row Draw auto area | Auto unit areas, Displays dialog | yes (row description) |
| `turn_overview` | 0 | OPTIONS | Displays dialog, page Panels, reports, row Turn overview | Turn overview, Displays dialog | yes (row description) |
| `repair_lost_units` | 1 | OPTIONS | Rules dialog, page Safety, row Remove lost units | Remove lost units, Rules dialog | yes (row description) |
| `safe_save` | 1 | OPTIONS | Rules dialog, page Safety, row Safe AI turn save | Safe AI turn save, Rules dialog | yes (row description) |
| `ai_targeting` | 0 | OPTIONS | AI Targeting dialog, row Mode | AI targeting | yes (row description) |
| `ai_targeting_lead` | 10 | AI_TARGETING | AI Targeting dialog, row Lead % | AI targeting | yes (row description) |
| `ai_targeting_lead_threshold` | 2 | AI_TARGETING | AI Targeting dialog, row Lead threshold % | AI targeting | yes (row description) |
| `ai_targeting_proximity` | 100 | AI_TARGETING | AI Targeting dialog, row Proximity | AI targeting | yes (row description) |
| `ai_targeting_retaliation` | 10 | AI_TARGETING | AI Targeting dialog, row Retaliation | AI targeting | yes (row description) |
| `ai_targeting_memory` | 75 | AI_TARGETING | AI Targeting dialog, row Memory % | AI targeting | yes (row description) |
| `ai_targeting_crowding` | 60 | AI_TARGETING | AI Targeting dialog, row Crowding | AI targeting | yes (row description) |
| `ai_targeting_human_bias` | 0 | AI_TARGETING | AI Targeting dialog, row Human bias | AI targeting | yes (row description) |
| `ai_targeting_lock_turns` | 6 | AI_TARGETING | AI Targeting dialog, row Lock turns | AI targeting | yes (row description) |
| `ai_targeting_switch_margin` | 25 | AI_TARGETING | AI Targeting dialog, row Switch margin | AI targeting | yes (row description) |
| `ai_targeting_rush_turns` | 0 | AI_TARGETING | AI Targeting dialog, row Rush turns | AI targeting | yes (row description) |
| `ai_economy_surplus_raw` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Raw surplus | AI economy | yes (row description) |
| `ai_economy_surplus_fuel` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Fuel surplus | AI economy | yes (row description) |
| `ai_economy_surplus_gold` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Gold surplus | AI economy | yes (row description) |
| `ai_economy_stockpile` | 100 | AI_ECONOMY | AI Economy dialog, page Mines, row Stockpile weight | AI economy | yes (row description) |
| `ai_economy_factory_divisor` | 3 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Factory divisor | AI economy | yes (row description) |
| `ai_economy_factory_turns` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Factory every | AI economy | yes (row description) |
| `ai_economy_first` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Economy first | AI economy | yes (row description) |
| `ai_economy_min_mines` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Minimum mines | AI economy | yes (row description) |
| `ai_economy_mine_turns` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Mine every | AI economy | yes (row description) |
| `ai_economy_max_mines` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Maximum mines | AI economy | yes (row description) |
| `ai_economy_surveyors` | 1 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Surveyors | AI economy | yes (row description) |
| `ai_economy_survey_coordination` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Coordinated surveyors | AI economy | yes (row description) |
| `ai_economy_defense_depth` | 1 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Defense depth | AI economy | yes (row description) |
| `ai_economy_defense_orders` | 1 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Defense orders | AI economy | yes (row description) |
| `ai_economy_builders` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Mines per builder | AI economy | yes (row description) |
| `ai_economy_first_factory` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row First factory | AI economy | yes (row description) |
| `ai_economy_mines_per_factory` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Mines per factory | AI economy | yes (row description) |
| `ai_economy_mine_cover` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Mine cover | AI economy | yes (row description) |
| `ai_economy_material_priority` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Material priority | AI economy | yes (row description) |
| `ai_economy_survey_first` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Survey first | AI economy | yes (row description) |
| `ai_economy_build_speed` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Build speed | AI economy | yes (row description) |
| `ai_economy_early_defense` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Early defense | AI economy | yes (row description) |
| `ai_economy_artillery` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Artillery turrets | AI economy | yes (row description) |
| `ai_economy_radar_cover` | 0 | AI_ECONOMY | AI Economy dialog, page Building and defense, row Radar cover | AI economy | yes (row description) |
| `ai_economy_ecospheres_early` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Eco-spheres early | AI economy | yes (row description) |
| `ai_economy_ecosphere_ratio` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Eco-sphere share | AI economy | yes (row description) |
| `ai_economy_repair_giveup` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Give up repairs | AI economy | yes (row description) |
| `ai_economy_stealth_watch` | 0 | AI_ECONOMY | AI Economy dialog, page Mines, row Stealth watch | AI economy | yes (row description) |
| `ai_economy_attack_margin` | 0 | AI_ECONOMY | AI Economy dialog, page Attacks and growth, row Attack margin | AI economy | yes (row description) |
| `ai_economy_attack_gather` | 0 | AI_ECONOMY | AI Economy dialog, page Attacks and growth, row Attack gathering | AI economy | yes (row description) |
| `ai_economy_points_chase` | 0 | AI_ECONOMY | AI Economy dialog, page Attacks and growth, row Points chase | AI economy | yes (row description) |
| `ai_economy_ecosphere_cover` | 0 | AI_ECONOMY | AI Economy dialog, page Attacks and growth, row Eco-sphere cover | AI economy | yes (row description) |
| `ai_economy_factory_spare` | 0 | AI_ECONOMY | AI Economy dialog, page Attacks and growth, row Factory spare | AI economy | yes (row description) |
| `ai_research_attack` | 100 | AI_RESEARCH | AI Research dialog, row Attack | AI research | yes (row description) |
| `ai_research_shots` | 100 | AI_RESEARCH | AI Research dialog, row Shots | AI research | yes (row description) |
| `ai_research_range` | 100 | AI_RESEARCH | AI Research dialog, row Range | AI research | yes (row description) |
| `ai_research_armor` | 100 | AI_RESEARCH | AI Research dialog, row Armor | AI research | yes (row description) |
| `ai_research_hits` | 100 | AI_RESEARCH | AI Research dialog, row Hits | AI research | yes (row description) |
| `ai_research_speed` | 100 | AI_RESEARCH | AI Research dialog, row Speed | AI research | yes (row description) |
| `ai_research_scan` | 100 | AI_RESEARCH | AI Research dialog, row Scan | AI research | yes (row description) |
| `ai_research_cost` | 0 | AI_RESEARCH | AI Research dialog, row Cost | AI research | yes (row description) |
| `auto_survey_coordination` | 1 | PREFERENCES | NONE (settings.json only; computer players have the AI Economy row Coordinated surveyors) | Coordinated surveyors | n/a |
| `mark_off_buildings` | 0 | PREFERENCES | Displays dialog, page Map markers, row Off Buildings | Mark buildings that are off and debris, Displays dialog | yes (row description) |
| `mark_off_generators` | 0 | PREFERENCES | Displays dialog, page Map markers, row Off Generators | Mark buildings that are off and debris, Displays dialog | yes (row description) |
| `mark_rubble` | 0 | PREFERENCES | Displays dialog, page Map markers, row Debris | Mark buildings that are off and debris, Displays dialog | yes (row description) |
| `show_rubble_material` | 0 | PREFERENCES | Displays dialog, page Map markers, row Debris Value | Mark buildings that are off and debris, Displays dialog | yes (row description) |
| `flash_rubble_bulldozer` | 1 | PREFERENCES | Displays dialog, page Map markers, row Flash under bulldozer | Mark buildings that are off and debris, Displays dialog | yes (row description) |
| `mark_upgradable_buildings` | 0 | PREFERENCES | Displays dialog, page Map markers, row Upgradeable Buildings | Mark upgradable buildings and units, and idle builders, Displays dialog | yes (row description) |
| `mark_upgradable_units` | 0 | PREFERENCES | Displays dialog, page Map markers, row Upgradeable Units | Mark upgradable buildings and units, and idle builders, Displays dialog | yes (row description) |
| `mark_idle_constructors` | 0 | PREFERENCES | Displays dialog, page Map markers, row Idle Constructors | Mark upgradable buildings and units, and idle builders, Displays dialog | yes (row description) |
| `mark_idle_engineers` | 0 | PREFERENCES | Displays dialog, page Map markers, row Idle Engineers | Mark upgradable buildings and units, and idle builders, Displays dialog | yes (row description) |
| `mark_idle_surveyors` | 0 | PREFERENCES | Displays dialog, page Map markers, row Idle Surveyors | Mark upgradable buildings and units, and idle builders, Displays dialog | yes (row description) |
| `mark_in_selected_enemy_range` | 1 | PREFERENCES | Displays dialog, page Status marks, row Mark range of selected | Units in enemy range blink, Displays dialog | yes (row description) |
| `mark_in_enemy_range` | 0 | PREFERENCES | Displays dialog, page Status marks, row Mark all in range | Units in enemy range blink, Displays dialog | yes (row description) |
| `mark_hidden_in_enemy_range` | 0 | PREFERENCES | Displays dialog, page Status marks, row Mark hidden in range | Units in enemy range blink, Displays dialog | yes (row description) |
| `mark_lost_production` | 1 | PREFERENCES | Displays dialog, page Status marks, row Lost production X | Wasted production markers, Displays dialog | yes (row description) |
| `mark_full_storage` | 1 | PREFERENCES | Displays dialog, page Status marks, row Full storage badge | Wasted production markers, Displays dialog | yes (row description) |
| `storage_bar_buildings` | 0 | PREFERENCES | Displays dialog, page Status marks, row Storage bars: buildings | Storage bars, Displays dialog | yes (row description) |
| `storage_bar_units` | 0 | PREFERENCES | Displays dialog, page Status marks, row Storage bars: units | Storage bars, Displays dialog | yes (row description) |
| `storage_bar_mining` | 3 | PREFERENCES | Displays dialog, page Status marks, row Mining bars | Storage bars, Displays dialog | yes (row description) |
| `auto_badge` | 1 | PREFERENCES | Displays dialog, page Status marks, row Auto badge | Auto badge, Displays dialog | yes (row description) |
| `end_turn_checklist` | 1 | PREFERENCES | Controls dialog, page Panel buttons, row Tasks button | End turn checklist, Controls dialog | yes (row description) |
| `end_turn_confirm` | 0 | PREFERENCES | Displays dialog, page Warnings, row End turn confirm | End turn checklist, Displays dialog | yes (row description) |
| `move_units_button` | 1 | PREFERENCES | Controls dialog, page Panel buttons, row Move units button | Move units button, Controls dialog | yes (row description) |
| `follow_button` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Follow button | Follow, Controls dialog | yes (row description) |
| `follow_line` | 1 | PREFERENCES | Displays dialog, page Status marks, row Follow line | Follow, Displays dialog | yes (row description) |
| `fast_computer_turns` | 1 | PREFERENCES | Controls dialog, page Panel buttons, row Fast computer turns | Fast computer turns, Controls dialog | yes (row description) |
| `wheel_scrolls_lists` | 1 | PREFERENCES | Controls dialog, page Panel buttons, row Wheel scrolls lists | Mouse wheel in menus, Controls dialog | yes (row description) |
| `auto_units_avoid_danger` | 1 | PREFERENCES | Rules dialog, page Automation, row Auto units avoid fire | Auto units and enemy fire, Rules dialog | yes (row description) |
| `auto_units_abandon_action` | 1 | PREFERENCES | Rules dialog, page Automation, row Auto abandon action | Auto units and enemy fire, Rules dialog | yes (row description) |
| `auto_move_time_scouts` | 0 | PREFERENCES | Controls dialog, page Moves, row Scouts move at | Auto units move at the start or the end of the turn, Controls dialog | yes (row description) |
| `auto_move_time_surveyors` | 0 | PREFERENCES | Controls dialog, page Moves, row Surveyors move at | Auto units move at the start or the end of the turn, Controls dialog | yes (row description) |
| `auto_move_time_repair` | 0 | PREFERENCES | Controls dialog, page Moves, row Repair units move at | Auto units move at the start or the end of the turn, Controls dialog | yes (row description) |
| `auto_move_time_supply` | 0 | PREFERENCES | Controls dialog, page Moves, row Supply trucks move at | Auto units move at the start or the end of the turn, Controls dialog | yes (row description) |
| `auto_move_time_bulldozers` | 0 | PREFERENCES | Controls dialog, page Moves, row Bulldozers move at | Auto units move at the start or the end of the turn, Controls dialog | yes (row description) |
| `queued_moves_time` | 1 | PREFERENCES | Controls dialog, page Moves, row Other units move at | Queued moves, Controls dialog | yes (row description) |
| `warn_trapped_builder` | 1 | PREFERENCES | Displays dialog, page Warnings, row Trapped Builders | Warnings, Displays dialog | yes (row description) |
| `warn_debris_overflow` | 1 | PREFERENCES | Displays dialog, page Warnings, row Debris Overflow | Warnings, Displays dialog | yes (row description) |
| `grid_emphasis` | 0 | PREFERENCES | Displays dialog, page Map markers, row Grid Lines | Grid line emphasis, Displays dialog | yes (row description) |
| `color_off_buildings` | COLOR_RED | PREFERENCES | Displays dialog, page Map markers, color button of row Off Buildings | Overlay colors | yes (color button description) |
| `color_off_generators` | COLOR_RED | PREFERENCES | Displays dialog, page Map markers, color button of row Off Generators | Overlay colors | yes (color button description) |
| `color_debris` | COLOR_BLUE | PREFERENCES | Displays dialog, page Map markers, color button of row Debris | Overlay colors | yes (color button description) |
| `color_idle_builders` | COLOR_YELLOW | PREFERENCES | Displays dialog, page Map markers, color button of row Idle Constructors | Overlay colors | yes (color button description) |
| `color_idle_engineers` | 5 | PREFERENCES | Displays dialog, page Map markers, color button of row Idle Engineers | Overlay colors | yes (color button description) |
| `color_idle_surveyors` | 45 | PREFERENCES | Displays dialog, page Map markers, color button of row Idle Surveyors | Overlay colors | yes (color button description) |
| `color_upgradable` | COLOR_GREEN | PREFERENCES | Displays dialog, page Map markers, color button of row Upgradeable Buildings | Overlay colors | yes (color button description) |
| `color_in_range` | COLOR_RED | PREFERENCES | Displays dialog, page Status marks, color button of row Mark range of selected | Overlay colors, Units in enemy range blink | yes (color button description) |
| `color_hidden_in_range` | 48 | PREFERENCES | Displays dialog, page Status marks, color button of row Mark hidden in range | Overlay colors, Units in enemy range blink | yes (color button description) |
| `color_storage_buildings` | 3 | PREFERENCES | Displays dialog, page Status marks, color button of row Storage bars: buildings | Overlay colors, Storage bars | yes (color button description) |
| `color_storage_units` | 241 | PREFERENCES | Displays dialog, page Status marks, color button of row Storage bars: units | Overlay colors, Storage bars | yes (color button description) |
| `color_auto_badge` | 44 | PREFERENCES | Displays dialog, page Status marks, color button of row Auto badge | Overlay colors, Auto badge | yes (color button description) |
| `color_auto_area` | COLOR_YELLOW | PREFERENCES | Displays dialog, page Status marks, color button of row Draw auto area | Auto unit areas, Overlay colors | yes (color button description) |
| `color_follow_line` | COLOR_YELLOW | PREFERENCES | Displays dialog, page Status marks, color button of row Follow line | Overlay colors, Follow | yes (color button description) |
| `color_attack_markers` | COLOR_RED | PREFERENCES | Displays dialog, page Status marks, color button of row Under attack marks | Overlay colors, Under attack marks | yes (color button description) |
| `color_range_own_ground` | COLOR_RED | PREFERENCES | Keys dialog, page Displays, color button of row Own Ground Ranges | Range circles for all units, Overlay colors | yes (color button description) |
| `color_range_own_air` | COLOR_CHROME_YELLOW | PREFERENCES | Keys dialog, page Displays, color button of row Own Air Ranges | Range circles for all units, Overlay colors | yes (color button description) |
| `color_range_own_scan` | COLOR_YELLOW | PREFERENCES | Keys dialog, page Displays, color button of row Own Scan Ranges | Range circles for all units, Overlay colors | yes (color button description) |
| `color_range_enemy_ground` | 43 | PREFERENCES | Keys dialog, page Displays, color button of row Enemy Ground Ranges | Range circles for all units, Overlay colors | yes (color button description) |
| `color_range_enemy_air` | 45 | PREFERENCES | Keys dialog, page Displays, color button of row Enemy Air Ranges | Range circles for all units, Overlay colors | yes (color button description) |
| `color_range_enemy_scan` | 51 | PREFERENCES | Keys dialog, page Displays, color button of row Enemy Scan Ranges | Range circles for all units, Overlay colors | yes (color button description) |
| `key_fill` | 81 | PREFERENCES | Keys dialog, page Actions, row Fill key | Fill and Empty, Keys dialog | yes (row description) |
| `key_empty` | 69 | PREFERENCES | Keys dialog, page Actions, row Empty key | Fill and Empty, Keys dialog | yes (row description) |
| `key_repeat_build` | 67 | PREFERENCES | Keys dialog, page Actions, row Repeat build key | Keys dialog | yes (row description) |
| `quick_fill_empty` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Fill and Empty | Fill and Empty, Controls dialog | yes (row description) |
| `quick_repeat_build` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Repeat build | Controls dialog | yes (row description) |
| `square_build_button` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Square build button | Controls dialog | yes (row description) |
| `max_material_button` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Max Material button | Controls dialog | yes (row description) |
| `connector_transfer` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Connector transfer | Controls dialog | yes (row description) |
| `unit_info_lines` | 1 | PREFERENCES | Displays dialog, page Panels, reports, row Unit info lines | Displays dialog | yes (row description) |
| `upgrade_cost_hints` | 1 | PREFERENCES | Displays dialog, page Panels, reports, row Upgrade cost hints | Displays dialog | yes (row description) |
| `economy_report` | 1 | PREFERENCES | Displays dialog, page Panels, reports, row Economy report | Displays dialog | yes (row description) |
| `message_filter` | 1 | PREFERENCES | Displays dialog, page Panels, reports, row Message log filter | Message log filter, Displays dialog | yes (row description) |
| `message_filter_mask` | 15 | PREFERENCES | Reports screen, Messages tab: the kind switches (state of the filter) | Message log filter | n/a (state) |
| `minimap_attack_markers` | 1 | PREFERENCES | Displays dialog, page Status marks, row Under attack marks | Under attack marks, Displays dialog | yes (row description) |
| `start_new_buildings` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Start new buildings | Controls dialog | yes (row description) |
| `cycle_buttons` | 1 | PREFERENCES | Controls dialog, page Panel buttons, row Unit cycle buttons | Unit cycle buttons, Controls dialog | yes (row description) |
| `cycle_category` | 0 | PREFERENCES | Unit cycle buttons beside the unit picture (state of the category) | Unit cycle buttons | n/a (state) |
| `build_rate_checkboxes` | 1 | PREFERENCES | Controls dialog, page Unit actions, row Default build speed | Default build speed, Controls dialog | yes (row description) |
| `default_build_rate_builder` | 0 | PREFERENCES | Build menu of builders: the speed check boxes (state) | Default build speed | n/a (state) |
| `default_build_rate_factory` | 0 | PREFERENCES | Build menu of factories: the speed check boxes (state) | Default build speed | n/a (state) |
| `hotkey_own_ground_range` | SDL_SCANCODE_LSHIFT | HOTKEYS | Keys dialog, page Displays, row Own Ground Ranges | Keys dialog | yes (row description) |
| `hotkey_own_air_range` | SDL_SCANCODE_LSHIFT | HOTKEYS | Keys dialog, page Displays, row Own Air Ranges | Keys dialog | yes (row description) |
| `hotkey_own_scan_range` | 0 | HOTKEYS | Keys dialog, page Displays, row Own Scan Ranges | Keys dialog | yes (row description) |
| `hotkey_enemy_ground_range` | SDL_SCANCODE_LCTRL | HOTKEYS | Keys dialog, page Displays, row Enemy Ground Ranges | Keys dialog | yes (row description) |
| `hotkey_enemy_air_range` | SDL_SCANCODE_LCTRL | HOTKEYS | Keys dialog, page Displays, row Enemy Air Ranges | Keys dialog | yes (row description) |
| `hotkey_enemy_scan_range` | SDL_SCANCODE_LALT | HOTKEYS | Keys dialog, page Displays, row Enemy Scan Ranges | Keys dialog | yes (row description) |
| `hotkey_survey_toggle` | SDL_SCANCODE_CAPSLOCK | HOTKEYS | Keys dialog, page Displays, row Survey Toggle | Keys dialog | yes (row description) |
| `hotkey_bug_report` | SDL_SCANCODE_F12 | HOTKEYS | Keys dialog, page Displays, row Bug report | Bug reports, Keys dialog | yes (row description) |
| `hotkey_group_store` | SDL_SCANCODE_LCTRL | HOTKEYS | Keys dialog, page Actions, row Store group | Control groups, Keys dialog | yes (row description) |
| `hotkey_group_select` | SDL_SCANCODE_LALT | HOTKEYS | Keys dialog, page Actions, row Select group | Control groups, Keys dialog | yes (row description) |
| `red_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `green_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `blue_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `gray_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `red_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `red_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |
| `green_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `green_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |
| `blue_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `blue_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |
| `gray_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `gray_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |
| `yellow_team_name` | "Player 5" | TEAMS | Choose Player screen / Preferences (name of a human player) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `yellow_team_player` | 0 | TEAMS | Choose Player screen, human/computer/none columns | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `yellow_team_clan` | 0 | TEAMS | Choose Player screen, clan button | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `yellow_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `yellow_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `yellow_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |
| `orange_team_name` | "Player 6" | TEAMS | Choose Player screen / Preferences (name of a human player) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `orange_team_player` | 0 | TEAMS | Choose Player screen, human/computer/none columns | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `orange_team_clan` | 0 | TEAMS | Choose Player screen, clan button | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `orange_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `orange_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `orange_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |
| `purple_team_name` | "Player 7" | TEAMS | Choose Player screen / Preferences (name of a human player) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `purple_team_player` | 0 | TEAMS | Choose Player screen, human/computer/none columns | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `purple_team_clan` | 0 | TEAMS | Choose Player screen, clan button | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `purple_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `purple_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `purple_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |
| `indigo_team_name` | "Player 8" | TEAMS | Choose Player screen / Preferences (name of a human player) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `indigo_team_player` | 0 | TEAMS | Choose Player screen, human/computer/none columns | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `indigo_team_clan` | 0 | TEAMS | Choose Player screen, clan button | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `indigo_team_computer_clan` | 0 | TEAMS | Choose Player screen, clan button of a computer team | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `indigo_team_computer_strategy` | 0 | TEAMS | Choose Player screen, AI strategy arrows (and AI Strategy dialog in a game) | Up to 8 teams | yes (help.json NEW_GAME_SETUP) |
| `indigo_team_computer_loadout` | "" | TEAMS | Custom Game Menu, Loadouts button | Loadouts | yes (help.json NEW_GAME_SETUP) |

## Keys without UI

- `autosave_backups` (default 6): number row (1 to 50) on the Autosaves screen, next to the list of backups.
- `random_map_button` (default 1): hide-switch for the Generate button: a row on Controls, page Panel buttons (or leave in settings.json; it exists for players who never want the button).
- `map_editor_button` (default 1): same: a Controls row "Map editor buttons".
- `ai_loadout_button` (default 1): same: a Controls row "Loadouts button".
- `auto_survey_coordination` (default 1): a switch "Coordinated surveyors" on the Rules dialog, page Automation (it changes how the player's auto surveyors play, so it is a rule or at least a preference).
- `yellow_team_strategy`, `orange_team_strategy`, `purple_team_strategy`, `indigo_team_strategy` (default "random", `DEBUG` section): test aids like the original `red_team_strategy` to `alien_team_strategy`; no UI needed (the strategy arrows of the Choose Player screen do the same for a player).
- `world_custom` is written by the game when a custom map is chosen (state, not a setting to offer).

Keys whose UI only keeps state (not rows): `random_map_*`, `map_editor_*` (the Random Map screen and the Map Editor), `message_filter_mask`, `cycle_category`, `default_build_rate_builder`, `default_build_rate_factory`, `<color>_team_*` (Choose Player screen).

## README mentions of names that are not settings

Backticked lower-case names in README that are not in `settings.cpp`:

- `ai_targeting_points`: described as removed (dropped when the game reads it); intended.
- `mark_idle_builders`: the old name, read once and given to the two new keys (handled in `Settings::LoadScript`); intended.
- `ai_targeting_custom`, `ai_economy_custom`, `ai_research_custom`: written `team<number>_ai_..._custom` in context; the real keys are `team1_ai_targeting_custom` and so on. Intended.
- `ai_log` (file names), `auto_areas`, `auto_scouts`, `turn_summaries` (save file extensions), `world_type` (key of a map's JSON file), `team_computer_loadout` (part of `<color>_team_computer_loadout`): not settings.

Removed README rows for keys that no longer exist: none found. This batch also spelled out `map_editor_brush` and the other editor keys that README abbreviated as `_brush`, `_tool`, ...

## README changes of this batch

- Custom maps: `world_custom`.
- Random maps: the nine `random_map_*` keys with defaults and values.
- Editing maps: full key names and defaults of the editor state.
- AI targeting / AI economy: the `settings.json` names of the weights and of the economy rows (the economy table is by label).
- New section Landing sites of computer players: `distant_opponents_percent`, `distant_opponents_ai`, `choose_computer_sites`.
- Up to 8 teams: the `TEAMS` section keys of the Choose Player screen and `<color>_team_strategy` of the `DEBUG` section.

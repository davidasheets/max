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

#ifndef CARGOMENU_HPP
#define CARGOMENU_HPP

#include <filesystem>
#include <string>

#include "abstractupgrademenu.hpp"
#include "cargoselector.hpp"
#include "loadout.hpp"
#include "purchasetypeselector.hpp"
#include "scrollbar.hpp"

class CargoMenu : public AbstractUpgradeMenu {
    SmartObjectArray<ResourceID> unit_types1;
    SmartObjectArray<ResourceID> unit_types2;
    SmartObjectArray<uint16_t> cargos;
    CargoSelector* cargo_selector;
    UnitTypeSelector* active_selector;
    Button* button_purchase_list_up;
    Button* button_purchase_list_down;
    Button* button_cargo_up;
    Button* button_cargo_down;
    Button* button_buy_upgrade_toggle;
    Button* button_delete;
    Button* button_buy;
    LimitedScrollbar* scrollbar;
    uint32_t unit_count;
    Button* button_save_loadout;
    Button* button_load_loadout;
    /* the name the Save button offers, that of the loadout being edited */
    std::string loadout_name;
    /* the file the Save button last wrote */
    std::filesystem::path saved_path;

    void Select(uint32_t index);
    void BuyUnit();
    void DeleteUnit();
    void UpdateScrollbar();
    void UpdateTeamGold(int32_t factor);
    void SaveLoadout();
    void LoadLoadout();
    [[nodiscard]] Loadout GetLoadout() const;
    [[nodiscard]] bool ApplyLoadout(const Loadout& loadout, std::string& error, std::string& notes);
    [[nodiscard]] int32_t GetUnitPrice(ResourceID unit_type) const;

public:
    CargoMenu(uint16_t team, bool is_setup = false);
    ~CargoMenu();

    bool EventHandler(Event* event);
    void DrawUnitInfo(ResourceID unit_type);
    void OnUnitTypeConfirmed(ResourceID unit_type);
    bool HandleUnitTypeSelection(UnitTypeSelector* selector, bool mode);
    void PopulateTeamUnitsList();
    void DrawUnitStats(ResourceID unit_type);
    void CommitUpgradeChanges();
    bool ProcessKey(int32_t key);
    void ProcessWheel(int32_t notches);

    UnitValues* GetCurrentUnitValues(ResourceID unit_type);

    /* puts a saved loadout on the menu as the Load button does, and offers its name to the Save button */
    void LoadForEdit(const Loadout& loadout);
    [[nodiscard]] const std::filesystem::path& GetSavedPath() const { return saved_path; }
};

/* The Purchase Menu of computer player \p team as clan \p team_clan (not random), opened from the game setup to edit
 * \p loadout (nullptr for a new one). Returns true if the menu was left with Done; \p saved_path is the file that was
 * last saved there, empty if none.
 */
bool CargoMenu_EditLoadout(uint16_t team, int32_t team_clan, const Loadout* loadout, std::filesystem::path& saved_path);

#endif /* CARGOMENU_HPP */

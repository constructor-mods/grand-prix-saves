// SPDX-License-Identifier: MIT
// Picking Grand Prix from the menu: the game opens the saves screen only when the save in use holds a Grand Prix.
// After "Create New" the save in use is the new, still empty one; backing out of the new Grand Prix leaves it in use,
// so the game would go straight to a new Grand Prix and the other saves look gone. Here, just before the game decides,
// and when the menu is left (Back), an empty save in use is swapped for the newest save that holds a Grand Prix.
// With no such save at all, the saves screen is opened anyway (it then shows only Create New).
#pragma once
#include <swofty/mem.hpp>
#include <swofty/mixin.hpp>

#include "stock_cards.hpp"
#include "save_slots.hpp"

#include <cstdint>
#include <vector>

namespace grand_prix_saves {

constexpr uintptr_t kMenuVtable = 0x572cda0;     // the play menu (Grand Prix, Time Trial, ...)
constexpr int kMenuCommandSlot = 10;
constexpr uintptr_t kMenuCommandFunction = 0x1a79540;
constexpr uint32_t kMenuBack = 0x493fe92b;        // "back_pressed": leaving the menu
// "entrant_goto_select": back from the years to the Play cards. The game empties the Grand Prix in use here.
constexpr uint32_t kToPlayCards = 0xfcfc3b38;
constexpr uint32_t kGrandPrixPicked = 0xa2f65c38; // "solo_gp": Grand Prix picked, the game then opens the saves or the years
constexpr uint32_t kOpenNew = 0x85c5993c;         // "grand_prix_new": the game's answer when no save holds a Grand Prix
constexpr uint32_t kOpenSaves = 0xc90050e3;       // "grand_prix_resume": open the saves screen
constexpr uintptr_t kMenuModes = 0x2f0;          // in the menu: the game's modes
constexpr uintptr_t kFindMode = 0x7d0e20;        // finds a mode by name (modes, name)
constexpr const char *kGrandPrixModes[] = {"F1_Championship_Season", "F1_2026_Championship_Season"};

using MenuCommand = uint64_t (*)(void *menu, void *command, void *data, void *more);
using FindMode = uintptr_t (*)(void *modes, const char *name);
using SelectSave = int (*)(void *list, uint64_t save_id, bool force, uint32_t unused);

inline MenuCommand g_original_menu_command = nullptr;

// True while the game handles Grand Prix being picked (it decides there between the saves screen and a new Grand Prix).
inline bool g_in_grand_prix_pick = false;

// A command name the game reads like its own: the name's hash first.
struct CommandName {
    uint32_t hash = 0;
    uint32_t unused = 0;
    uint64_t rest[3] = {};
};

// True when a Grand Prix save list was found and none of its saves holds a Grand Prix.
inline bool no_grand_prix_saves()
{
    bool found = false;
    for (const auto &[list, entity] : g_known_lists) {
        if (!is_save_list(list)) {
            continue;
        }
        found = true;
        if (!grand_prix_saves(list).empty()) {
            return false;
        }
    }
    return found;
}

// In one save list: when the save in use holds no Grand Prix, the newest one that does is put in use.
// A save whose game is not in memory is passed over: the game says it is in use, but loads nothing.
inline void use_a_real_save_in(uintptr_t list, uintptr_t entity, const char *where)
{
    auto select_save = reinterpret_cast<SelectSave>(swofty::api->resolve("Game_SaveSlotManager_SelectSlot"));
    uintptr_t current = 0;
    std::vector<uintptr_t> saves = grand_prix_saves(list);
    bool listed = is_save_list(list) && swofty::mem::read(list + kCurrentSlot, current);
    if (!select_save || !listed || holds_grand_prix(current) || saves.empty()) {
        return;
    }
    for (uintptr_t save : saves) {
        uint64_t id = 0;
        swofty::mem::read(save + kSlotId, id);
        if (!in_memory(save)) {
            swofty::log("[grand-prix-saves] %s: save %llu is not in memory, passed over", where,
                        static_cast<unsigned long long>(id));
            continue;
        }
        int result = select_save(reinterpret_cast<void *>(list), id, false, 0);
        swofty::log("[grand-prix-saves] %s: the save in use was empty, save %llu put back in use (result %d, %s)", where,
                    static_cast<unsigned long long>(id), result, grand_prix_loaded(entity) ? "loaded" : "not loaded");
        if (result == 0) {
            return;
        }
    }
}

// The Grand Prix save lists, found through the game's modes.
inline void use_a_real_save_from(uintptr_t modes, const char *where)
{
    if (!modes) {
        return;
    }
    auto find_mode = reinterpret_cast<FindMode>(swofty::api->module_base() + kFindMode);
    for (const char *name : kGrandPrixModes) {
        uintptr_t entity = find_mode(reinterpret_cast<void *>(modes), name);
        uintptr_t list = find_save_list(entity);
        remember_list(list, entity);
        use_a_real_save_in(list, entity, where);
    }
}

// Puts the newest Grand Prix save in use when the one in use is empty (from the play menu).
inline void use_a_real_save(void *menu)
{
    uintptr_t modes = 0;
    if (!swofty::mem::read(reinterpret_cast<uintptr_t>(menu) + kMenuModes, modes) || !modes) {
        return;
    }
    use_a_real_save_from(modes, "play menu");
}

inline uint64_t menu_command(void *menu, void *command_data, void *data, void *more)
{
    uint32_t name = 0;
    uintptr_t name_at = 0;
    if (command_data) {
        swofty::mem::read(reinterpret_cast<uintptr_t>(command_data), name_at);
    }
    if (name_at) {
        swofty::mem::read(name_at, name);
    }
    // Back on the Play cards, or Grand Prix picked again: a new Grand Prix being set up is left. Not on a plain Back: it
    // can come first, and the game then empties the Grand Prix in use, which has to be the new one, not a real save.
    if ((name == kToPlayCards || name == kGrandPrixPicked) && g_setting_up_new) {
        g_setting_up_new = false;
        swofty::log("[grand-prix-saves] play menu: the new Grand Prix setup was left");
    }
    // With no Grand Prix saves the game skips the saves screen and starts a new Grand Prix. The saves screen is opened
    // instead, so it shows the Create New card like it does with saves.
    if (g_in_grand_prix_pick && name == kOpenNew && no_grand_prix_saves()) {
        swofty::log("[grand-prix-saves] play menu: no saves, the saves screen opened instead of a new Grand Prix");
        CommandName saves_screen;
        saves_screen.hash = kOpenSaves;
        void *saves_name = &saves_screen;
        return g_original_menu_command(menu, &saves_name, data, more);
    }
    // Only right before the game decides between the saves and a new Grand Prix, or when the menu is left, and never
    // while a new Grand Prix is being set up (its save is the empty one in use on purpose).
    if (!g_setting_up_new && (name == kGrandPrixPicked || name == kMenuBack)) {
        use_a_real_save(menu);
        for (const auto &[list, entity] : g_known_lists) {
            use_a_real_save_in(list, entity, "play menu");
        }
    }
    if (name != kGrandPrixPicked) {
        return g_original_menu_command(menu, command_data, data, more);
    }
    g_in_grand_prix_pick = true;
    uint64_t result = g_original_menu_command(menu, command_data, data, more);
    g_in_grand_prix_pick = false;
    return result;
}

inline void catch_menu()
{
    uintptr_t base = swofty::api->module_base();
    auto *entry = reinterpret_cast<void **>(base + kMenuVtable + 8 * uintptr_t(kMenuCommandSlot));
    bool caught = false;
    if (*entry == reinterpret_cast<void *>(base + kMenuCommandFunction)) {
        g_original_menu_command = reinterpret_cast<MenuCommand>(*entry);
        DWORD old_protect = 0;
        if (VirtualProtect(entry, sizeof(void *), PAGE_READWRITE, &old_protect)) {
            *entry = reinterpret_cast<void *>(&menu_command);
            VirtualProtect(entry, sizeof(void *), old_protect, &old_protect);
            caught = true;
        }
    }
    swofty::log("[grand-prix-saves] play menu: %s", caught ? "on" : "off (this game build is not supported)");
}

} // namespace grand_prix_saves

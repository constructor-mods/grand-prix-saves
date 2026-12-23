// SPDX-License-Identifier: MIT
// Reads the Grand Prix save list and the cards of the "Continue / Start new" screen.
#pragma once
#include <swofty/mem.hpp>
#include <swofty/mixin.hpp>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace grand_prix_saves {

// The Grand Prix "Continue / Start new" screen.
constexpr uintptr_t kContinueVtable = 0x573c0d0;
constexpr int kFindModeSlot = 31; // the Grand Prix mode's entity
constexpr uintptr_t kCards = 0x328;
constexpr uintptr_t kCardSize = 0x540;
constexpr uintptr_t kCardSlotId = 0x8; // the save a card shows; the card's first byte is 0 when it has none

// In the mode entity: the rules of the Grand Prix that is loaded (F1 2026, F1 2025, F2, ...). Empty while none is.
constexpr uintptr_t kLoadedRules = 0x2b0;

// The mode's save list.
constexpr uintptr_t kModeObject = 0xf08;
constexpr uintptr_t kModeChildren = 0x238;
constexpr uintptr_t kModeChildrenEnd = 0x240;
constexpr uintptr_t kSaveSlotsVtable = 0x57b81a0;
constexpr uintptr_t kSlotsBegin = 0x268;
constexpr uintptr_t kSlotsEnd = 0x270;
constexpr uintptr_t kCurrentSlot = 0x280;

// One save in the list.
constexpr uintptr_t kSlotId = 0x0;
constexpr uintptr_t kSlotGuid = 0x8;
constexpr uintptr_t kSlotMode = 0xa8;
constexpr uintptr_t kSlotDate = 0xc8;
constexpr uintptr_t kSlotFlagsOne = 0xd0;
constexpr uintptr_t kSlotFlagsTwo = 0xd2;
constexpr uintptr_t kSlotTypeFlags = 0x171;
constexpr uintptr_t kSlotData = 0x178; // the saved game itself, empty when it is not in memory

inline bool is_save_list(uintptr_t object)
{
    uintptr_t vtable = 0;
    return object && swofty::mem::read(object, vtable) && vtable == swofty::api->module_base() + kSaveSlotsVtable;
}

// The save list of a mode entity: the mode object itself, or one of its parts.
inline uintptr_t find_save_list(uintptr_t entity)
{
    uintptr_t mode = 0;
    if (!entity || !swofty::mem::read(entity + kModeObject, mode) || !mode) {
        return 0;
    }
    if (is_save_list(mode)) {
        return mode;
    }
    uintptr_t begin = 0;
    uintptr_t end = 0;
    if (!swofty::mem::read(mode + kModeChildren, begin) || !swofty::mem::read(mode + kModeChildrenEnd, end) ||
        end < begin || (end - begin) / 8 > 256) {
        return 0;
    }
    for (uintptr_t at = begin; at < end; at += 8) {
        uintptr_t child = 0;
        if (swofty::mem::read(at, child) && is_save_list(child)) {
            return child;
        }
    }
    return 0;
}

// A new Grand Prix is being set up: from "Create New" until the play menu is left (Back) or its Play cards show again.
inline bool g_setting_up_new = false;

// A save list and the mode entity it belongs to.
struct KnownList {
    uintptr_t list = 0;
    uintptr_t entity = 0;
};

// Every Grand Prix save list seen this game run (they live as long as the game).
inline std::vector<KnownList> g_known_lists;

inline void remember_list(uintptr_t list, uintptr_t entity)
{
    if (!list) {
        return;
    }
    for (const KnownList &known : g_known_lists) {
        if (known.list == list) {
            return;
        }
    }
    g_known_lists.push_back({list, entity});
}

// Whether a Grand Prix is loaded in the mode. The game crashes when it fills a card while none is.
inline bool grand_prix_loaded(uintptr_t entity)
{
    uintptr_t rules = 0;
    return entity && swofty::mem::read(entity + kLoadedRules, rules) && rules;
}

// The mode entity of the Grand Prix screen, or 0.
inline uintptr_t entity_of_screen(void *screen)
{
    using FindMode = uintptr_t (*)(void *);
    uintptr_t vtable = 0;
    uintptr_t find_mode = 0;
    if (!swofty::mem::read(reinterpret_cast<uintptr_t>(screen), vtable) ||
        !swofty::mem::read(vtable + 8 * uintptr_t(kFindModeSlot), find_mode) || !find_mode) {
        return 0;
    }
    return reinterpret_cast<FindMode>(find_mode)(screen);
}

// The save list of the Grand Prix screen, or 0.
inline uintptr_t save_list_of_screen(void *screen)
{
    uintptr_t entity = entity_of_screen(screen);
    uintptr_t list = find_save_list(entity);
    remember_list(list, entity);
    return list;
}

inline uintptr_t card_address(void *screen, int card)
{
    return reinterpret_cast<uintptr_t>(screen) + kCards + uintptr_t(card) * kCardSize;
}

// Saves of these kinds never get a card (the game's own check).
constexpr uint8_t kHiddenTypes = 0x41;

// A save the game would show as a card: it holds a game and is not of a hidden kind. Any season, any year.
inline bool holds_grand_prix(uintptr_t save)
{
    uint8_t types = 0;
    uint8_t has_game = 0;
    return save && swofty::mem::read(save + kSlotTypeFlags, types) && swofty::mem::read(save + kSlotFlagsTwo, has_game) &&
           !(types & kHiddenTypes) && has_game;
}

// Whether a save's game is in memory. Putting a save without it in use loads nothing, and the game says all went well.
inline bool in_memory(uintptr_t save)
{
    uintptr_t game = 0;
    return swofty::mem::read(save + kSlotData, game) && game;
}

// Writes every save of the list to the log once per game run, with why it is or is not a Grand Prix card.
inline bool g_list_logged = false;

inline void log_saves_once(uintptr_t begin, uintptr_t end)
{
    if (g_list_logged) {
        return;
    }
    g_list_logged = true;
    for (uintptr_t at = begin; at < end; at += 8) {
        uintptr_t slot = 0;
        if (!swofty::mem::read(at, slot) || !slot) {
            continue;
        }
        uint64_t id = 0;
        uint8_t mode = 0;
        uint8_t types = 0;
        uint8_t has_game = 0;
        swofty::mem::read(slot + kSlotId, id);
        swofty::mem::read(slot + kSlotMode, mode);
        swofty::mem::read(slot + kSlotTypeFlags, types);
        swofty::mem::read(slot + kSlotFlagsTwo, has_game);
        swofty::log("[grand-prix-saves] save %llu: mode %u, kind %02x, holds a game %u: %s",
                    static_cast<unsigned long long>(id), mode, types, has_game,
                    holds_grand_prix(slot) ? "shown" : "left out");
    }
}

// The Grand Prix saves that hold a game, newest first (each save's place in memory).
inline std::vector<uintptr_t> grand_prix_saves(uintptr_t list)
{
    std::vector<std::pair<uint64_t, uintptr_t>> dated;
    uintptr_t begin = 0;
    uintptr_t end = 0;
    if (!is_save_list(list) || !swofty::mem::read(list + kSlotsBegin, begin) ||
        !swofty::mem::read(list + kSlotsEnd, end) || end < begin || (end - begin) / 8 > 64) {
        return {};
    }
    log_saves_once(begin, end);
    for (uintptr_t at = begin; at < end; at += 8) {
        uintptr_t slot = 0;
        uint64_t date = 0;
        if (!swofty::mem::read(at, slot) || !holds_grand_prix(slot)) {
            continue;
        }
        swofty::mem::read(slot + kSlotDate, date);
        dated.push_back({date, slot});
    }
    std::sort(dated.begin(), dated.end(), [](const auto &first, const auto &second) {
        return first.first > second.first;
    });
    std::vector<uintptr_t> saves;
    for (const auto &entry : dated) {
        saves.push_back(entry.second);
    }
    return saves;
}

} // namespace grand_prix_saves

#pragma once
#include <cstdint>

namespace gdl::archipelago {

/**
 * How the Archipelago world classifies an item. The values are this project's priority numbers
 * (0 = filler, 1 = useful, 2 = progression, 3 = trap) and match archipelago_items.json; they are
 * not Archipelago's ItemClassification bit flags.
 */
enum class ItemPriority : int32_t {
    Filler = 0,      // non-bad food, treasure, keys, potions
    Useful = 1,      // power-ups, scroll and everything else that helps
    Progression = 2, // runestones
    Trap = 3,        // Death, bad or rotten food, time bomb
};

/** Archipelago's item classification bits, as the server reports them in a scout reply. */
inline constexpr unsigned kFlagProgression = 0b001U;
inline constexpr unsigned kFlagUseful = 0b010U;
inline constexpr unsigned kFlagTrap = 0b100U;

/** The priority of an item that belongs to another player, from the flags the server sent for
 * it (the library keeps them as an int). Trap wins over progression, and progression over
 * useful; no flag is filler. */
constexpr ItemPriority priorityFromFlags(int flags) {
    const auto bits = static_cast<unsigned>(flags);
    if ((bits & kFlagTrap) != 0U) {
        return ItemPriority::Trap;
    }
    if ((bits & kFlagProgression) != 0U) {
        return ItemPriority::Progression;
    }
    if ((bits & kFlagUseful) != 0U) {
        return ItemPriority::Useful;
    }
    return ItemPriority::Filler;
}

} // namespace gdl::archipelago

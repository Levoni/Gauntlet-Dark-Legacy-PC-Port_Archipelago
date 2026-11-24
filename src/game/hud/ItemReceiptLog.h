#pragma once

#include <array>
#include <string>
#include <string_view>

#include "engine/core/Types.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"

namespace gdl::game {

/**
 * The top-right log of what Archipelago has just handed the party: at most a few lines per
 * player, newest first, each living a while and fading as it goes. A receipt printer, not a
 * journal: nothing reads it back and it changes nothing. Written only from the Archipelago
 * receipt paths, so a vanilla session never shows a line.
 */
class ItemReceiptLog {
public:
    static constexpr usize kPlayers = 4;    ///< one log per HUD box, like PickupHud
    static constexpr usize kMaxEntries = 5; ///< the intent's cap; the oldest gives way
    static constexpr u16 kLifetime = 600;   ///< ~10 s at 60 fps
    static constexpr u16 kFadeTicks = 60;   ///< the last ~1 s, fading out
    static constexpr usize kNameCap = 32;   ///< stored names are cut to this many characters

    // Layout, in virtual pixels of the 512 × 384 canvas (GameConfig.h:22-23). Player 0's panel
    // is rightmost; each further player sits one panel and a gap to the left, and four of them
    // fit inside 512. The top clears the boss meter (BossMeter.h:40, y = 8 across the whole
    // width) and the auto-save icon (AutoSaveIcon.cpp:84-92, 32 × 32 at y = 8..40). The scale is
    // the HUD's own small-text scale (PowerupSelector::kLabelScale) because m_messages.text()
    // is bound to a 32-px font (LevelMessages.cpp:32,55).
    static constexpr f32 kPanelWidth = 120.0f;
    static constexpr f32 kTopMargin = 44.0f;
    static constexpr f32 kEdgeMargin = 4.0f;
    static constexpr f32 kPlayerGap = 4.0f;
    static constexpr f32 kPadding = 4.0f;
    static constexpr f32 kTextScale = 0.45f;
    static constexpr u8 kBackdropAlpha = 140;

    struct Entry {
        std::string name; ///< the Archipelago item's own name
        u16 quantity = 1;
        u16 ticksLeft = kLifetime;
    };
    struct PlayerLog {
        std::array<Entry, kMaxEntries> entries{};
        usize count = 0; ///< live entries, newest at index 0
    };

    ItemReceiptLog() = default;
    ~ItemReceiptLog() = default;

    /** One applied Archipelago item for one player: the newest entry, at full lifetime. A
     * player outside the four boxes is ignored. */
    void record(s32 player, std::string_view name, u16 quantity = 1);

    /** Ages `player`'s (or every player's) entries by `ticks`, dropping the ones that expire. */
    void tick(s32 player, u32 ticks);
    void tickAll(u32 ticks);

    /** 1.0 while the entry has more than kFadeTicks left, then down to 0 as it runs out. */
    f32 fade(s32 player, usize index) const;

    bool anyVisible(s32 player) const;
    /** `player`'s entries for tests and drawing; empty for no such player. */
    const PlayerLog& log(s32 player) const;
    void clear();

    /** `player`'s panel: a translucent backdrop and one line per live entry, anchored to the
     * top-right of a virtual canvas `width` wide. Draws nothing when the log is empty. */
    void draw(Canvas& canvas, s32 player, f32 width, const TextPainter& text) const;

private:
    PlayerLog* slot(s32 player);
    const PlayerLog* slot(s32 player) const;
    /** Ages one box by `ticks`, compacting the survivors down, newest first. */
    static void age(PlayerLog& log, u32 ticks);

    std::array<PlayerLog, kPlayers> m_players{};
};

} // namespace gdl::game

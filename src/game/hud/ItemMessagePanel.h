#pragma once
#include <array>
#include <string>
#include <vector>

#include "engine/archipelago/ItemPriority.h"
#include "engine/core/Types.h"
#include "engine/math/Math.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"

namespace gdl::game {

/**
 * The shared top-right panel of "{sender} sent {item} to {receiver}" messages: at most a few,
 * newest first, each living a while and fading as it goes. One panel serves every local player.
 * Presentation only: nothing reads it back and it changes nothing. Written only from the
 * Archipelago receipt paths, so a vanilla session never shows a message.
 *
 * Every message takes a fixed block of kLinesPerMessage lines, so all messages have the same
 * height. Text wraps at spaces within the panel, a word too long for a line is broken, and text
 * past the last line is cut with "...". Only the item name is colored (by priority); the rest of
 * the message is white.
 */
class ItemMessagePanel {
public:
    static constexpr usize kMaxEntries = 5; ///< the oldest gives way
    static constexpr u16 kLifetime = 600;   ///< ~10 s at 60 fps
    static constexpr u16 kFadeTicks = 60;   ///< the last ~1 s, fading out
    static constexpr usize kNameCap = 32;   ///< each stored name is cut to this many characters
    static constexpr usize kLinesPerMessage = 2;
    // Layout, in virtual pixels of the 512 x 384 canvas. The panel is a quarter of the canvas
    // wide. Its top clears the boss meter and the auto-save icon, as the receipt log's did.
    static constexpr f32 kWidthFraction = 0.25f;
    static constexpr f32 kTopMargin = 44.0f;
    static constexpr f32 kEdgeMargin = 4.0f;
    static constexpr f32 kPadding = 4.0f;
    static constexpr f32 kTextScale = 0.30f;
    static constexpr u8 kBackdropAlpha = 140;

    /** What a message says. */
    struct Message {
        std::string sender;
        std::string receiver;
        std::string item;
        archipelago::ItemPriority priority = archipelago::ItemPriority::Filler;
    };

    struct Entry {
        Message message;
        u16 ticksLeft = kLifetime;
    };

    /** A stretch of one line drawn in one color: the item name's, or the normal one. */
    struct Run {
        std::string text;
        bool item = false;
    };

    struct Line {
        std::vector<Run> runs;
        std::string plain; ///< the runs' text joined, for measuring
    };

    using Layout = std::array<Line, kLinesPerMessage>;

    /** The newest message, at full lifetime. At the cap the oldest gives way. */
    void record(const Message& message);

    /** Ages every message by `ticks`, dropping the ones that expire. */
    void tick(u32 ticks);

    /** 1.0 while the message has more than kFadeTicks left, then down to 0 as it runs out. */
    f32 fade(usize index) const;

    usize count() const { return m_count; }

    /** The message at `index`, newest first; `index` must be below count(). */
    const Entry& entry(usize index) const { return m_entries[index]; }

    void clear();

    /** A translucent backdrop and the live messages, anchored to the top-right of a virtual
     * canvas `width` wide. Draws nothing when empty or before the font is bound. */
    void draw(Canvas& canvas, f32 width, const TextPainter& text) const;

    /** The color of an item name of the given priority. */
    static Color colorFor(archipelago::ItemPriority priority);

    /** `message` laid out in kLinesPerMessage lines no wider than `limit` pixels at kTextScale. */
    static Layout layout(const TextPainter& text, const Message& message, s32 limit);

private:
    void drawMessage(Canvas& canvas, const TextPainter& text, usize index, f32 left, s32 limit,
                     s32 lineHeight) const;

    std::array<Entry, kMaxEntries> m_entries{};
    usize m_count = 0; ///< live entries, newest at index 0
};

} // namespace gdl::game

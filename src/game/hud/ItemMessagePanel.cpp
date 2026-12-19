#include "game/hud/ItemMessagePanel.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace gdl::game {
namespace {

using archipelago::ItemPriority;
using Line = ItemMessagePanel::Line;
using Layout = ItemMessagePanel::Layout;

constexpr usize kLines = ItemMessagePanel::kLinesPerMessage;
constexpr std::string_view kEllipsis = "...";

/** One word of a message, and whether it belongs to the item name. */
struct Token {
    std::string text;
    bool item = false;
};

std::string capped(const std::string& name) {
    return name.substr(0, ItemMessagePanel::kNameCap);
}

s32 widthOf(const TextPainter& text, const std::string& line) {
    return text.measure(line, ItemMessagePanel::kTextScale);
}

/** Adds the space-separated words of `part` to `tokens`. */
void splitInto(std::vector<Token>& tokens, std::string_view part, bool item) {
    usize start = 0;
    while (start < part.size()) {
        const usize end = part.find(' ', start);
        const usize stop = end == std::string_view::npos ? part.size() : end;
        if (stop > start) {
            tokens.push_back({std::string(part.substr(start, stop - start)), item});
        }
        start = stop + 1;
    }
}

std::vector<Token> tokensOf(const ItemMessagePanel::Message& message) {
    std::vector<Token> tokens;
    splitInto(tokens, message.sender, false);
    splitInto(tokens, "sent", false);
    splitInto(tokens, message.item, true);
    splitInto(tokens, "to", false);
    splitInto(tokens, message.receiver, false);
    return tokens;
}

/** Adds `word` to the end of `line`, after a space unless the line is empty, extending the last
 * run when it is of the same kind. */
void append(Line& line, std::string_view word, bool item) {
    std::string piece = line.plain.empty() ? std::string(word) : " " + std::string(word);
    line.plain += piece;
    if (!line.runs.empty() && line.runs.back().item == item) {
        line.runs.back().text += piece;
    } else {
        line.runs.push_back({std::move(piece), item});
    }
}

/** How many leading characters of `word`, followed by `suffix`, still fit after `line`. */
usize fittingPrefix(const TextPainter& text, const Line& line, std::string_view word, s32 limit,
                    std::string_view suffix) {
    const std::string lead = line.plain.empty() ? std::string() : std::string(" ");
    usize count = word.size();
    while (count > 0) {
        const std::string candidate =
            line.plain + lead + std::string(word.substr(0, count)) + std::string(suffix);
        if (widthOf(text, candidate) <= limit) {
            break;
        }
        --count;
    }
    return count;
}

/** Drops the last character of `line`. */
void trimLast(Line& line) {
    line.plain.pop_back();
    line.runs.back().text.pop_back();
    if (line.runs.back().text.empty()) {
        line.runs.pop_back();
    }
}

/** Ends `line` with "...": as much of `word` as fits before it, or, when none of it does, the
 * line's own end is trimmed to make room. */
void ellipsize(const TextPainter& text, Line& line, std::string_view word, bool item, s32 limit) {
    const usize count = fittingPrefix(text, line, word, limit, kEllipsis);
    if (count > 0) {
        append(line, std::string(word.substr(0, count)) + std::string(kEllipsis), item);
        return;
    }
    if (widthOf(text, std::string(kEllipsis)) > limit) {
        return; // too narrow even for "...": the line stays as it is, within the limit
    }
    while (!line.plain.empty() && widthOf(text, line.plain + std::string(kEllipsis)) > limit) {
        trimLast(line);
    }
    if (line.runs.empty()) {
        line.runs.push_back({std::string(kEllipsis), item});
    } else {
        line.runs.back().text += kEllipsis;
    }
    line.plain += kEllipsis;
}

/** Fills the lines of one message, word by word. */
class LineFiller {
public:
    LineFiller(const TextPainter& text, s32 limit) : m_text(text), m_limit(limit) {}

    void add(std::string_view word, bool item) {
        std::string rest(word);
        while (!rest.empty() && !m_full) {
            Line& line = m_lines[m_index];
            if (fits(line, rest)) {
                append(line, rest, item);
                return;
            }
            if (m_index + 1 == kLines) {
                ellipsize(m_text, line, rest, item, m_limit);
                m_full = true;
                return;
            }
            if (!line.plain.empty()) {
                ++m_index; // the whole word moves to the next line
                continue;
            }
            // Alone on a line and still too long: break it where the line ends.
            const usize count = fittingPrefix(m_text, line, rest, m_limit, {});
            if (count == 0) {
                m_full = true; // not even one character fits: stop rather than overflow
                return;
            }
            append(line, std::string_view(rest).substr(0, count), item);
            rest.erase(0, count);
            ++m_index;
        }
    }

    const Layout& lines() const { return m_lines; }

private:
    bool fits(const Line& line, const std::string& word) const {
        const std::string candidate = line.plain.empty() ? word : line.plain + " " + word;
        return widthOf(m_text, candidate) <= m_limit;
    }

    const TextPainter& m_text;
    s32 m_limit;
    Layout m_lines{};
    usize m_index = 0;
    bool m_full = false;
};

} // namespace

void ItemMessagePanel::record(const Message& message) {
    // Newest at the front; at the cap the shift writes over the oldest instead of growing.
    const usize count = std::min(m_count + 1, kMaxEntries);
    for (usize i = count - 1; i > 0; --i) {
        m_entries[i] = std::move(m_entries[i - 1]);
    }
    Entry fresh;
    fresh.message = {capped(message.sender), capped(message.receiver), capped(message.item),
                     message.priority};
    m_entries[0] = std::move(fresh);
    m_count = count;
}

void ItemMessagePanel::tick(u32 ticks) {
    usize kept = 0;
    for (usize i = 0; i < m_count; ++i) {
        Entry& entry = m_entries[i];
        entry.ticksLeft = static_cast<u16>(
            static_cast<u32>(entry.ticksLeft) > ticks ? entry.ticksLeft - ticks : 0);
        if (entry.ticksLeft == 0) {
            continue;
        }
        if (kept != i) {
            m_entries[kept] = std::move(entry);
        }
        ++kept;
    }
    m_count = kept;
}

f32 ItemMessagePanel::fade(usize index) const {
    if (index >= m_count) {
        return 0.0f;
    }
    const u16 left = m_entries[index].ticksLeft;
    return left > kFadeTicks ? 1.0f : static_cast<f32>(left) / static_cast<f32>(kFadeTicks);
}

void ItemMessagePanel::clear() {
    m_entries = {};
    m_count = 0;
}

Color ItemMessagePanel::colorFor(ItemPriority priority) {
    switch (priority) {
    case ItemPriority::Useful: return Color{50, 80, 230, 255};       // dark blue
    case ItemPriority::Progression: return Color{190, 90, 255, 255}; // purple
    case ItemPriority::Trap: return Color{255, 60, 60, 255};         // red
    case ItemPriority::Filler: break;
    }
    return Color{140, 200, 255, 255}; // light blue
}

ItemMessagePanel::Layout ItemMessagePanel::layout(const TextPainter& text, const Message& message,
                                                  s32 limit) {
    LineFiller filler(text, limit);
    for (const Token& token : tokensOf(message)) {
        filler.add(token.text, token.item);
    }
    return filler.lines();
}

void ItemMessagePanel::draw(Canvas& canvas, f32 width, const TextPainter& text) const {
    if (m_count == 0 || !text.ready()) {
        return; // TextPainter::draw verifies readiness; a HUD drawn before the font is bound
                // must not reach it.
    }
    const s32 lineHeight = text.lineHeight(kTextScale);
    const f32 panelWidth = width * kWidthFraction;
    const f32 left = width - kEdgeMargin - panelWidth;
    const f32 blockHeight = static_cast<f32>(lineHeight) * static_cast<f32>(kLinesPerMessage);
    const f32 panelHeight = (static_cast<f32>(m_count) * blockHeight) + (2.0f * kPadding);
    // Entries age together and the newest is always index 0, so its fade is the strongest one in
    // the panel: the backdrop dims only once every message is on its way out.
    canvas.fill(Rect{left, kTopMargin, panelWidth, panelHeight},
                Color{0, 0, 0, static_cast<u8>(static_cast<f32>(kBackdropAlpha) * fade(0))});
    const auto limit = static_cast<s32>(panelWidth - (2.0f * kPadding));
    for (usize i = 0; i < m_count; ++i) {
        drawMessage(canvas, text, i, left, limit, lineHeight);
    }
}

void ItemMessagePanel::drawMessage(Canvas& canvas, const TextPainter& text, usize index, f32 left,
                                   s32 limit, s32 lineHeight) const {
    const Entry& entry = m_entries[index];
    const Layout lines = layout(text, entry.message, limit);
    const auto alpha = static_cast<u8>(255.0f * fade(index));
    const s32 top = static_cast<s32>(kTopMargin + kPadding) +
                    (static_cast<s32>(index * kLinesPerMessage) * lineHeight);
    TextStyle style;
    style.scale = kTextScale;
    for (usize row = 0; row < kLinesPerMessage; ++row) {
        auto x = static_cast<s32>(left + kPadding);
        const s32 y = top + (static_cast<s32>(row) * lineHeight);
        for (const Run& run : lines[row].runs) {
            style.color =
                (run.item ? colorFor(entry.message.priority) : Color::white()).withAlpha(alpha);
            x = text.draw(canvas, x, y, run.text, style);
        }
    }
}

} // namespace gdl::game

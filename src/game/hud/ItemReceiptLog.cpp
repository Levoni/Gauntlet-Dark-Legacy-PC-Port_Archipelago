#include "game/hud/ItemReceiptLog.h"

#include <algorithm>
#include <string>
#include <utility>

namespace gdl::game {

namespace {
// Returned by `log()` for a player outside the four boxes. Not `constexpr`: `Entry` holds a
// `std::string`, so `PlayerLog` is not a literal type.
const ItemReceiptLog::PlayerLog kNoLog{};
} // namespace

ItemReceiptLog::PlayerLog* ItemReceiptLog::slot(s32 player) {
    return player < 0 || static_cast<usize>(player) >= kPlayers
               ? nullptr
               : &m_players[static_cast<usize>(player)];
}

const ItemReceiptLog::PlayerLog* ItemReceiptLog::slot(s32 player) const {
    return player < 0 || static_cast<usize>(player) >= kPlayers
               ? nullptr
               : &m_players[static_cast<usize>(player)];
}

void ItemReceiptLog::record(s32 player, std::string_view name, u16 quantity) {
    PlayerLog* const log = slot(player);
    if (log == nullptr) {
        return;
    }
    // Newest at the front; at the cap the shift writes over the oldest instead of growing.
    const usize count = std::min(log->count + 1, kMaxEntries);
    for (usize i = count - 1; i > 0; --i) {
        log->entries[i] = std::move(log->entries[i - 1]);
    }
    log->entries[0] = Entry{};
    log->entries[0].name.assign(name.substr(0, kNameCap));
    log->entries[0].quantity = quantity == 0 ? 1 : quantity;
    log->count = count;
}

void ItemReceiptLog::tick(s32 player, u32 ticks) {
    PlayerLog* const log = slot(player);
    if (log == nullptr) {
        return;
    }
    age(*log, ticks);
}

void ItemReceiptLog::tickAll(u32 ticks) {
    for (PlayerLog& log : m_players) {
        age(log, ticks);
    }
}

void ItemReceiptLog::age(PlayerLog& log, u32 ticks) {
    usize kept = 0;
    for (usize i = 0; i < log.count; ++i) {
        Entry& entry = log.entries[i];
        entry.ticksLeft = static_cast<u16>(
            static_cast<u32>(entry.ticksLeft) > ticks ? entry.ticksLeft - ticks : 0);
        if (entry.ticksLeft == 0) {
            continue;
        }
        if (kept != i) {
            log.entries[kept] = std::move(entry);
        }
        ++kept;
    }
    log.count = kept;
}

f32 ItemReceiptLog::fade(s32 player, usize index) const {
    const PlayerLog* const log = slot(player);
    if (log == nullptr || index >= log->count) {
        return 0.0f;
    }
    const u16 left = log->entries[index].ticksLeft;
    return left > kFadeTicks ? 1.0f : static_cast<f32>(left) / static_cast<f32>(kFadeTicks);
}

bool ItemReceiptLog::anyVisible(s32 player) const {
    const PlayerLog* const log = slot(player);
    return log != nullptr && log->count > 0;
}

const ItemReceiptLog::PlayerLog& ItemReceiptLog::log(s32 player) const {
    const PlayerLog* const found = slot(player);
    return found != nullptr ? *found : kNoLog;
}

void ItemReceiptLog::clear() {
    m_players = {};
}

void ItemReceiptLog::draw(Canvas& canvas, s32 player, f32 width, const TextPainter& text) const {
    const PlayerLog* const entries = slot(player);
    if (entries == nullptr || entries->count == 0 || !text.ready()) {
        return; // TextPainter::draw verifies readiness; a HUD drawn before the font is bound
                // must not reach it.
    }
    const s32 lineHeight = text.lineHeight(kTextScale);
    // slot() above has already confined `player` to the four boxes.
    const f32 right = width - kEdgeMargin - static_cast<f32>(player) * (kPanelWidth + kPlayerGap);
    const f32 left = right - kPanelWidth;
    const f32 panelHeight =
        static_cast<f32>(entries->count) * static_cast<f32>(lineHeight) + 2.0f * kPadding;

    // Entries age together and the newest is always index 0, so its fade is the strongest one
    // in the panel: the corner dims only once every line in it is on its way out, rather than
    // dimming and snapping back each time the oldest line expires.
    const f32 backdrop = fade(player, 0);
    canvas.fill(Rect{left, kTopMargin, kPanelWidth, panelHeight},
                Color{0, 0, 0, static_cast<u8>(static_cast<f32>(kBackdropAlpha) * backdrop)});

    TextStyle style;
    style.scale = kTextScale;
    const s32 textLimit = static_cast<s32>(kPanelWidth) - 2 * static_cast<s32>(kPadding);
    for (usize i = 0; i < entries->count; ++i) {
        const Entry& entry = entries->entries[i];
        std::string line = entry.name;
        if (entry.quantity > 1) {
            line += " x" + std::to_string(entry.quantity); // ASCII: the font has no '×'
        }
        while (!line.empty() && text.measure(line, kTextScale) > textLimit) {
            if (line.size() > 3 &&
                text.measure(line.substr(0, line.size() - 3) + "...", kTextScale) <= textLimit) {
                line = line.substr(0, line.size() - 3) + "...";
                break;
            }
            line.pop_back();
        }
        style.color = Color::white().withAlpha(static_cast<u8>(255.0f * fade(player, i)));
        text.draw(canvas, static_cast<s32>(left + kPadding),
                  static_cast<s32>(kTopMargin + kPadding) + static_cast<s32>(i) * lineHeight, line,
                  style);
    }
}

} // namespace gdl::game

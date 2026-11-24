#include <algorithm>
#include <span>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "engine/assets/BitmapFont.h"
#include "engine/core/Types.h"
#include "engine/math/Math.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"

#include "FakeRenderDevice.h"
#include "game/hud/ItemReceiptLog.h"
namespace {
using namespace gdl;
using namespace gdl::game;

const ItemReceiptLog::Entry& first(const ItemReceiptLog& receipts, s32 player) {
    return receipts.log(player).entries[0];
}
constexpr u16 kHalfFade = ItemReceiptLog::kFadeTicks / 2;

/** A font, a sheet and a canvas, so the log's own drawing can be inspected. */
struct ReceiptCanvas {
    test::FakeRenderDevice device;
    const BitmapFont font = BitmapFont::fromGlyphs(10, 4, {{'A', 6, 0, 0}, {'B', 8, 6, 0}});
    const test::FakeTexture sheet{32, 16};
    TextPainter text;

    ReceiptCanvas() { text.setFont(&font, &sheet); }

    std::span<const test::RecordedDraw> draws() const { return device.draws; }

    void paint(const ItemReceiptLog& receipts, s32 player, f32 width) {
        device.draws.clear();
        Canvas canvas;
        canvas.begin(device, Mat4{1.0f});
        receipts.draw(canvas, player, width, text);
        canvas.end();
    }

    /** The backdrop fill: the only draw taken from the device's white texture. */
    const test::RecordedDraw* backdrop() const {
        const auto found = std::ranges::find_if(device.draws, [this](const test::RecordedDraw& d) {
            return d.texture == &device.whiteTexture();
        });
        return found == device.draws.end() ? nullptr : &*found;
    }

    usize glyphDraws() const {
        return static_cast<usize>(std::ranges::count_if(
            device.draws, [this](const test::RecordedDraw& d) { return d.texture == &sheet; }));
    }
};

f32 lowestX(const test::RecordedDraw& draw) {
    f32 left = 1.0e9f;
    for (const auto& vertex : draw.vertices) {
        left = std::min(left, vertex.position.x);
    }
    return left;
}

f32 highestX(const test::RecordedDraw& draw) {
    f32 right = -1.0e9f;
    for (const auto& vertex : draw.vertices) {
        right = std::max(right, vertex.position.x);
    }
    return right;
}

f32 highestY(const test::RecordedDraw& draw) {
    f32 top = 1.0e9f;
    for (const auto& vertex : draw.vertices) {
        top = std::min(top, vertex.position.y);
    }
    return top;
}
} // namespace

TEST_CASE("a receipt joins the log at full lifetime, newest first", "[receipt-log]") {
    ItemReceiptLog receipts;
    REQUIRE(receipts.log(0).count == 0);
    REQUIRE_FALSE(receipts.anyVisible(0));

    receipts.record(0, "Food", 1);
    REQUIRE(receipts.log(0).count == 1);
    REQUIRE(first(receipts, 0).name == "Food");
    REQUIRE(first(receipts, 0).quantity == 1);
    REQUIRE(first(receipts, 0).ticksLeft == ItemReceiptLog::kLifetime);
    REQUIRE(receipts.anyVisible(0));

    receipts.record(0, "Key", 1);
    receipts.record(0, "Rune D1", 1);
    REQUIRE(first(receipts, 0).name == "Rune D1");
    REQUIRE(receipts.log(0).entries[1].name == "Key");
    REQUIRE(receipts.log(0).entries[2].name == "Food");

    // A quantity of nought would read as nothing, so it reads as one.
    receipts.record(1, "Torch", 0);
    REQUIRE(first(receipts, 1).quantity == 1);

    // Only the four boxes have a log.
    receipts.record(9, "Key", 1);
    receipts.record(-1, "Key", 1);
    REQUIRE(receipts.log(9).count == 0);
    REQUIRE(receipts.log(-1).count == 0);
}

TEST_CASE("the log holds five receipts and the oldest gives way", "[receipt-log]") {
    ItemReceiptLog receipts;
    for (s32 i = 0; i < 6; ++i) {
        receipts.record(0, "Item" + std::to_string(i), 1);
    }
    REQUIRE(receipts.log(0).count == ItemReceiptLog::kMaxEntries);
    REQUIRE(first(receipts, 0).name == "Item5");
    REQUIRE(receipts.log(0).entries[ItemReceiptLog::kMaxEntries - 1].name == "Item1");
}

TEST_CASE("each player has their own log", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Key", 1);
    REQUIRE(receipts.log(0).count == 1);
    REQUIRE(receipts.log(1).count == 0);
    REQUIRE_FALSE(receipts.anyVisible(1));
}

TEST_CASE("a long item name is cut where it is stored", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, std::string(ItemReceiptLog::kNameCap + 8, 'A'), 1);
    REQUIRE(receipts.log(0).entries[0].name.size() == ItemReceiptLog::kNameCap);
}

TEST_CASE("receipts count down and expire on their own", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Key", 1);
    receipts.record(1, "Apple", 1);

    receipts.tick(0, 60);
    REQUIRE(receipts.log(0).entries[0].ticksLeft == ItemReceiptLog::kLifetime - 60);
    REQUIRE(receipts.log(1).entries[0].ticksLeft == ItemReceiptLog::kLifetime); // untouched

    receipts.tick(0, ItemReceiptLog::kLifetime - 61); // one tick of life left
    REQUIRE(receipts.log(0).count == 1);
    receipts.tick(0, 1);
    REQUIRE(receipts.log(0).count == 0);
    REQUIRE_FALSE(receipts.anyVisible(0));

    // tickAll ages every box, and a tick past the end of life leaves nothing behind.
    receipts.record(2, "Torch", 1);
    receipts.tickAll(ItemReceiptLog::kLifetime + 1);
    for (s32 player = 0; player < ItemReceiptLog::kPlayers; ++player) {
        REQUIRE(receipts.log(player).count == 0);
    }
}

TEST_CASE("entries compact down, newest first, as older ones expire", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Old", 1);
    receipts.tick(0, ItemReceiptLog::kLifetime - 30);
    receipts.record(0, "New", 1);
    REQUIRE(receipts.log(0).count == 2);
    receipts.tick(0, 31);
    REQUIRE(receipts.log(0).count == 1);
    REQUIRE(first(receipts, 0).name == "New");
}

TEST_CASE("an entry fades only over its last second", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Key", 1);
    REQUIRE(receipts.fade(0, 0) == 1.0f);

    receipts.tick(0, ItemReceiptLog::kLifetime - ItemReceiptLog::kFadeTicks);
    REQUIRE(receipts.fade(0, 0) == 1.0f); // the last tick before the fade

    receipts.tick(0, ItemReceiptLog::kFadeTicks / 2);
    REQUIRE(receipts.fade(0, 0) == 0.5f);

    REQUIRE(receipts.fade(0, 9) == 0.0f); // no such entry
}

TEST_CASE("clearing drops every box", "[receipt-log]") {
    ItemReceiptLog receipts;
    for (s32 player = 0; player < ItemReceiptLog::kPlayers; ++player) {
        receipts.record(player, "Key", 1);
    }
    receipts.clear();
    for (s32 player = 0; player < ItemReceiptLog::kPlayers; ++player) {
        REQUIRE(receipts.log(player).count == 0);
        REQUIRE_FALSE(receipts.anyVisible(player));
    }
}

TEST_CASE("the receipt panel sits in the top-right corner", "[receipt-log]") {
    ReceiptCanvas stage;
    ItemReceiptLog receipts;
    receipts.record(0, "AB", 1);
    stage.paint(receipts, 0, 512.0f);

    const test::RecordedDraw* panel = stage.backdrop();
    REQUIRE(panel != nullptr);
    CHECK(highestX(*panel) == 512.0f - ItemReceiptLog::kEdgeMargin);
    CHECK(lowestX(*panel) == 512.0f - ItemReceiptLog::kEdgeMargin - ItemReceiptLog::kPanelWidth);
    CHECK(highestY(*panel) == ItemReceiptLog::kTopMargin);
    CHECK(stage.glyphDraws() > 0); // the item's own name is drawn from the font sheet

    // A second player's panel sits one panel and a gap to the left, never overlapping.
    receipts.record(1, "AB", 1);
    stage.paint(receipts, 1, 512.0f);
    const test::RecordedDraw* second = stage.backdrop();
    REQUIRE(second != nullptr);
    CHECK(highestX(*second) == 512.0f - ItemReceiptLog::kEdgeMargin - ItemReceiptLog::kPanelWidth -
                                   ItemReceiptLog::kPlayerGap);

    // Four players all fit on the 512-wide canvas: the leftmost panel keeps a positive left edge.
    receipts.record(2, "AB", 1);
    receipts.record(3, "AB", 1);
    stage.paint(receipts, 3, 512.0f);
    const test::RecordedDraw* fourth = stage.backdrop();
    REQUIRE(fourth != nullptr);
    CHECK(lowestX(*fourth) > 0.0f);
}

TEST_CASE("the receipt panel and its text fade together", "[receipt-log]") {
    ReceiptCanvas stage;
    ItemReceiptLog receipts;
    receipts.record(0, "AB", 1);

    stage.paint(receipts, 0, 512.0f);
    const test::RecordedDraw* panel = stage.backdrop();
    REQUIRE(panel != nullptr);
    REQUIRE(panel->vertices.size() > 3);
    CHECK(panel->vertices[0].color.a == ItemReceiptLog::kBackdropAlpha);
    CHECK(panel->vertices[0].color.r == 0);
    const auto glyphs = std::ranges::find_if(
        stage.draws(), [&stage](const test::RecordedDraw& d) { return d.texture == &stage.sheet; });
    REQUIRE(glyphs != stage.draws().end());
    CHECK(glyphs->vertices[0].color.a == 255);

    // Halfway through the last second, both are at half strength.
    receipts.tick(0, ItemReceiptLog::kLifetime - ItemReceiptLog::kFadeTicks / 2);
    stage.paint(receipts, 0, 512.0f);
    panel = stage.backdrop();
    REQUIRE(panel != nullptr);
    CHECK(panel->vertices[0].color.a == ItemReceiptLog::kBackdropAlpha / 2);
}

TEST_CASE("the panel stays solid while a newer receipt is still fresh", "[receipt-log]") {
    ReceiptCanvas stage;
    ItemReceiptLog receipts;
    receipts.record(0, "AB", 1);                             // the older line
    receipts.tick(0, ItemReceiptLog::kLifetime - kHalfFade); // now fading
    receipts.record(0, "BA", 1);                             // a fresh line on top

    stage.paint(receipts, 0, 512.0f);
    const test::RecordedDraw* panel = stage.backdrop();
    REQUIRE(panel != nullptr);
    // The corner still has a line at full strength, so the backdrop must not have dimmed with
    // the older one: it fades only once every line is on its way out.
    CHECK(panel->vertices[0].color.a == ItemReceiptLog::kBackdropAlpha);
}

TEST_CASE("an empty or expired receipt log draws nothing", "[receipt-log]") {
    ReceiptCanvas stage;
    ItemReceiptLog receipts;
    stage.paint(receipts, 0, 512.0f);
    REQUIRE(stage.device.draws.empty());

    receipts.record(0, "AB", 1);
    receipts.tick(0, ItemReceiptLog::kLifetime + 1);
    stage.paint(receipts, 0, 512.0f);
    REQUIRE(stage.device.draws.empty());
}

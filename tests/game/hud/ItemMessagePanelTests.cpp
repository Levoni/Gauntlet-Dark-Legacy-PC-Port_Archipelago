#include <algorithm>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/assets/BitmapFont.h"
#include "engine/core/Types.h"
#include "engine/math/Math.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"

#include "FakeRenderDevice.h"
#include "game/hud/ItemMessagePanel.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ItemPriority;

/** Every glyph is 10 wide, and so is a space, so each character advances 3 px at the panel's
 * text scale of 0.30, and a line is 3 px high. A 512-wide canvas gives a 128-wide panel and a
 * text width of 120 px (40 characters). */
struct Stage {
    test::FakeRenderDevice device;
    BitmapFont font = BitmapFont::fromGlyphs(10, 10, glyphs());
    test::FakeTexture sheet{128, 16};
    TextPainter text;

    Stage() { text.setFont(&font, &sheet); }

    static std::vector<BitmapGlyph> glyphs() {
        std::vector<BitmapGlyph> out;
        s32 x = 0;
        for (const char c : std::string("ABsento.")) {
            out.push_back({c, 10, x, 0});
            x += 10;
        }
        return out;
    }

    void paint(const ItemMessagePanel& panel, f32 width) {
        device.draws.clear();
        Canvas canvas;
        canvas.begin(device, Mat4{1.0f});
        panel.draw(canvas, width, text);
        canvas.end();
    }

    /** The backdrop fill: the only draw taken from the device's white texture. */
    const test::RecordedDraw* backdrop() const {
        const auto found = std::ranges::find_if(device.draws, [this](const test::RecordedDraw& d) {
            return d.texture == &device.whiteTexture();
        });
        return found == device.draws.end() ? nullptr : &*found;
    }

    /** The vertices of every glyph quad, in draw order. */
    std::vector<ImmediateVertex> glyphVertices() const {
        std::vector<ImmediateVertex> out;
        for (const auto& draw : device.draws) {
            if (draw.texture == &sheet) {
                out.insert(out.end(), draw.vertices.begin(), draw.vertices.end());
            }
        }
        return out;
    }
};

f32 minX(const test::RecordedDraw& d) {
    f32 v = 1.0e9f;
    for (const auto& vertex : d.vertices) {
        v = std::min(v, vertex.position.x);
    }
    return v;
}

f32 maxX(const test::RecordedDraw& d) {
    f32 v = -1.0e9f;
    for (const auto& vertex : d.vertices) {
        v = std::max(v, vertex.position.x);
    }
    return v;
}

f32 minY(const test::RecordedDraw& d) {
    f32 v = 1.0e9f;
    for (const auto& vertex : d.vertices) {
        v = std::min(v, vertex.position.y);
    }
    return v;
}

f32 maxY(const test::RecordedDraw& d) {
    f32 v = -1.0e9f;
    for (const auto& vertex : d.vertices) {
        v = std::max(v, vertex.position.y);
    }
    return v;
}

f32 heightOf(const test::RecordedDraw& d) {
    return maxY(d) - minY(d);
}

bool hasColor(const std::vector<ImmediateVertex>& vertices, Color want) {
    return std::ranges::any_of(vertices, [&](const ImmediateVertex& v) {
        return v.color.r == want.r && v.color.g == want.g && v.color.b == want.b;
    });
}

ItemMessagePanel::Message message(std::string sender, std::string item, std::string receiver,
                                  ItemPriority priority = ItemPriority::Filler) {
    return {std::move(sender), std::move(receiver), std::move(item), priority};
}
} // namespace

// ---- storage -----------------------------------------------------------------------------------

TEST_CASE("a message joins the panel at full lifetime, newest first", "[item-message]") {
    ItemMessagePanel panel;
    REQUIRE(panel.count() == 0);
    panel.record(message("A", "B", "A"));
    panel.record(message("B", "A", "B", ItemPriority::Trap));
    REQUIRE(panel.count() == 2);
    CHECK(panel.entry(0).message.item == "A");
    CHECK(panel.entry(0).message.priority == ItemPriority::Trap);
    CHECK(panel.entry(1).message.item == "B");
    CHECK(panel.entry(0).ticksLeft == ItemMessagePanel::kLifetime);
}

TEST_CASE("the panel holds five messages and the oldest gives way", "[item-message]") {
    ItemMessagePanel panel;
    for (int i = 0; i < 6; ++i) {
        panel.record(message("A", "Item" + std::to_string(i), "B"));
    }
    REQUIRE(panel.count() == ItemMessagePanel::kMaxEntries);
    CHECK(panel.entry(0).message.item == "Item5");
    CHECK(panel.entry(ItemMessagePanel::kMaxEntries - 1).message.item == "Item1");
}

TEST_CASE("long names are cut where they are stored", "[item-message]") {
    ItemMessagePanel panel;
    const std::string longName(ItemMessagePanel::kNameCap + 10, 'A');
    panel.record(message(longName, longName, longName));
    CHECK(panel.entry(0).message.sender.size() == ItemMessagePanel::kNameCap);
    CHECK(panel.entry(0).message.item.size() == ItemMessagePanel::kNameCap);
    CHECK(panel.entry(0).message.receiver.size() == ItemMessagePanel::kNameCap);
}

TEST_CASE("messages count down and expire, keeping the newer ones in order", "[item-message]") {
    ItemMessagePanel panel;
    panel.record(message("A", "Old", "B"));
    panel.tick(ItemMessagePanel::kLifetime - 30);
    panel.record(message("A", "New", "B"));
    REQUIRE(panel.count() == 2);
    panel.tick(31);
    REQUIRE(panel.count() == 1);
    CHECK(panel.entry(0).message.item == "New");
    panel.tick(ItemMessagePanel::kLifetime + 1);
    CHECK(panel.count() == 0);
}

TEST_CASE("a message fades only over its last second", "[item-message]") {
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    CHECK(panel.fade(0) == 1.0f);
    panel.tick(ItemMessagePanel::kLifetime - ItemMessagePanel::kFadeTicks);
    CHECK(panel.fade(0) == 1.0f);
    panel.tick(ItemMessagePanel::kFadeTicks / 2);
    CHECK(panel.fade(0) == 0.5f);
    CHECK(panel.fade(9) == 0.0f);
}

TEST_CASE("clearing empties the panel", "[item-message]") {
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    panel.clear();
    CHECK(panel.count() == 0);
}

// ---- layout ------------------------------------------------------------------------------------

TEST_CASE("a short message sits on one line, with only the item run colored", "[item-message]") {
    const Stage stage;
    const auto lines = ItemMessagePanel::layout(stage.text, message("A", "B", "A"), 120);
    CHECK(lines[0].plain == "A sent B to A");
    CHECK(lines[1].plain.empty());
    REQUIRE(lines[0].runs.size() == 3);
    CHECK(lines[0].runs[0].text == "A sent");
    CHECK_FALSE(lines[0].runs[0].item);
    CHECK(lines[0].runs[1].text == " B");
    CHECK(lines[0].runs[1].item);
    CHECK(lines[0].runs[2].text == " to A");
    CHECK_FALSE(lines[0].runs[2].item);
}

TEST_CASE("a message wraps onto a second line at a word boundary", "[item-message]") {
    const Stage stage;
    // 24 px is 8 characters: "A sent B" fits, "A sent B to" does not.
    const auto lines = ItemMessagePanel::layout(stage.text, message("A", "B", "A"), 24);
    CHECK(lines[0].plain == "A sent B");
    CHECK(lines[1].plain == "to A");
}

TEST_CASE("text past the second line is cut with an ellipsis", "[item-message]") {
    const Stage stage;
    const auto lines = ItemMessagePanel::layout(stage.text, message("AAAA", "BBBB", "AAAA"), 24);
    CHECK(lines[0].plain == "AAAA");
    CHECK(lines[1].plain == "sent...");
}

TEST_CASE("a word longer than a line is broken, and the end is cut with an ellipsis",
          "[item-message]") {
    const Stage stage;
    const auto lines =
        ItemMessagePanel::layout(stage.text, message(std::string(10, 'A'), "B", "A"), 24);
    CHECK(lines[0].plain == "AAAAAAAA");
    CHECK(lines[1].plain == "AA se...");
}

TEST_CASE("a cut item name keeps its color up to the ellipsis", "[item-message]") {
    const Stage stage;
    // "A sent" fills line one; line two has room for "BBBBB" and "..." but not the whole name.
    const auto lines = ItemMessagePanel::layout(stage.text, message("A", "BBBBBBBBBB", "A"), 24);
    CHECK(lines[0].plain == "A sent");
    CHECK(lines[1].plain == "BBBBB...");
    REQUIRE(lines[1].runs.size() == 1);
    CHECK(lines[1].runs[0].item);
}

TEST_CASE("empty names leave only the words that are there", "[item-message]") {
    const Stage stage;
    CHECK(ItemMessagePanel::layout(stage.text, message("", "B", "A"), 120)[0].plain ==
          "sent B to A");
    CHECK(ItemMessagePanel::layout(stage.text, message("A", "", "A"), 120)[0].plain ==
          "A sent to A");
}

TEST_CASE("characters the font lacks take no room and cannot break the layout", "[item-message]") {
    const Stage stage;
    // 'Z' and 'X' are not in the test font, so they measure 0 wide.
    const auto lines = ItemMessagePanel::layout(
        stage.text, message("ZZZZZZZZZZZZ", "XXXXXXXXXXXX", "ZZZZZZZZZZZZ"), 24);
    for (const auto& line : lines) {
        CHECK(stage.text.measure(line.plain, ItemMessagePanel::kTextScale) <= 24);
    }
    CHECK(lines[0].plain.contains("ZZZZ"));
}

TEST_CASE("a width too narrow for anything stays within the width", "[item-message]") {
    const Stage stage;
    // 6 px fits two characters but not "..." (9 px); 2 px fits nothing.
    for (const s32 limit : {6, 2}) {
        const auto lines =
            ItemMessagePanel::layout(stage.text, message("AAAA", "BBBB", "A"), limit);
        for (const auto& line : lines) {
            CHECK(stage.text.measure(line.plain, ItemMessagePanel::kTextScale) <= limit);
        }
    }
}

TEST_CASE("the text scale is 0.30", "[item-message]") {
    CHECK(ItemMessagePanel::kTextScale == 0.30f);
    CHECK(ItemMessagePanel::kWidthFraction == 0.25f);
}

TEST_CASE("a layout never exceeds its width", "[item-message]") {
    const Stage stage;
    for (const s32 limit : {9, 24, 30, 45, 60, 120}) {
        const auto lines = ItemMessagePanel::layout(
            stage.text, message("AAAAAAA", "BBBBBBBBBBBB", "AAAAAAAAAAAAAA"), limit);
        for (const auto& line : lines) {
            CHECK(stage.text.measure(line.plain, ItemMessagePanel::kTextScale) <= limit);
        }
    }
}

// ---- drawing -----------------------------------------------------------------------------------

TEST_CASE("the panel is a quarter of the width, in the top-right corner", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    stage.paint(panel, 512.0f);
    const test::RecordedDraw* backdrop = stage.backdrop();
    REQUIRE(backdrop != nullptr);
    CHECK(maxX(*backdrop) == 512.0f - ItemMessagePanel::kEdgeMargin);
    CHECK(maxX(*backdrop) - minX(*backdrop) == 128.0f);
    CHECK(minY(*backdrop) == ItemMessagePanel::kTopMargin);
}

TEST_CASE("a short and a long message take the same height", "[item-message]") {
    Stage stage;
    ItemMessagePanel shortPanel;
    shortPanel.record(message("A", "B", "A"));
    stage.paint(shortPanel, 512.0f);
    REQUIRE(stage.backdrop() != nullptr);
    const f32 shortHeight = heightOf(*stage.backdrop());

    ItemMessagePanel longPanel;
    longPanel.record(message("A", std::string(30, 'B'), "A"));
    stage.paint(longPanel, 512.0f);
    REQUIRE(stage.backdrop() != nullptr);
    const f32 longHeight = heightOf(*stage.backdrop());

    // Two lines of 3 px plus the padding at the top and the bottom.
    CHECK(shortHeight == (2.0f * 3.0f) + (2.0f * ItemMessagePanel::kPadding));
    CHECK(longHeight == shortHeight);
}

TEST_CASE("each message adds one fixed block of height", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    panel.record(message("A", std::string(30, 'B'), "A"));
    stage.paint(panel, 512.0f);
    REQUIRE(stage.backdrop() != nullptr);
    CHECK(heightOf(*stage.backdrop()) ==
          (2.0f * (2.0f * 3.0f)) + (2.0f * ItemMessagePanel::kPadding));
}

TEST_CASE("the item name is drawn in its priority color and the rest in white", "[item-message]") {
    Stage stage;
    for (const ItemPriority priority : {ItemPriority::Filler, ItemPriority::Useful,
                                        ItemPriority::Progression, ItemPriority::Trap}) {
        ItemMessagePanel panel;
        panel.record(message("A", "B", "A", priority));
        stage.paint(panel, 512.0f);
        const auto vertices = stage.glyphVertices();
        CHECK(hasColor(vertices, ItemMessagePanel::colorFor(priority)));
        CHECK(hasColor(vertices, Color::white()));
    }
}

TEST_CASE("the four priority colors read as light blue, dark blue, purple and red",
          "[item-message]") {
    const Color filler = ItemMessagePanel::colorFor(ItemPriority::Filler);
    const Color useful = ItemMessagePanel::colorFor(ItemPriority::Useful);
    const Color progression = ItemMessagePanel::colorFor(ItemPriority::Progression);
    const Color trap = ItemMessagePanel::colorFor(ItemPriority::Trap);
    CHECK(filler.b > filler.r);
    CHECK(useful.b > useful.r);
    CHECK(filler.g > useful.g); // the light blue is the lighter one
    CHECK(progression.r > progression.g);
    CHECK(progression.b > progression.g);
    CHECK(trap.r > trap.g);
    CHECK(trap.r > trap.b);
}

TEST_CASE("the backdrop and the text fade together", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    stage.paint(panel, 512.0f);
    REQUIRE(stage.backdrop() != nullptr);
    CHECK(stage.backdrop()->vertices[0].color.a == ItemMessagePanel::kBackdropAlpha);
    REQUIRE_FALSE(stage.glyphVertices().empty());
    CHECK(stage.glyphVertices()[0].color.a == 255);
    panel.tick(ItemMessagePanel::kLifetime - (ItemMessagePanel::kFadeTicks / 2));
    stage.paint(panel, 512.0f);
    REQUIRE(stage.backdrop() != nullptr);
    CHECK(stage.backdrop()->vertices[0].color.a == ItemMessagePanel::kBackdropAlpha / 2);
    CHECK(stage.glyphVertices()[0].color.a < 255);
}

TEST_CASE("the backdrop stays solid while a newer message is fresh", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    panel.tick(ItemMessagePanel::kLifetime - (ItemMessagePanel::kFadeTicks / 2));
    panel.record(message("B", "A", "B"));
    stage.paint(panel, 512.0f);
    REQUIRE(stage.backdrop() != nullptr);
    CHECK(stage.backdrop()->vertices[0].color.a == ItemMessagePanel::kBackdropAlpha);
}

TEST_CASE("an empty or expired panel draws nothing", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    stage.paint(panel, 512.0f);
    CHECK(stage.device.draws.empty());
    panel.record(message("A", "B", "A"));
    panel.tick(ItemMessagePanel::kLifetime + 1);
    stage.paint(panel, 512.0f);
    CHECK(stage.device.draws.empty());
}

TEST_CASE("a panel drawn before the font is bound draws nothing", "[item-message]") {
    test::FakeRenderDevice device;
    const TextPainter unbound;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    Canvas canvas;
    canvas.begin(device, Mat4{1.0f});
    panel.draw(canvas, 512.0f, unbound);
    canvas.end();
    CHECK(device.draws.empty());
}

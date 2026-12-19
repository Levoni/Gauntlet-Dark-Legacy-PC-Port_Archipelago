#include "game/menu/ArchipelagoConnectMenu.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <string_view>
#include <utility>

#include "engine/ui/Canvas.h"
#include "engine/ui/SystemFont.h"

namespace gdl::game {
namespace {

constexpr char kFirstPrintable = ' ';
constexpr char kLastPrintable = '~';
constexpr u32 kMaxPortValue = 65535;
constexpr usize kMaxLabel = 220;

std::unique_ptr<Texture> text(RenderDevice& device, const std::string& label) {
    if (label.empty()) {
        return {};
    }
    auto printable = label.substr(0, kMaxLabel);
    for (auto& c : printable) {
        if (c < kFirstPrintable || c > kLastPrintable) {
            c = '?';
        }
    }
    const auto image = rasterizeSystemText(printable, 32);
    return device.createTexture(
        {image.width, image.height, TextureFilter::Linear, TextureWrap::ClampToEdge}, image.pixels);
}

void draw(Canvas& canvas, const Texture* texture, f32 x, f32 y, f32 width, f32 height) {
    if (texture == nullptr) {
        return;
    }
    const f32 scale = std::min(width / static_cast<f32>(texture->width()),
                               height / static_cast<f32>(texture->height()));
    canvas.draw(*texture,
                {x, y, static_cast<f32>(texture->width()) * scale,
                 static_cast<f32>(texture->height()) * scale},
                Color::white());
}

bool isSpace(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

std::string trimmed(const std::string& value) {
    const auto first = std::ranges::find_if_not(value, isSpace);
    const auto last = std::ranges::find_if_not(value.rbegin(), value.rend(), isSpace).base();
    return first < last ? std::string(first, last) : std::string{};
}

bool onlyDigits(const std::string& value) {
    return std::ranges::all_of(value, [](char c) { return c >= '0' && c <= '9'; });
}

/** Whether the title bitmap font (font32) has a glyph for `c`. */
bool titleFontCanDraw(char c) {
    constexpr std::string_view kPunctuation = "!#$%&'(),./?~ ";
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || kPunctuation.contains(c);
}

/** The connection value behind menu row `index`; a row past the last reads the address. */
std::string ArchipelagoConnection::* fieldMember(usize index) {
    using Field = ArchipelagoConnectMenu::Field;
    switch (static_cast<Field>(index)) {
    case Field::Address: break;
    case Field::Port: return &ArchipelagoConnection::port;
    case Field::PlayerName: return &ArchipelagoConnection::playerName;
    case Field::Password: return &ArchipelagoConnection::password;
    }
    return &ArchipelagoConnection::address;
}

} // namespace

void ArchipelagoConnectMenu::open(const std::optional<ArchipelagoConnection>& values,
                                  std::string status) {
    m_values = values.value_or(
        ArchipelagoConnection{std::string(kDefaultAddress), std::string(kDefaultPort), {}, {}});
    m_status = std::move(status);
    m_selection = 0;
    m_editing = false;
    m_pointer.reset();
    m_open = true;
    m_dirty = true;
}

void ArchipelagoConnectMenu::close() {
    m_open = false;
    m_editing = false;
    m_title.reset();
    m_notice.reset();
    for (auto& row : m_rows) {
        row.reset();
    }
}

void ArchipelagoConnectMenu::setStatus(std::string status) {
    m_status = std::move(status);
    m_dirty = true;
}

std::optional<std::string> ArchipelagoConnectMenu::validate(const ArchipelagoConnection& values) {
    const std::string address = trimmed(values.address);
    const std::string port = trimmed(values.port);
    if (address.empty()) {
        return "Enter the server address.";
    }
    if (std::ranges::any_of(address, isSpace)) {
        return "The address cannot contain spaces.";
    }
    if (address.contains(':')) {
        return "Enter only the host name. Put the port in the Port field.";
    }
    if (port.empty() || port.size() > kMaxPort || !onlyDigits(port) || std::stoul(port) == 0 ||
        std::stoul(port) > kMaxPortValue) {
        return "The port must be a number from 1 to 65535.";
    }
    if (trimmed(values.playerName).empty()) {
        return "Enter your player name.";
    }
    return std::nullopt;
}

std::string connectingLabel(const ArchipelagoConnection& connection) {
    constexpr usize kMaxShown = 24;
    std::string address = connection.address.substr(0, kMaxShown);
    for (char& c : address) {
        if (!titleFontCanDraw(c)) {
            c = '?';
        }
    }
    if (connection.address.size() > kMaxShown) {
        address += "...";
    }
    return std::format("Connecting to {}, port {}...", address, connection.port);
}

Rect ArchipelagoConnectMenu::rowArea(usize row) {
    return {44, 100 + static_cast<f32>(row) * 27, 424, 24};
}

std::string& ArchipelagoConnectMenu::field(usize index) {
    return m_values.*fieldMember(index);
}

const std::string& ArchipelagoConnectMenu::field(usize index) const {
    return m_values.*fieldMember(index);
}

void ArchipelagoConnectMenu::type(const MenuInput& input) {
    if (m_selection >= kFieldCount) {
        return;
    }
    std::string& value = field(m_selection);
    const auto limit = std::array<usize, kFieldCount>{kMaxAddress, kMaxPort, kMaxPlayerName,
                                                      kMaxPassword}[m_selection];
    const auto kind = static_cast<Field>(m_selection);
    for (const char c : input.typed) {
        const bool allowed = kind == Field::Port ? (c >= '0' && c <= '9')
                             : kind == Field::Address
                                 ? (c > kFirstPrintable && c <= kLastPrintable)
                                 : (c >= kFirstPrintable && c <= kLastPrintable);
        if (allowed && value.size() < limit) {
            value.push_back(c);
            m_dirty = true;
        }
    }
    if (input.erase && !value.empty()) {
        value.pop_back();
        m_dirty = true;
    }
}

ArchipelagoConnectMenu::Event ArchipelagoConnectMenu::activate() {
    if (m_selection < kFieldCount) {
        m_editing = true;
        m_dirty = true;
        return {};
    }
    if (m_selection == kBackRow) {
        return {Action::Back};
    }
    if (const auto error = validate(m_values)) {
        setStatus(*error);
        return {};
    }
    m_values.address = trimmed(m_values.address);
    m_values.port = trimmed(m_values.port);
    m_values.playerName = trimmed(m_values.playerName);
    m_dirty = true;
    return {Action::Connect};
}

void ArchipelagoConnectMenu::move(bool up) {
    m_selection = (m_selection + (up ? kRowCount - 1 : 1)) % kRowCount;
    m_dirty = true;
}

ArchipelagoConnectMenu::Event ArchipelagoConnectMenu::update(const MenuInput& raw) {
    if (!m_open) {
        return {};
    }
    const auto input = mapMenuPointer(raw, m_pointerTransform);
    std::optional<usize> clicked;
    if (input.pointer && (input.pointer != m_pointer || input.pointerPressed)) {
        for (usize i = 0; i < kRowCount; ++i) {
            const auto area = rowArea(i);
            if (input.pointer->x >= area.x && input.pointer->x < area.right() &&
                input.pointer->y >= area.y && input.pointer->y < area.bottom()) {
                if (!m_editing && m_selection != i) {
                    m_selection = i;
                    m_dirty = true;
                }
                if (input.pointerPressed) {
                    clicked = i;
                }
            }
        }
        m_pointer = input.pointer;
    }
    if (m_editing) {
        type(input);
        const bool finish = input.select || input.start || input.back || input.escape;
        const bool leave = input.up || input.down || clicked.has_value();
        if (finish || leave) {
            m_editing = false;
            m_dirty = true;
        }
        if (clicked.has_value()) {
            m_selection = *clicked;
            return activate();
        }
        if (!finish && leave) {
            move(input.up);
        }
        return {};
    }
    if (input.back || input.escape || input.pointerBack) {
        return {Action::Back};
    }
    if (clicked.has_value()) {
        m_selection = *clicked;
        return activate();
    }
    if (input.up || input.down || input.pointerScroll != 0) {
        move(input.up || input.pointerScroll > 0);
    }
    return input.select || input.start ? activate() : Event{};
}

void ArchipelagoConnectMenu::render(RenderDevice& device, const Mat4& projection, f32 width,
                                    f32 height) {
    if (!m_open) {
        return;
    }
    m_pointerTransform = makeVirtualScreenTransform(projection, 512, 384, width, height);
    if (m_dirty) {
        m_dirty = false;
        static constexpr std::array<const char*, kFieldCount> kLabels{
            "Address", "Port", "Player name", "Password (optional)"};
        m_title = text(device, "Archipelago");
        for (usize i = 0; i < kFieldCount; ++i) {
            const bool password = static_cast<Field>(i) == Field::Password;
            std::string shown = password ? std::string(field(i).size(), '*') : field(i);
            if (m_editing && i == m_selection) {
                shown += '_';
            }
            m_rows[i] = text(device, std::string(kLabels[i]) + ":   " + shown);
        }
        m_rows[kConnectRow] = text(device, "Connect");
        m_rows[kBackRow] = text(device, "Back");
        m_notice = text(device, !m_status.empty() ? m_status
                                : m_editing       ? "Type, then press Enter to finish."
                                                  : "Select a field to edit it.");
    }
    Canvas canvas;
    canvas.begin(device, m_pointerTransform, {.depthWrite = false, .depthTest = false});
    canvas.fillScreen(Color::rgba(0, 0, 0, 190));
    canvas.fill({28, 30, 456, 324}, Color::rgba(15, 15, 27, 245));
    draw(canvas, m_title.get(), 44, 42, 424, 23);
    for (usize i = 0; i < kRowCount; ++i) {
        const auto area = rowArea(i);
        if (i == m_selection) {
            canvas.fill(area, Color::rgba(m_editing ? 130 : 92, 25, m_editing ? 90 : 130, 220));
        }
        draw(canvas, m_rows[i].get(), area.x + 6, area.y + 3, area.width - 12, 18);
    }
    draw(canvas, m_notice.get(), 44, 331, 424, 15);
    canvas.end();
}

} // namespace gdl::game

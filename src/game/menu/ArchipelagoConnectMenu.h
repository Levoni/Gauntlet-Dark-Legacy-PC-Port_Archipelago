#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "engine/core/Types.h"
#include "engine/math/Math.h"
#include "engine/render/RenderDevice.h"

#include "game/menu/MenuInput.h"

namespace gdl::game {

/** What the player typed into the Archipelago connection form. */
struct ArchipelagoConnection {
    std::string address;
    std::string port;
    std::string playerName;
    std::string password; ///< may be blank

    /** The "host:port" the client connects to. */
    std::string serverUrl() const { return address + ":" + port; }
    bool operator==(const ArchipelagoConnection&) const = default;
};

/**
 * The form that asks for the Archipelago server address, port, player name and (optional)
 * password. Laid out and drawn like the netplay menu. It performs no networking: it reports
 * Connect with validated values and the title screen does the rest.
 */
class ArchipelagoConnectMenu {
public:
    enum class Field : u8 { Address, Port, PlayerName, Password };
    enum class Action : u8 { None, Connect, Back };
    struct Event {
        Action action = Action::None;
    };

    static constexpr usize kFieldCount = 4;
    static constexpr usize kConnectRow = kFieldCount;
    static constexpr usize kBackRow = kFieldCount + 1;
    static constexpr usize kRowCount = kFieldCount + 2;
    static constexpr usize kMaxAddress = 128;
    static constexpr usize kMaxPort = 5;
    static constexpr usize kMaxPlayerName = 16; ///< the longest slot name Archipelago allows
    static constexpr usize kMaxPassword = 64;
    static constexpr std::string_view kDefaultAddress = "localhost";
    static constexpr std::string_view kDefaultPort = "38281";

    /** Opens the form with `values` (the defaults when none) and an optional notice. */
    void open(const std::optional<ArchipelagoConnection>& values = std::nullopt,
              std::string status = {});
    void close();
    bool isOpen() const { return m_open; }

    /** Whether a field is taking keys, so typing keys belong to it. */
    bool editing() const { return m_open && m_editing; }

    Event update(const MenuInput& raw);
    void render(RenderDevice& device, const Mat4& projection, f32 width, f32 height);

    const ArchipelagoConnection& values() const { return m_values; }
    usize selection() const { return m_selection; }
    const std::string& status() const { return m_status; }
    void setStatus(std::string status);

    /** The values as the server will see them (trimmed), or why they cannot connect. */
    static std::optional<std::string> validate(const ArchipelagoConnection& values);
    static Rect rowArea(usize row);

private:
    std::string& field(usize index);
    const std::string& field(usize index) const;
    void type(const MenuInput& input);
    Event activate();
    void move(bool up);

    ArchipelagoConnection m_values;
    std::string m_status;
    usize m_selection = 0;
    bool m_open = false;
    bool m_editing = false;
    bool m_dirty = true;
    std::optional<Vec2> m_pointer;
    Mat4 m_pointerTransform{1};
    std::unique_ptr<Texture> m_title;
    std::unique_ptr<Texture> m_notice;
    std::array<std::unique_ptr<Texture>, kRowCount> m_rows;
};

/**
 * The loading-screen text while a connection is in progress, e.g.
 * "Connecting to localhost, port 38281...". The title font cannot draw every character, so
 * anything it lacks becomes '?' and a long address is cut to 24 characters plus "...".
 * Never contains the password.
 */
std::string connectingLabel(const ArchipelagoConnection& connection);

} // namespace gdl::game

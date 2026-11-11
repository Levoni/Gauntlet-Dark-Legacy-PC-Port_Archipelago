#pragma once

#include <filesystem>
#include <string_view>
#include <utility>

#include "engine/assets/WorldLayout.h"
#include "engine/core/Types.h"

namespace gdl::game {

/** The record, animation tree and model name of the generic Archipelago item: the one look of
 * every item that has no in-game equivalent. */
inline constexpr std::string_view kGenericItemRecord = "ARCHIPELAGO";
/** The name its art archive goes by in logs and native-state keys. */
inline constexpr std::string_view kGenericItemArchive = "ARCHIPELAGO/ITEMS";
/** Its item subtype: ItemKind::NoEffect (checked in ArchipelagoGenericItem.cpp). */
inline constexpr s32 kGenericItemSubtype = 17;

/** The item record Archipelago mode appends after the generated table: a floor pickup of the
 * no-effect kind. It is kept out of the generated table (baked from LEVELT2) on purpose. */
const ItemInfo& genericItemInfo();

/** The directory holding the generic art (objects.json, textures.json, animations.json and the
 * files they name). Set once at start-up; empty when the art is not installed. Not locked: set
 * it before any level loads. */
void setGenericItemArtRoot(std::filesystem::path root);
const std::filesystem::path& genericItemArtRoot();

/** Test only (not thread-safe): sets the art root for its own lifetime, then restores the
 * previous one, so a failing REQUIRE cannot leak it into later tests. */
class ScopedGenericItemArtRootForTest {
public:
    explicit ScopedGenericItemArtRootForTest(std::filesystem::path root)
        : m_previous(genericItemArtRoot()) {
        setGenericItemArtRoot(std::move(root));
    }
    ~ScopedGenericItemArtRootForTest() { setGenericItemArtRoot(std::move(m_previous)); }
    ScopedGenericItemArtRootForTest(const ScopedGenericItemArtRootForTest&) = delete;
    ScopedGenericItemArtRootForTest& operator=(const ScopedGenericItemArtRootForTest&) = delete;

private:
    std::filesystem::path m_previous;
};

} // namespace gdl::game

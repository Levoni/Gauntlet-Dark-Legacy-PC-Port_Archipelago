#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "engine/core/Types.h"
#include "engine/render/Mesh.h"

#include "formats/ModelArchive.h"

namespace gdl {

struct ModelSetEntry {
    std::string name;
    u32 triangles = 0;
    u32 flags = 0; ///< the object's header flags; bit 0 marks an alpha-textured object
};

/** Named meshes decoded on first use from a native archive. */
class ModelSet {
public:
    /** Loads objects.ngc from the supplied directory. Without one, loads the OBJ files that the
     * `objects` entries of its objects.json name (`name`, `file`, optional `flags`, and the
     * texture of the first `subObjects` entry as the default for faces that pick none). Each OBJ
     * picks its textures with `usemtl tex<N>`, so a model may have several parts. A directory
     * with neither, an entry without a usable OBJ, or an OBJ that cannot be decoded, is not
     * loaded. */
    bool load(const std::filesystem::path& directory);
    /** Takes meshes decoded by a platform adapter, preserving native slot order. */
    static ModelSet fromDecoded(std::vector<ModelSetEntry> entries, std::vector<Mesh> meshes);

    bool loaded() const { return !m_entries.empty(); }
    usize size() const { return m_entries.size(); }
    const ModelSetEntry& entry(u32 index) const;
    std::optional<u32> find(std::string_view name) const;

    /** The object's mesh; throws FormatError when its geometry cannot be decoded. */
    const Mesh& mesh(u32 index);

private:
    bool loadNative(const std::filesystem::path& file);
    /** The OBJ fallback; false, with the set empty, when there is no manifest or it cannot be
     * loaded. */
    bool loadObjManifest(const std::filesystem::path& directory);
    std::optional<formats::ModelArchive> m_native;
    std::vector<ModelSetEntry> m_entries;
    std::unordered_map<std::string, u32> m_byName;
    std::vector<Mesh> m_meshes;
    std::vector<bool> m_loaded;
};

} // namespace gdl

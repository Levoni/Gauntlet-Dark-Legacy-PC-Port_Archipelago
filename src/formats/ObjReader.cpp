#include "formats/ObjReader.h"

#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Error.h"

namespace gdl::formats {

namespace {

bool blank(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

std::vector<std::string_view> splitWords(std::string_view line) {
    std::vector<std::string_view> words;
    usize at = 0;
    while (at < line.size()) {
        while (at < line.size() && blank(line[at])) {
            ++at;
        }
        const usize start = at;
        while (at < line.size() && !blank(line[at])) {
            ++at;
        }
        if (at > start) {
            words.push_back(line.substr(start, at - start));
        }
    }
    return words;
}

f32 parseFloat(std::string_view text, usize lineNumber) {
    f32 value = 0.0f;
    const auto [end, error] = std::from_chars(text.data(), std::to_address(text.end()), value);
    if (error != std::errc{} || end != std::to_address(text.end()) || !std::isfinite(value)) {
        throw FormatError(
            std::format("OBJ line {}: '{}' is not a finite number", lineNumber, text));
    }
    return value;
}

/** A 1-based OBJ index (negative counts from the end) as a 0-based one; -1 for an empty field. */
s64 parseIndex(std::string_view text, usize count, usize lineNumber) {
    if (text.empty()) {
        return -1;
    }
    s64 value = 0;
    const auto [end, error] = std::from_chars(text.data(), std::to_address(text.end()), value);
    if (error != std::errc{} || end != std::to_address(text.end()) || value == 0) {
        throw FormatError(std::format("OBJ line {}: bad index '{}'", lineNumber, text));
    }
    const s64 zeroBased = value > 0 ? value - 1 : static_cast<s64>(count) + value;
    if (zeroBased < 0 || zeroBased >= static_cast<s64>(count)) {
        throw FormatError(std::format("OBJ line {}: index {} is out of range", lineNumber, value));
    }
    return zeroBased;
}

/** The texture a material name picks: `tex<N>` is N, any name not starting with `tex` is
 * @p fallback, and anything else starting with `tex` is an error. */
u32 materialTexture(std::string_view name, u32 fallback, usize lineNumber) {
    if (!name.starts_with("tex")) {
        return fallback;
    }
    const std::string_view digits = name.substr(3);
    u32 value = 0;
    const auto [end, error] = std::from_chars(digits.data(), std::to_address(digits.end()), value);
    if (digits.empty() || error != std::errc{} || end != std::to_address(digits.end())) {
        throw FormatError(std::format("OBJ line {}: material '{}' is not tex<N> (lightmap "
                                      "materials are not supported)",
                                      lineNumber, name));
    }
    return value;
}

struct Corner {
    s64 position = -1;
    s64 texcoord = -1;
    s64 normal = -1;
    auto operator<=>(const Corner&) const = default;
};

class ObjDecoder {
public:
    explicit ObjDecoder(u32 defaultTexture)
        : m_defaultTexture(defaultTexture), m_texture(defaultTexture) {}

    void line(std::string_view text, usize number) {
        const std::vector<std::string_view> words = splitWords(text);
        if (words.empty() || words[0][0] == '#') {
            return;
        }
        const std::string_view key = words[0];
        if (key == "v" && words.size() >= 4) {
            checkRoom(m_positions.size(), number);
            m_positions.emplace_back(parseFloat(words[1], number), parseFloat(words[2], number),
                                     parseFloat(words[3], number));
        } else if (key == "vt" && words.size() >= 3) {
            m_texcoords.emplace_back(parseFloat(words[1], number),
                                     1.0f - parseFloat(words[2], number));
        } else if (key == "vn" && words.size() >= 4) {
            m_normals.emplace_back(parseFloat(words[1], number), parseFloat(words[2], number),
                                   parseFloat(words[3], number));
        } else if (key == "usemtl" && words.size() >= 2) {
            m_texture = materialTexture(words[1], m_defaultTexture, number);
        } else if (key == "f") {
            addFace(words, number);
        }
    }

    Mesh finish() {
        if (m_parts.empty()) {
            throw FormatError("OBJ has no faces");
        }
        generateNormals();
        m_mesh.parts = std::move(m_parts);
        return std::move(m_mesh);
    }

private:
    static void checkRoom(usize count, usize number) {
        if (count >= kMaxObjVertices) {
            throw FormatError(
                std::format("OBJ line {}: more than {} vertices", number, kMaxObjVertices));
        }
    }

    Corner parseCorner(std::string_view text, usize number) const {
        const usize firstSlash = text.find('/');
        const usize secondSlash = firstSlash == std::string_view::npos
                                      ? std::string_view::npos
                                      : text.find('/', firstSlash + 1);
        Corner corner;
        corner.position = parseIndex(text.substr(0, firstSlash), m_positions.size(), number);
        if (firstSlash != std::string_view::npos) {
            const usize end = secondSlash == std::string_view::npos ? text.size() : secondSlash;
            corner.texcoord = parseIndex(text.substr(firstSlash + 1, end - firstSlash - 1),
                                         m_texcoords.size(), number);
        }
        if (secondSlash != std::string_view::npos) {
            corner.normal = parseIndex(text.substr(secondSlash + 1), m_normals.size(), number);
        }
        return corner;
    }

    u32 vertexFor(const Corner& corner, usize number) {
        const auto found = m_corners.find(corner);
        if (found != m_corners.end()) {
            return found->second;
        }
        checkRoom(m_mesh.vertices.size(), number);
        MeshVertex vertex;
        vertex.position = m_positions[static_cast<usize>(corner.position)];
        if (corner.texcoord >= 0) {
            vertex.uv = m_texcoords[static_cast<usize>(corner.texcoord)];
        }
        if (corner.normal >= 0) {
            vertex.normal = m_normals[static_cast<usize>(corner.normal)];
        }
        const auto index = static_cast<u32>(m_mesh.vertices.size());
        m_mesh.vertices.push_back(vertex);
        m_authoredNormal.push_back(corner.normal >= 0);
        m_corners.emplace(corner, index);
        return index;
    }

    /** The part drawn with @p texture, made on first use. */
    MeshPart& partFor(u32 texture) {
        const auto [found, added] = m_partOf.try_emplace(texture, m_parts.size());
        if (added) {
            MeshPart part;
            part.texture = texture;
            m_parts.push_back(std::move(part));
        }
        return m_parts[found->second];
    }

    void addFace(const std::vector<std::string_view>& words, usize number) {
        if (words.size() < 4) {
            throw FormatError(std::format("OBJ line {}: a face needs three corners", number));
        }
        std::vector<u32> polygon;
        for (usize w = 1; w < words.size(); ++w) {
            polygon.push_back(vertexFor(parseCorner(words[w], number), number));
        }
        MeshPart& part = partFor(m_texture);
        for (usize k = 1; k + 1 < polygon.size(); ++k) {
            part.indices.insert(part.indices.end(), {polygon[0], polygon[k], polygon[k + 1]});
        }
    }

    /** Gives every vertex without an authored normal the average of its faces' normals. */
    void generateNormals() {
        std::vector<Vec3> sums(m_mesh.vertices.size(), Vec3{0.0f, 0.0f, 0.0f});
        for (const MeshPart& part : m_parts) {
            addFaceNormals(part.indices, sums);
        }
        for (usize v = 0; v < sums.size(); ++v) {
            const Vec3& sum = sums[v];
            const f32 length = std::sqrt(sum.x * sum.x + sum.y * sum.y + sum.z * sum.z);
            if (!m_authoredNormal[v] && length > 1e-12f) {
                m_mesh.vertices[v].normal = Vec3{sum.x / length, sum.y / length, sum.z / length};
            }
        }
    }

    void addFaceNormals(const std::vector<u32>& indices, std::vector<Vec3>& sums) const {
        for (usize i = 0; i + 2 < indices.size(); i += 3) {
            const Vec3& a = m_mesh.vertices[indices[i]].position;
            const Vec3& b = m_mesh.vertices[indices[i + 1]].position;
            const Vec3& c = m_mesh.vertices[indices[i + 2]].position;
            const f32 ux = b.x - a.x;
            const f32 uy = b.y - a.y;
            const f32 uz = b.z - a.z;
            const f32 vx = c.x - a.x;
            const f32 vy = c.y - a.y;
            const f32 vz = c.z - a.z;
            const Vec3 face{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
            for (usize corner = 0; corner < 3; ++corner) {
                if (!m_authoredNormal[indices[i + corner]]) {
                    sums[indices[i + corner]] += face;
                }
            }
        }
    }

    u32 m_defaultTexture;
    u32 m_texture; // the texture of the material in force
    std::vector<Vec3> m_positions;
    std::vector<Vec2> m_texcoords;
    std::vector<Vec3> m_normals;
    std::vector<bool> m_authoredNormal; // per mesh vertex
    std::map<Corner, u32> m_corners;
    std::map<u32, usize> m_partOf; // texture -> index into m_parts
    std::vector<MeshPart> m_parts;
    Mesh m_mesh;
};

} // namespace

Mesh decodeObj(std::string_view text, u32 defaultTexture) {
    if (text.size() > kMaxObjBytes) {
        throw FormatError(std::format("OBJ text is larger than {} bytes", kMaxObjBytes));
    }
    ObjDecoder decoder(defaultTexture);
    usize number = 0;
    usize at = 0;
    while (at <= text.size()) {
        const usize end = text.find('\n', at);
        const std::string_view line =
            text.substr(at, (end == std::string_view::npos ? text.size() : end) - at);
        at = end == std::string_view::npos ? text.size() + 1 : end + 1;
        decoder.line(line, ++number);
    }
    return decoder.finish();
}

} // namespace gdl::formats

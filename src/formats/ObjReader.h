#pragma once

#include <string_view>

#include "engine/core/Types.h"
#include "engine/render/Mesh.h"

namespace gdl::formats {

/** The largest OBJ text decodeObj accepts. */
inline constexpr usize kMaxObjBytes = usize{8} * 1024 * 1024;
/** The most vertices (positions, and distinct corners) decodeObj accepts. */
inline constexpr usize kMaxObjVertices = 200000;

/**
 * Decodes Wavefront OBJ text into a mesh with one part per texture.
 *
 * Reads `v`, `vt`, `vn`, `f` and `usemtl` lines; every other line (`o`, `g`, `s`, `mtllib`, ...)
 * is ignored. `usemtl tex<N>` draws the faces after it with texture index N of the model's
 * texture set (the convention encodeObj writes); a material used again joins its earlier part,
 * and parts are ordered by first use. Faces before any `usemtl`, and under a material whose name
 * does not start with `tex`, are drawn with @p defaultTexture. Texture coordinates are converted
 * to the engine's top-left origin (the inverse of encodeObj). Faces with more than three corners
 * become fans, and negative indices count from the end. Corners are shared when their position,
 * texture coordinate and normal indices all match. A vertex whose corner has no normal gets the
 * area-weighted average of the face normals around it.
 *
 * Throws FormatError for text over kMaxObjBytes or kMaxObjVertices, a non-finite or malformed
 * number, an index that is zero or out of range, a face of fewer than three corners, a `tex`
 * material whose name is not `tex` followed by digits (lightmap materials, `tex<N>_lm<M>`, are
 * not supported), or a file with no faces.
 */
Mesh decodeObj(std::string_view text, u32 defaultTexture);

} // namespace gdl::formats

#pragma once

// model_check's part for the glb's glTF materials (docs/native_install.md 2.3, glTF materials): what a model viewer
// shows, against the draw the game makes. For every geometry node with a glTF mesh this walks the DETIP_scenegraph
// extension's draw nodes as the game's walk does (scenegraph_render.cpp: each pass's state set on the way down, a node
// left out with its subtree where its pass mask lacks the pass), takes the lit technique a viewer's material comes from,
// looks its shaders up in the material table through the renderer's own reader (render/models/model_materials.h), and
// checks the primitive's material:
//
// * the base colour, normal and emissive textures are the texture slots the shader params node's layers give the
//   samplers of those roles, each an image embedded in the glb whose pixels are the slot's installed DDS's top level
//   decoded as its PNG copy is (texture_png.h);
// * each texCoord's TEXCOORD_n holds the UV set the role reads, value for value: the vertex buffer's element of that
//   set swizzled as the technique fetches it; NORMAL is there where the shader reads a normal, of unit length;
// * the sampler wraps as the layer's flags say; alphaMode, alphaCutoff and doubleSided are what the pass, the alpha to
//   coverage mode, the shader's alpha source and the geometry's flags call for;
// * a draw with no colour pass, or whose shaders the table lacks, has no material;
// * every image is a PNG embedded in the binary chunk (4 byte aligned, no uri), nothing names a file outside the glb,
//   and no extension but DETIP_scenegraph is used.

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>

#include "tests/pack_reader.h"

namespace detip::tests {

class GltfMaterialCheck {
 public:
  GltfMaterialCheck();
  ~GltfMaterialCheck();

  // Reads the material table; false when it cannot be read.
  bool Open(const std::filesystem::path& table);

  // Checks one glb: its bytes and the content folder (the installed DDS files its images are compared with).
  void Check(std::span<const uint8_t> glb, const std::filesystem::path& content, const std::string& name, Failures& failures);

  uint64_t primitives() const { return primitives_; }
  uint64_t materials() const { return materials_; }
  uint64_t textures() const { return textures_; }
  uint64_t images() const { return images_; }
  uint64_t uv_values() const { return uv_values_; }

 private:
  struct Table;
  std::unique_ptr<Table> table_;
  uint64_t primitives_ = 0, materials_ = 0, textures_ = 0, images_ = 0, uv_values_ = 0;
};

}  // namespace detip::tests

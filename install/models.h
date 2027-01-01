#pragma once

// Models and accessories to glb (docs/native_install.md 2.3). A model asset's .data is a dbModel_s whose unit 0 is the
// scene graph (dbScenegraph_s): a tree of draw nodes, a cull tree, texture slots, blend shape units, constant tables
// and break pieces; its vertex and index data and its shaders' microcode sit in its .gpu. One glb per asset:
//
//   glTF core   a mesh per geometry node: POSITION, and every other element the vertex shaders fetch as an accessor
//               the extension names (_TEXCOORD0, _NORMAL0, _COLOR0...) with its raw components as float; the index
//               list (the node's own, or its first level of detail); morph targets from the blend shape streams as
//               float3 deltas, named in the mesh's extras; and for model viewers, which the game does not read, a
//               glTF material per different draw with the NORMAL and TEXCOORD_n it needs and its textures' PNGs
//               embedded (gltf_materials.h)
//   DETIP_scenegraph  everything else, node by node in the game's walk order: the draw node tree, each vertex and
//               pixel shader node's techniques with the material table's shader hash and, for vertex shaders, the
//               fetched elements; each vertex buffer's elements and the accessors they decoded to; the levels of detail,
//               shadow trims, switch conditions, tessellation and fur fields of each geometry node; shader parameters,
//               bone palettes, texture slots, constant tables, colour displacement names, break pieces and the cull tree;
//               and the model's other units by name where their kind is known (locators, volumes, extent, joint map,
//               switches, light volumes, vertex path), the rest listed by id
//
// A model's extras (modelextras) are the same block with no scene graph: a glb with the extension alone.
//
// The decode is exact: every attribute is the float the renderer's decode gives (xenos/vertex_decode.h), before the
// swizzle, so each technique's swizzle and the material table's roles build the renderer's vertex from it.

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "install/caff.h"
#include "install/texture_pngs.h"
#include "install/textures.h"

namespace detip::install {

// 2: the texture slots name a private texture's file as the texture converter now names it, after its slot; the facts
// list the slots each texture is used under (textures.csv's slots column).
// 3: the extension at version 2: the model's other units by name (locators, volumes, extent, joint map, switches, light
// volumes), the scene graph's buffer table sizes and each bit unit's box and last three words, for the model loader; a
// pixel shader node's flags as the half word they are (version 2 wrote its first byte, which is 0: the shadow bit was
// lost).
// 4: the extension at version 3: the vertex path (unit 21) by name, and the model extras assets (modelextras: a model
// with no scene graph, the garden backgrounds' vertex paths).
// 5: the garden setup (unit 10 of the garden backgrounds): the ground's starting fields and its perimeter, long grass and
// water meshes. The extension stays at version 3, as the unit's entry only goes from not converted to converted.
// 6: every blend shape target of a vertex buffer node, not only as many as its influences (the pinatas' faces lost
// their happy, sick and blink targets). The extension stays at version 3: a node only gains targets.
// 7: glTF materials for model viewers: each primitive's material from its draw's textures by their roles in the
// material table (data/model_materials.bin), with the NORMAL and TEXCOORD_n it reads; images of the textures' PNG
// copies with their DDS through MSFT_texture_dds. The extension stays at version 3: it does not change.
// 8: the images embedded: each texture's PNG in the glb's binary chunk, made from the texture's own caff, and no
// MSFT_texture_dds, so the glb names no file outside itself (viewers that load a glb from memory showed no textures).
// 9: the A* grid (unit 9 of the garden backgrounds): its sides, cell size and each node's position and words, which the
// scene's path finding graph is built from. The extension stays at version 3: the unit only goes from not converted to
// converted.
// 10: the scene graph's membrane units (membrane_units: each unit's type, stiffness, joints, constraints and
// triangles), which the native membranes are built from. The extension stays at version 3: a glb without them has none.
// 11: a geometry node's flags are the 16 bit word the game reads (bit 0 double sided, bit 1 a user pointer draw); as 32
// bits they sat in the upper half, so nothing was double sided. The extension stays at version 3: the field is the same.
// 12: the triangle hits (unit 6 of the garden backgrounds and the hot tub's mud room), the collision of everything outside the
// plot, and the mould (unit 19 of the homes, house blocks, fences and paths), the shape a thing presses into the ground.
// The extension stays at version 3: the units only go from not converted to converted.
inline constexpr uint32_t kModelConverterVersion = 12;

// The asset type of a model's extras: a model block with no scene graph (docs/native_install.md 10.4, Vertex path).
inline constexpr std::string_view kModelExtrasType = "modelextras";

struct ModelFacts {
  std::string name;
  std::string aid;
  std::string file;
  uint32_t draw_nodes = 0;
  uint32_t geometry_nodes = 0;
  uint32_t vertex_buffers = 0;
  uint64_t vertices = 0;
  uint64_t indices = 0;         // every index list, levels of detail included
  uint32_t morph_targets = 0;
  uint32_t techniques = 0;
  uint32_t shaders = 0;         // distinct vertex and pixel shader hashes
  uint32_t textures = 0;
  uint32_t warnings = 0;
  std::vector<std::string> warning_text;  // the first few
  uint32_t materials = 0;                    // glTF materials, for viewers
  uint32_t primitives_without_material = 0;  // drawn in no colour pass, or with shaders the material table lacks
  // The names of the texture slots each texture is used under, by the texture's asset name (a shared texture's name,
  // "<model>#<index>" for a private one), in slot order. Slots without a name or a texture are left out.
  std::map<std::string, std::vector<std::string>> texture_slots;
};

std::vector<std::string> ModelCsvColumns();
std::vector<std::string> ModelCsvRow(const ModelFacts& facts);
nlohmann::json ModelFactsToJson(const ModelFacts& facts);
ModelFacts ModelFactsFromJson(const nlohmann::json& json);

struct ConvertedModel {
  ModelFacts facts;
  std::vector<uint8_t> glb;
  std::string problem;
};

// The aid (16 hex digits) and installed file of a shared texture by its name, for the slots that name one.
using TextureLookup = std::function<std::optional<std::pair<std::string, std::string>>(const std::string& name)>;

// Whether a caff's first asset is a model this converter takes (a model, an accessory model or a model's extras).
bool IsModelOwner(const TextureOwner& owner);
std::string ModelFile(const TextureOwner& owner);

// The texture slots of the caff's model (its first asset's scene graph), in slot order; none when the owner is not a
// model or the model has no scene graph.
std::vector<TextureSlot> ReadModelTextureSlots(const Caff& caff, const TextureOwner& owner);

// Converts the caff's first asset; the shared textures' PNGs its glTF materials embed come from `shared_pngs`.
ConvertedModel ConvertModel(const Caff& caff, const TextureOwner& owner, const TextureLookup& textures, SharedTexturePngs* shared_pngs);

}  // namespace detip::install
